// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "BilateralFilterProcess.h"
#include "controls/IAppContext.h"
#include "controls/ImageViewControl.h"
#include "processes/SpatialProcessSupport.h"
#include "processes/ProcessCommonUtils.h"
#include "controls/ProcessButtonIcons.h"
#include "session/IEngineSessionProvider.h"

#include <AfterNightConsumerRuntime/EngineSession.h>
#include <AfterNightConsumerRuntime/ImageAsset.h>
#include <AfterNightConsumerRuntime/OperationScope.h>
#include <AfterNightEngine/Algorithms/NoiseReduction/NoiseReduction.h>
#include <AfterNightEngine/Algorithms/NoiseReduction/PatchDenoise.h>
#include <AfterNightEngine/Core/ErrorCode.h>

#include <QCoreApplication>
#include <QPointer>
#include <QThreadPool>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stop_token>
#include <utility>

namespace
{

/// The session the application's context holds, or null when it holds none.
[[nodiscard]] const an::consumer::EngineSession* currentSession()
{
    auto* context = an::ui::appContext();
    auto* provider = context != nullptr ? context->getEngineSessionProvider() : nullptr;
    return provider != nullptr && provider->engineSession().valid() ? &provider->engineSession() : nullptr;
}

/// The background noise of an image as a fraction of its full scale: the engine's estimate over its stored samples,
/// the channels averaged, an integer image's restated from its codes.
[[nodiscard]] an::Result<double> measureNoiseFraction(const an::consumer::EngineSession& session,
                                                      const an::consumer::ImageAsset& target, std::stop_token stop)
{
    // The target is leased before the measurement asks to be admitted: an edit of the view holds its writer while it
    // waits to be admitted.
    an::Result<an::consumer::AssetReadLease> lease = target.read(stop);
    if (!lease.hasValue())
    {
        return lease.status();
    }
    an::Result<an::consumer::OperationScope> scope = session.admit(
        an::consumer::OperationRequest{.purpose = an::consumer::OperationPurpose::Preview, .stopToken = stop});
    if (!scope.hasValue())
    {
        return scope.status();
    }
    an::Result<double> noise = an::Status::failure(an::ErrorCode::NotInitialized, "the target holds no image");
    lease->visit([&](const auto& typed) {
        const auto view = typed.view();
        const std::optional<an::ImageDescriptor> described = typed.descriptor();
        if (!view.has_value() || !described.has_value())
        {
            return;
        }
        const an::SampleType type = described->sampleType();
        const an::Result<double> measured =
            an::estimateImageNoise(scope->execution(), type, view->data(), view->layout());
        noise = measured.hasValue() ? an::Result<double>(*measured / process_utils::unitScaleOf(type).span)
                                    : an::Result<double>(measured.status());
    });
    scope->end();
    return noise;
}

} // namespace

BilateralFilterProcess::BilateralFilterProcess(ImageViewControl* control)
    : an::ui::TypedProcessControl<BilateralFilterParams>(control, getProcessNameStatic())
{
    m_ui = an::ui::processes::buildBilateralFilterProcessUi(this);

    setProcessDescription(QStringLiteral("Apply a bilateral filter to smooth images while preserving edges."));

    QObject::connect(m_ui.sigmaColorFromImage, &QCheckBox::toggled, this,
                     &BilateralFilterProcess::onSigmaColorFromImageToggled);

    INIT_D_SPINBOX_CTRL(diameterControl, m_ui.diameterValue, m_ui.diameterSlider,
                        &BilateralFilterProcess::on_diameterChanged);
    INIT_D_SPINBOX_CTRL(sigmaSpaceControl, m_ui.sigmaSpaceValue, m_ui.sigmaSpaceSlider,
                        &BilateralFilterProcess::on_sigmaSpaceChanged);
    INIT_D_SPINBOX_CTRL(sigmaColorControl, m_ui.sigmaColorValue, m_ui.sigmaColorSlider,
                        &BilateralFilterProcess::on_sigmaColorChanged);
    INIT_D_SPINBOX_CTRL(amountControl, m_ui.amountValue, m_ui.amountSlider, &BilateralFilterProcess::on_amountChanged);

    updateWindowTitle();

    initializeStandardProcess(m_ui.horizontalLayoutMain, m_ui.previewLayout, m_ui.preview, m_ui.buttonBox,
                              m_ui.targetImageSelector, m_ui.channelSelector, true, true);

    initializeTargetViewControlComboBox(m_ui.targetImageSelector);

    initialize();

    setExecutionAutostretchSupported(true);
    setupPreviewControl(true, QSize(800, 800), "Preview: Bilateral Filter");
    settingsUpdated();

    refreshTheme();

    // Sigma Color follows the noise of the target, measured as the page opens.
    measureTargetNoise();
}

void BilateralFilterProcess::refreshTheme()
{
    ImageProcessControl::refreshTheme();
    if (const auto iconProvider = process_utils::currentIconProvider())
    {
        process_utils::applyDialogButtonBoxIcons(m_ui.buttonBox, iconProvider.get());
    }
}

std::string BilateralFilterProcess::getProcessNameStatic()
{
    return "Bilateral Filter";
}

bool BilateralFilterProcess::requiresExclusiveAccessStatic()
{
    return false;
}

BilateralFilterProcess::~BilateralFilterProcess() {}

void BilateralFilterProcess::on_diameterChanged(double value)
{
    settingsUpdated();
}

void BilateralFilterProcess::on_sigmaSpaceChanged(double value)
{
    settingsUpdated();
}

void BilateralFilterProcess::on_sigmaColorChanged(double value)
{
    // A value the person sets is theirs: the measured one no longer replaces it.
    if (!m_showingMeasuredSigma && m_ui.sigmaColorFromImage->isChecked())
    {
        const QSignalBlocker blocker(m_ui.sigmaColorFromImage);
        m_ui.sigmaColorFromImage->setChecked(false);
    }
    settingsUpdated();
}

void BilateralFilterProcess::on_amountChanged(double value)
{
    settingsUpdated();
}

void BilateralFilterProcess::onSigmaColorFromImageToggled(bool checked)
{
    if (checked)
    {
        if (m_measuredSigmaColor.has_value())
        {
            showMeasuredSigmaColor();
        }
        else if (!m_measuringNoise)
        {
            measureTargetNoise();
        }
    }
    settingsUpdated();
}

double BilateralFilterProcess::sigmaColorOfNoise(double noise) noexcept
{
    return std::isfinite(noise) ? std::clamp(3.0 * noise, 0.0, 1.0) : 0.0;
}

bool BilateralFilterProcess::isMeasuringNoise() const noexcept
{
    return m_measuringNoise;
}

std::optional<double> BilateralFilterProcess::measuredSigmaColor() const noexcept
{
    return m_measuredSigmaColor;
}

void BilateralFilterProcess::onViewControlChanged(ImageViewControl* oldCtrl, ImageViewControl* newCtrl)
{
    an::ui::TypedProcessControl<BilateralFilterParams>::onViewControlChanged(oldCtrl, newCtrl);
    // Another target has noise of its own.
    m_measuredSigmaColor.reset();
    measureTargetNoise();
}

void BilateralFilterProcess::measureTargetNoise()
{
    // A measurement on its way of another target no longer applies.
    const std::uint64_t generation = ++m_noiseGeneration;
    const an::consumer::EngineSession* session = currentSession();
    const std::shared_ptr<const an::consumer::ImageAsset> target =
        m_image_view_control != nullptr && m_image_view_control->hasImage() ? m_image_view_control->document().asset()
                                                                            : nullptr;
    if (session == nullptr || !target)
    {
        m_measuringNoise = false;
        return;
    }
    m_measuringNoise = true;
    QPointer<BilateralFilterProcess> guard(this);
    // The window's stop reaches the lease and the operation: at the application's exit the measurement ends at its
    // next stop point rather than being waited for.
    const std::stop_token stop = windowStopToken();
    QThreadPool::globalInstance()->start([session, target, generation, guard, stop]() {
        auto measured = std::make_shared<an::Result<double>>(measureNoiseFraction(*session, *target, stop));
        QCoreApplication* application = QCoreApplication::instance();
        if (application == nullptr)
        {
            return;
        }
        QMetaObject::invokeMethod(
            application,
            [guard, generation, measured]() {
                if (guard)
                {
                    guard->landNoiseMeasurement(generation, std::move(*measured));
                }
            },
            Qt::QueuedConnection);
    });
}

void BilateralFilterProcess::landNoiseMeasurement(std::uint64_t generation, an::Result<double> noise)
{
    if (generation != m_noiseGeneration)
    {
        return;
    }
    m_measuringNoise = false;
    if (!noise.hasValue())
    {
        // A target the engine cannot measure, a frame narrower than three pixels, leaves Sigma Color where it is.
        if (noise.status().code() != an::ErrorCode::Cancelled)
        {
            LOG_WARNING("Bilateral Filter: the noise of the target was not measured: {}",
                        std::string(noise.status().message()));
        }
        return;
    }
    m_measuredSigmaColor = sigmaColorOfNoise(*noise);
    if (m_ui.sigmaColorFromImage->isChecked())
    {
        showMeasuredSigmaColor();
    }
}

void BilateralFilterProcess::showMeasuredSigmaColor()
{
    if (!m_measuredSigmaColor.has_value())
    {
        return;
    }
    m_showingMeasuredSigma = true;
    sigmaColorControl->setValue(*m_measuredSigmaColor);
    m_showingMeasuredSigma = false;
}

bool BilateralFilterProcess::isPreviewEnabled() const
{
    return m_ui.preview->isChecked();
}

void BilateralFilterProcess::enablePreview(bool enabled)
{
    m_ui.preview->setChecked(enabled);
}

void BilateralFilterProcess::resetSettings()
{
    initialize();

    if (m_ui.preview->isChecked())
    {
        schedulePreviewProcessExecution();
    }
}

void BilateralFilterProcess::settingsUpdatedImpl()
{
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);
}

void BilateralFilterProcess::enableProcessControlsImpl(bool enabled)
{
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Reset)->setEnabled(enabled);

    m_ui.sigmaColorFromImage->setEnabled(enabled);
    diameterControl->setEnabled(enabled);
    sigmaSpaceControl->setEnabled(enabled);
    sigmaColorControl->setEnabled(enabled);

    amountControl->setEnabled(enabled);
}

void BilateralFilterProcess::initialize()
{
    diameterControl->setValue(5.0);
    sigmaSpaceControl->setValue(30.0);
    amountControl->setValue(1.0);
    // Sigma Color is the target's again: the one measured, or the one a measurement on its way brings.
    {
        const QSignalBlocker blocker(m_ui.sigmaColorFromImage);
        m_ui.sigmaColorFromImage->setChecked(true);
    }
    showMeasuredSigmaColor();
}

ProgressDialogControl* BilateralFilterProcess::getProgressDialogControl(const bool forSequence)
{
    ProgressDialogControl* progress = new ProgressDialogControl(
        this, QString::fromUtf8(fmt::format("{} <{}>", getProcessName(), getParentViewControl()->getUniqueName())),
        forSequence);

    progress->setProgressBarRange(0, 100);
    progress->setValue(0);

    return progress;
}

namespace
{

/// The window radius the body hands the engine: a diameter of zero asks for the window the spatial sigma implies, which
/// the engine derives and holds at its widest window - zero hands the derivation to the engine; any other diameter is
/// the window's, truncated to whole pixels.
[[nodiscard]] std::uint32_t windowRadiusOf(const BilateralFilterParams& params)
{
    const int diameter = static_cast<int>(params.diameter);
    if (diameter <= 0)
    {
        const double derived = std::round(an::kBilateralSpatialTruncation * params.sigmaSpace);
        return derived > static_cast<double>(an::kMaxBilateralRadius) ? an::kMaxBilateralRadius : 0u;
    }
    return (std::max)(1u, static_cast<std::uint32_t>(diameter / 2));
}

} // namespace

an::Status BilateralFilterProcess::executeTypedProcessIteration(const an::ChannelScopeInput& input,
                                                                const an::ChannelScopeOutput& output,
                                                                const an::ui::ProcessRun& run,
                                                                const BilateralFilterParams& params,
                                                                an::ui::ExecutionScope& scope)
{
    // A sigma the filter cannot weigh by leaves the image as it is.
    if (params.sigmaColor <= an::kMinimumBilateralSigma || params.sigmaSpace <= an::kMinimumBilateralSigma)
    {
        return an::Status::success();
    }
    // The colour sigma is a fraction of full scale; the engine weighs the stored values, so an integer plane's is
    // restated in its own units.
    const an::SampleType type = input.descriptor->sampleType();
    const an::Result<an::BilateralPlan> plan = an::planBilateralFilter(
        an::BilateralRequest{.spatialSigma = params.sigmaSpace,
                             .rangeSigma = params.sigmaColor * process_utils::unitScaleOf(type).span,
                             .radius = windowRadiusOf(params)});
    if (!plan.hasValue())
    {
        return plan.status();
    }
    const process_utils::PlaneSelection selection(input);
    return process_utils::statusOf(an::filterImageBilateral(scope.execution(), type, input.samples, *input.layout,
                                                            output.samples, *output.layout, *plan,
                                                            selection.selection()));
}

an::Status BilateralFilterProcess::executeTypedProcessImpl(const an::ui::ProcessSource& source,
                                                           an::ui::ProcessDestination& destination,
                                                           const an::ui::ProcessRun& run,
                                                           const BilateralFilterParams& params,
                                                           an::ui::ExecutionScope& scope)
{
    return executeTypedProcessUsingChannels(source, destination, run, params, scope);
}

an::ui::PreviewScaling BilateralFilterProcess::previewScaling() const
{
    // The window and its spatial weights are sizes in pixels, which no rule scales to a reduction: an interactive frame
    // runs at full scale over the part of the target the preview view shows.
    return an::ui::PreviewScaling::NativeRegion;
}

std::uint32_t BilateralFilterProcess::typedPreviewRegionMargin(const BilateralFilterParams& params) const
{
    // The window the engine filters with, the one it derives included; a sigma it cannot weigh by filters nothing.
    if (params.sigmaColor <= an::kMinimumBilateralSigma || params.sigmaSpace <= an::kMinimumBilateralSigma)
    {
        return 0u;
    }
    const an::Result<an::BilateralPlan> plan = an::planBilateralFilter(an::BilateralRequest{
        .spatialSigma = params.sigmaSpace, .rangeSigma = params.sigmaColor, .radius = windowRadiusOf(params)});
    return plan.hasValue() ? plan->radius() : 0u;
}

an::ui::ProcessStep BilateralFilterProcess::describeTypedProcessStep(const BilateralFilterParams& params) const
{
    return an::ui::ProcessStep{
        .name = historyStepName(),
        .description = fmt::format("Diameter: {:.2f}, Sigma Space: {}, Sigma Color: {:.4f}{}, Amount: {:.2f}",
                                   params.diameter, params.sigmaSpace, params.sigmaColor,
                                   params.sigmaColorFromImage ? " (from the image)" : "", params.amount) +
                       process_utils::channelStepSuffix(m_image_view_control, m_ui.channelSelector)};
}

double BilateralFilterProcess::getTypedModulationFromParams(const BilateralFilterParams& params)
{
    return params.amount;
}

BilateralFilterParams BilateralFilterProcess::getParams() const
{
    BilateralFilterParams params;
    params.sigmaColorFromImage = m_ui.sigmaColorFromImage->isChecked();
    params.diameter = diameterControl->getValue();
    params.sigmaSpace = sigmaSpaceControl->getValue();
    params.sigmaColor = sigmaColorControl->getValue();
    params.amount = amountControl->getValue();

    return params;
}

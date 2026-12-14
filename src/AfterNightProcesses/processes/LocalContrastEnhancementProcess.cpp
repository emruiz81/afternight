// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// Local Contrast Enhancement's window and body. A derived work of "Local Contrast Enhancement" (fx_LCE), a filter of
// the G'MIC community filters by Arto Huotari and PhotoComiX, latest update 2013/03/23, whose note credits the original
// unsharp-mask code to David Tschumperlé:
// https://github.com/GreycLab/gmic-community/blob/master/include/arto_huotari.gmic
// The file states no copyright line; it says "All filters lisenced under the same Cecill lisence as G'MIC", and the
// CeCILL licence lets a work that includes it be distributed under the GNU GPL, under which AfterNight distributes this
// derived work. Upstream's are the method and the four parameters with their ranges and defaults; AfterNight's are the
// restatement as the engine's detail filter, its exact Gaussian, the clamp, the preview and the modulation. The header
// says which is which, and docs/dev/LOCAL_CONTRAST_PROVENANCE.md is the provenance note.

#include "stdafx.hpp"
#include "LocalContrastEnhancementProcess.h"
#include "controls/ImageViewControl.h"
#include "processes/SpatialProcessSupport.h"

#include <AfterNightEngine/Algorithms/Spatial/Gaussian.h>

#include <algorithm>

namespace
{

/// The filter the dialog asks for, in a frame of a kind over a source that stands for a factor of the target's pixels
/// each way: the asymmetric unsharp mask, its blur at the spatial radius reduced with the source, the weight its
/// amount, the lightness level its bright gain and the darkness level its dark gain, the blur repeating the edge sample
/// beyond the frame as the filter it comes from does. An interactive frame blurs a radius beyond one kernel's reach by
/// the real-time preview's boxes, and every other run by the exact Gaussian.
[[nodiscard]] process_utils::DetailRequest localContrastRequest(const LocalContrastEnhancementParams& params,
                                                                std::uint32_t proxyFactor,
                                                                an::ui::PreviewFrameKind kind)
{
    return process_utils::DetailRequest{
        .method = an::DetailFilterMethod::AsymmetricUnsharpMask,
        .sigma = params.spatialRadius / static_cast<double>((std::max)(1u, proxyFactor)),
        .amount = params.weight,
        .brightGain = params.lightnessLevel,
        .darkGain = params.darknessLevel,
        .border = an::KernelBorderMode::Clamp,
        .blur = kind == an::ui::PreviewFrameKind::Interactive ? process_utils::BlurKind::InteractivePreview
                                                              : process_utils::BlurKind::Exact};
}

} // namespace

LocalContrastEnhancementProcess::LocalContrastEnhancementProcess(ImageViewControl* control)
    : an::ui::TypedProcessControl<LocalContrastEnhancementParams>(control, getProcessNameStatic())
{
    m_ui = an::ui::processes::buildLocalContrastEnhancementProcessUi(this);
    setProcessDescription(
        QStringLiteral("Boost fine local contrast with spatial radius, tone weighting, and modulation controls."));

    initializeStandardProcess(m_ui.horizontalLayoutMain, m_ui.verticalLayout_2, m_ui.preview, m_ui.buttonBox,
                              m_ui.targetImageSelector, m_ui.channelSelector, true, true);

    INIT_D_SPINBOX_CTRL(spatialRadiusControl, m_ui.spatialRadiusValue, m_ui.spatialRadiusSlider,
                        &LocalContrastEnhancementProcess::on_spatialRadiusChanged);
    INIT_D_SPINBOX_CTRL(weightControl, m_ui.weightValue, m_ui.weightSlider,
                        &LocalContrastEnhancementProcess::on_weightChanged);
    INIT_D_SPINBOX_CTRL(darknessLevelControl, m_ui.darknessLevelValue, m_ui.darknessLevelSlider,
                        &LocalContrastEnhancementProcess::on_darknessLevelChanged);
    INIT_D_SPINBOX_CTRL(lightnessLevelControl, m_ui.lightnessLevelValue, m_ui.lightnessLevelSlider,
                        &LocalContrastEnhancementProcess::on_lightnessLevelChanged);
    INIT_D_SPINBOX_CTRL(amountControl, m_ui.amountValue, m_ui.amountSlider,
                        &LocalContrastEnhancementProcess::on_amountChanged);

    updateWindowTitle();

    m_FixedLayout = false;
    setupHistogramPreview(m_ui.chartScrollArea, m_ui.plotResolution, m_ui.zoomIn, m_ui.zoomOut, m_ui.zoomReset,
                          m_ui.gridButton, m_ui.localChannelNormalization, m_ui.showClippingInfo, m_ui.showHistogram,
                          m_ui.showHistogramAreas);

    settingsUpdated();

    setupPreviewControl(true, QSize(600, 600), "Preview: Local Contrast Enhancement");
}

std::string LocalContrastEnhancementProcess::getProcessNameStatic()
{
    return "Local Contrast Enhancement";
}

bool LocalContrastEnhancementProcess::requiresExclusiveAccessStatic()
{
    return false;
}

LocalContrastEnhancementProcess::~LocalContrastEnhancementProcess() {}

void LocalContrastEnhancementProcess::on_spatialRadiusChanged(double value)
{
    settingsUpdated();
}

void LocalContrastEnhancementProcess::on_weightChanged(double value)
{
    settingsUpdated();
}

void LocalContrastEnhancementProcess::on_darknessLevelChanged(double value)
{
    settingsUpdated();
}

void LocalContrastEnhancementProcess::on_lightnessLevelChanged(double value)
{
    settingsUpdated();
}

void LocalContrastEnhancementProcess::on_amountChanged(double value)
{
    settingsUpdated();
}

an::Status LocalContrastEnhancementProcess::executeTypedProcessIteration(const an::ChannelScopeInput& input,
                                                                         const an::ChannelScopeOutput& output,
                                                                         const an::ui::ProcessRun& run,
                                                                         const LocalContrastEnhancementParams& params,
                                                                         an::ui::ExecutionScope& scope)
{
    // A radius too narrow to build a kernel for is no blur at all, and the plane stays as it starts.
    if (!(params.spatialRadius > an::kMinimumGaussianSigma))
    {
        return an::Status::success();
    }
    // The source plus the weight times its difference from its Gaussian blur, each side by its level, held to full
    // scale. Over the target reduced by the preview view's factor, the blur's radius is reduced with it.
    return process_utils::filterDetail(scope.engine(), scope.execution(), input, output,
                                       localContrastRequest(params, run.proxyFactor, run.frameKind));
}

an::Status LocalContrastEnhancementProcess::executeTypedProcessImpl(const an::ui::ProcessSource& source,
                                                                    an::ui::ProcessDestination& destination,
                                                                    const an::ui::ProcessRun& run,
                                                                    const LocalContrastEnhancementParams& params,
                                                                    an::ui::ExecutionScope& scope)
{
    return executeTypedProcessUsingChannels(source, destination, run, params, scope);
}

an::ui::ProcessStep
LocalContrastEnhancementProcess::describeTypedProcessStep(const LocalContrastEnhancementParams& params) const
{
    return an::ui::ProcessStep{.name = historyStepName(),
                               .description =
                                   fmt::format("Spatial Radius: {:.2f}, Weight: {:.2f}, Darkness Level: {:.2f}, "
                                               "Lightness Level: {:.2f}, Amount: {:.2f}",
                                               params.spatialRadius, params.weight, params.darknessLevel,
                                               params.lightnessLevel, params.amount) +
                                   process_utils::channelStepSuffix(m_image_view_control, m_ui.channelSelector)};
}

an::ui::PreviewScaling LocalContrastEnhancementProcess::previewScaling() const
{
    // An interactive frame runs over what the preview view paints. Over the target reduced by the view's factor the
    // body blurs by the radius reduced with it, and over the part of the target the view shows at full scale by the
    // dialog's radius; the clamp to full scale keeps the result from commuting with the reduction, so a reduced frame
    // comes close to the reduction of the whole result rather than being it. The settled frame runs over the whole
    // image as an Apply does.
    return an::ui::PreviewScaling::Decimated;
}

std::uint32_t
LocalContrastEnhancementProcess::typedPreviewRegionMargin(const LocalContrastEnhancementParams& params) const
{
    // The reach of the blur an interactive frame at full scale takes the detail from: one kernel's, or the boxes'
    // beyond it; a radius too narrow for a kernel blurs nothing.
    if (!(params.spatialRadius > an::kMinimumGaussianSigma))
    {
        return 0u;
    }
    return process_utils::detailReach(localContrastRequest(params, 1u, an::ui::PreviewFrameKind::Interactive));
}

bool LocalContrastEnhancementProcess::isPreviewEnabled() const
{
    return m_ui.preview->isChecked();
}

void LocalContrastEnhancementProcess::enablePreview(bool enabled)
{
    m_ui.preview->setChecked(enabled);
}

void LocalContrastEnhancementProcess::resetSettings()
{
    ImageRTPreviewControl::resetSettings();

    spatialRadiusControl->setValue(80.0);
    weightControl->setValue(0.5);
    darknessLevelControl->setValue(1.0);
    lightnessLevelControl->setValue(1.0);
    amountControl->setValue(1.0);

    if (m_ui.preview->isChecked())
    {
        schedulePreviewProcessExecution();
    }
}

ProgressDialogControl* LocalContrastEnhancementProcess::getProgressDialogControl(const bool forSequence)
{
    // One pass of the engine's detail filter states no share done: a still image's run is shown busy.
    ProgressDialogControl* progress = new ProgressDialogControl(
        this, QString::fromUtf8(fmt::format("{} <{}>", getProcessName(), getParentViewControl()->getUniqueName())),
        forSequence);
    progress->setProgressBarRange(0, 0);
    progress->setValue(0);
    return progress;
}

void LocalContrastEnhancementProcess::settingsUpdatedImpl()
{
    if (auto* applyButton = m_ui.buttonBox->button(QDialogButtonBox::Apply))
    {
        applyButton->setEnabled(true);
    }
}

void LocalContrastEnhancementProcess::enableProcessControlsImpl(bool enabled)
{
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Reset)->setEnabled(enabled);

    spatialRadiusControl->setEnabled(enabled);
    weightControl->setEnabled(enabled);
    darknessLevelControl->setEnabled(enabled);
    lightnessLevelControl->setEnabled(enabled);
    amountControl->setEnabled(enabled);
}

double LocalContrastEnhancementProcess::getTypedModulationFromParams(const LocalContrastEnhancementParams& params)
{
    return params.amount;
}

LocalContrastEnhancementParams LocalContrastEnhancementProcess::getParams() const
{
    LocalContrastEnhancementParams params;
    params.spatialRadius = spatialRadiusControl->getValue();
    params.weight = weightControl->getValue();
    params.darknessLevel = darknessLevelControl->getValue();
    params.lightnessLevel = lightnessLevelControl->getValue();
    params.amount = amountControl->getValue();

    return params;
}

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "LinearMatchProcess.h"
#include "controls/ProcessButtonIcons.h"
#include "controls/ImageViewControl.h"
#include "controls/ImageSelectorTooltipBuilder.h"
#include "controls/ProcessPageLayout.h"
#include "processes/ProcessCommonUtils.h"
#include "processes/StretchProcessSupport.h"

#include <fmt/format.h>

namespace
{

void addReferenceImageItem(QComboBox* selector, const ImageViewControl* control)
{
    if (!selector || !control)
    {
        return;
    }

    selector->addItem(QString::fromUtf8(control->getUniqueName()));
    selector->setItemData(selector->count() - 1, an::ui::buildImageSelectorTooltip(control), Qt::ToolTipRole);
}

} // anonymous namespace

LinearMatchProcess::LinearMatchProcess(ImageViewControl* control)
    : an::ui::TypedProcessControl<LinearMatchSettings>(control, getProcessNameStatic())
{
    m_ui = an::ui::processes::buildLinearMatchProcessUi(this);
    setProcessDescription(QStringLiteral("Match the target image linear response to a selected reference image."));

    initializeStandardProcess(m_ui.horizontalLayoutMain, m_ui.previewLayout, m_ui.preview, m_ui.buttonBox,
                              m_ui.targetImageSelector, nullptr,
                              /*supportPerChannel=*/false,
                              /*showWaitingSpinner=*/false);

    QObject::connect(m_ui.referenceImageSelector, &QComboBox::currentTextChanged, this,
                     &LinearMatchProcess::on_referenceImageSelector_currentTextChanged);
    INIT_D_SPINBOX_CTRL(rejectLowControl, m_ui.rejectLowValue, m_ui.rejectLowSlider,
                        &LinearMatchProcess::on_rejectLowChanged);
    INIT_D_SPINBOX_CTRL(rejectHighControl, m_ui.rejectHighValue, m_ui.rejectHighSlider,
                        &LinearMatchProcess::on_rejectHighChanged);

    updateWindowTitle();
    rebuildReferenceImageSelector();

    m_FixedLayout = false;
    setupPreviewControl(false);

    refreshTheme();
}

void LinearMatchProcess::onImageUpdated(ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onImageUpdated(ctrl);
    if (ctrl == m_image_view_control)
    {
        rebuildReferenceImageSelector(m_ui.referenceImageSelector->currentText());
    }
}

void LinearMatchProcess::onViewControlUpdated(const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlUpdated(ctrl);
    rebuildReferenceImageSelector(m_ui.referenceImageSelector->currentText());
}

void LinearMatchProcess::onViewControlCreated(const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlCreated(ctrl);
    if (ctrl != m_image_view_control && imageIsCompatible(ctrl))
    {
        addReferenceImageItem(m_ui.referenceImageSelector, ctrl);
    }
}

void LinearMatchProcess::onViewControlDestroyed(const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlDestroyed(ctrl);
    auto imageName = QString::fromUtf8(ctrl->getUniqueName());
    int idx = m_ui.referenceImageSelector->findText(imageName);
    if (idx != -1)
    {
        if (m_ui.referenceImageSelector->currentText() == imageName)
        {
            m_ui.referenceImageSelector->setCurrentText(NO_IMAGE_STR);
        }

        m_ui.referenceImageSelector->removeItem(idx);
    }
    updateApplyButton();
}

void LinearMatchProcess::onViewControlRenamed(const std::string& newName, const std::string& oldName,
                                              const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlRenamed(newName, oldName, ctrl);
    auto newImageName = QString::fromUtf8(newName);
    auto oldImageName = QString::fromUtf8(oldName);

    int idx = m_ui.referenceImageSelector->findText(oldImageName);
    if (idx != -1)
    {
        m_ui.referenceImageSelector->setItemText(idx, newImageName);
        m_ui.referenceImageSelector->setItemData(idx, an::ui::buildImageSelectorTooltip(ctrl), Qt::ToolTipRole);
    }
}

void LinearMatchProcess::onViewControlChanged(ImageViewControl* oldCtrl, ImageViewControl* newCtrl)
{
    if (!isViewControlSupported(newCtrl))
    {
        close();
    }
    else
    {
        ImageRTPreviewControl::onViewControlChanged(oldCtrl, newCtrl);
        rebuildReferenceImageSelector();
    }
}

std::string LinearMatchProcess::getProcessNameStatic()
{
    return "Linear Match";
}

bool LinearMatchProcess::requiresExclusiveAccessStatic()
{
    return false;
}

void LinearMatchProcess::refreshTheme()
{
    ImageProcessControl::refreshTheme();
    if (const auto iconProvider = process_utils::currentIconProvider())
    {
        process_utils::applyDialogButtonBoxIcons(m_ui.buttonBox, iconProvider.get());
    }
}

LinearMatchProcess::~LinearMatchProcess() {}

void LinearMatchProcess::rebuildReferenceImageSelector(const QString& preferredSelection)
{
    const QString desiredSelection = preferredSelection.isEmpty() ? NO_IMAGE_STR : preferredSelection;

    const QSignalBlocker blocker(m_ui.referenceImageSelector);
    m_ui.referenceImageSelector->clear();
    m_ui.referenceImageSelector->addItem(NO_IMAGE_STR);

    for (auto* viewControl : process_utils::listViewControls())
    {
        if (viewControl == nullptr || viewControl == m_image_view_control || !imageIsCompatible(viewControl))
        {
            continue;
        }

        addReferenceImageItem(m_ui.referenceImageSelector, viewControl);
    }

    const int selectionIndex = m_ui.referenceImageSelector->findText(desiredSelection);
    m_ui.referenceImageSelector->setCurrentIndex(selectionIndex != -1 ? selectionIndex : 0);
    updateApplyButton();
}

void LinearMatchProcess::updateApplyButton()
{
    m_ui.buttonBox->button(QDialogButtonBox::Apply)
        ->setEnabled(!m_ExecutionInProgress && m_ui.referenceImageSelector->currentText() != NO_IMAGE_STR);
}

LinearMatchProcess::Settings LinearMatchProcess::settings() const
{
    Settings asked{.referenceName = m_ui.referenceImageSelector->currentText(),
                   .range = an::ui::processes::FractionRange{.lowest = rejectLowControl->getValue(),
                                                             .highest = rejectHighControl->getValue()}};
    if (const ImageViewControl* referenceView = referenceViewNamed(asked.referenceName);
        referenceView != nullptr && referenceView->hasImage())
    {
        asked.reference = referenceView->document().asset();
    }
    asked.target = m_image_view_control != nullptr ? m_image_view_control->document().asset() : nullptr;
    asked.area = previewArea();
    return asked;
}

LinearMatchSettings LinearMatchProcess::getParams() const
{
    return settings();
}

std::string LinearMatchProcess::stepDescription(const Settings& settings, const std::string& targetName,
                                                const bool sequence)
{
    return fmt::format("Target {} '{}', Reference image '{}', Reject Low: {}, Reject High: {}",
                       sequence ? "sequence" : "image", targetName, settings.referenceName.toStdString(),
                       settings.range.lowest, settings.range.highest);
}

ImageViewControl* LinearMatchProcess::referenceViewNamed(const QString& name) const
{
    if (name == NO_IMAGE_STR || m_image_view_control == nullptr ||
        name == QString::fromStdString(m_image_view_control->getUniqueName()))
    {
        return nullptr;
    }
    return process_utils::findViewControlByName(name);
}

an::ui::ProcessStep LinearMatchProcess::describeTypedProcessStep(const LinearMatchSettings& params) const
{
    return an::ui::ProcessStep{
        .name = historyStepName(),
        .description = stepDescription(
            params, m_image_view_control != nullptr ? m_image_view_control->getUniqueName() : std::string(),
            m_image_view_control != nullptr && m_image_view_control->isSequence())};
}

std::vector<std::shared_ptr<const an::consumer::ImageAsset>>
LinearMatchProcess::typedImagesRead(const LinearMatchSettings& params) const
{
    // The reference is another view's image, leased before the run is admitted.
    if (params.reference == nullptr)
    {
        return {};
    }
    return {params.reference};
}

bool LinearMatchProcess::isTypedIdentity(const LinearMatchSettings& params) const
{
    // Without a reference there is nothing to match to: the preview shows the image as it is.
    return params.reference == nullptr;
}

an::Status LinearMatchProcess::executeTypedProcessImpl(const an::ui::ProcessSource& source,
                                                       an::ui::ProcessDestination& destination,
                                                       const an::ui::ProcessRun& run, const LinearMatchSettings& params,
                                                       an::ui::ExecutionScope& scope)
{
    if (params.reference == nullptr)
    {
        return an::Status::failure(an::ErrorCode::InvalidArgument, "Choose the reference image to match.");
    }
    an::Result<an::ui::processes::ReferenceRead> reference = an::ui::processes::ReferenceRead::read(
        scope, an::ui::processes::ToolReference{.asset = params.reference}, source);
    if (!reference.hasValue())
    {
        return reference.status();
    }
    // A run over a view of the target - a preview area, or what an interactive frame runs over - is matched by the
    // match of the whole target, so the view shows what the Apply writes there.
    an::Result<an::FrameNormalization> match = [&]() -> an::Result<an::FrameNormalization> {
        if (!an::ui::processes::readsViewOfTarget(run, params.area))
        {
            return an::ui::processes::measureLinearMatch(scope, source, reference->source(), params.range);
        }
        if (params.target == nullptr)
        {
            return an::Status::failure(an::ErrorCode::NotInitialized, "the preview's image is not known");
        }
        // The framework holds the target still while a view of it is processed; a writer waiting for it means the
        // image is changing, and the preview is asked for again.
        an::Result<an::consumer::AssetReadLease> whole = params.target->tryRead();
        if (!whole.hasValue())
        {
            return an::Status::failure(an::ErrorCode::Cancelled, "the image changes; the preview is asked for again");
        }
        return an::ui::processes::measureLinearMatch(scope, an::ui::ProcessSource::of(*whole), reference->source(),
                                                     params.range);
    }();
    if (!match.hasValue())
    {
        return match.status();
    }
    an::Result<an::consumer::ImageAsset> matched = an::ui::processes::applyLinearMatch(scope, source, *match);
    if (!matched.hasValue())
    {
        return matched.status();
    }
    return destination.replace(std::move(*matched));
}

bool LinearMatchProcess::isPreviewEnabled() const
{
    return m_ui.preview->isChecked();
}

void LinearMatchProcess::enablePreview(bool enabled)
{
    m_ui.preview->setChecked(enabled);
}

void LinearMatchProcess::resetSettings()
{
    ImageRTPreviewControl::resetSettings();
    rejectLowControl->setValue(0.0);
    rejectHighControl->setValue(0.92);
    if (m_ui.preview->isChecked())
    {
        schedulePreviewProcessExecution();
    }
}

void LinearMatchProcess::settingsUpdatedImpl()
{
    updateApplyButton();
}

void LinearMatchProcess::enableProcessControlsImpl(bool enabled)
{
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Reset)->setEnabled(enabled);
    m_ui.referenceImageSelector->setEnabled(enabled);
    rejectLowControl->setEnabled(enabled);
    rejectHighControl->setEnabled(enabled);
    if (enabled)
    {
        updateApplyButton();
    }
    else
    {
        m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(false);
    }
}

bool LinearMatchProcess::imageIsCompatible(const ImageViewControl* candidate) const
{
    const std::uint32_t channels = an::ui::processes::channelCountOf(m_image_view_control);
    return channels != 0u && an::ui::processes::channelCountOf(candidate) == channels;
}

void LinearMatchProcess::on_referenceImageSelector_currentTextChanged(const QString&)
{
    settingsUpdated();
}

void LinearMatchProcess::on_rejectLowChanged(double)
{
    settingsUpdated();
}

void LinearMatchProcess::on_rejectHighChanged(double)
{
    settingsUpdated();
}

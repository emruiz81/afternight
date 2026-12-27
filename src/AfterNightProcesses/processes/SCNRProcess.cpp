// SCNR's window and body.
//
// The suppression it runs is a derived work of the SCNR of Siril (https://gitlab.com/free-astro/siril,
// `siril/src/filters/scnr.c` at commit 0f6fe646298d29651a2c11eaed2cb6a11d957006), whose file states
// `Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)` and
// `Copyright (C) 2012-2023 team free-astro (see more in AUTHORS file)` under the GNU General Public License, version 3
// or any later version, under which this file is distributed. `SCNRProcess.h` says what is Siril's, and
// `docs/dev/SCNR_PROVENANCE.md` is the provenance note.

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "SCNRProcess.h"
#include "ProcessCommonUtils.h"
#include "controls/ProcessButtonIcons.h"
#include "controls/ImageViewControl.h"

#include <fmt/format.h>

SCNRProcess::SCNRProcess(ImageViewControl* control)
    : an::ui::TypedProcessControl<SCNRSettings>(control, getProcessNameStatic())
{
    m_ui = an::ui::processes::buildSCNRProcessUi(this);
    setProcessDescription(QStringLiteral("Suppress green color casts using selectable SCNR protection models."));

    initializeStandardProcess(m_ui.horizontalLayoutMain, m_ui.previewLayout, m_ui.preview, m_ui.buttonBox,
                              m_ui.targetImageSelector, nullptr,
                              /*supportPerChannel=*/false,
                              /*showWaitingSpinner=*/false);
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);

    for (const QString& label : an::ui::processes::scnrProtectionLabels())
    {
        m_ui.protectionType->addItem(label);
    }
    m_ui.protectionType->setCurrentText(QStringLiteral("Average Neutral"));

    QObject::connect(m_ui.protectionType, &QComboBox::currentTextChanged, this,
                     &SCNRProcess::on_protectionType_currentTextChanged);
    QObject::connect(m_ui.preserveLightness, &QCheckBox::checkStateChanged, this,
                     &SCNRProcess::on_preserveLightnessChanged);
    INIT_D_SPINBOX_CTRL(amountControl, m_ui.amountValue, m_ui.amountSlider, &SCNRProcess::on_amountChanged);
    amountControl->setValue(1.0);
    updateAmountState();

    updateWindowTitle();

    m_FixedLayout = false;
    setupPreviewControl(false);

    refreshTheme();
}

std::string SCNRProcess::getProcessNameStatic()
{
    return "SCNR";
}

bool SCNRProcess::requiresExclusiveAccessStatic()
{
    return false;
}

void SCNRProcess::refreshTheme()
{
    ImageProcessControl::refreshTheme();
    if (const auto iconProvider = process_utils::currentIconProvider())
    {
        process_utils::applyDialogButtonBoxIcons(m_ui.buttonBox, iconProvider.get());
    }
}

SCNRProcess::~SCNRProcess() {}

void SCNRProcess::updateAmountState()
{
    // Only the two mask methods mix green back in proportion to the amount.
    const std::optional<an::ChromaticNoiseMethod> method =
        an::ui::processes::scnrMethodFromLabel(m_ui.protectionType->currentText());
    amountControl->setEnabled(method == an::ChromaticNoiseMethod::MaximumMask ||
                              method == an::ChromaticNoiseMethod::AdditiveMask);
}

void SCNRProcess::on_protectionType_currentTextChanged(const QString&)
{
    updateAmountState();
    settingsUpdated();
}

void SCNRProcess::on_amountChanged(double)
{
    settingsUpdated();
}

void SCNRProcess::on_preserveLightnessChanged(Qt::CheckState)
{
    settingsUpdated();
}

bool SCNRProcess::isPreviewEnabled() const
{
    return m_ui.preview->isChecked();
}

void SCNRProcess::enablePreview(bool enabled)
{
    m_ui.preview->setChecked(enabled);
}

void SCNRProcess::resetSettings()
{
    ImageRTPreviewControl::resetSettings();
    m_ui.protectionType->setCurrentText(QStringLiteral("Average Neutral"));
    amountControl->setValue(1.0);
    m_ui.preserveLightness->setChecked(true);
    updateAmountState();
    if (m_ui.preview->isChecked())
    {
        schedulePreviewProcessExecution();
    }
}

void SCNRProcess::settingsUpdatedImpl() {}

void SCNRProcess::enableProcessControlsImpl(bool enabled)
{
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Reset)->setEnabled(enabled);
    m_ui.protectionType->setEnabled(enabled);
    m_ui.preserveLightness->setEnabled(enabled);
    if (enabled)
    {
        updateAmountState();
    }
    else
    {
        amountControl->setEnabled(false);
    }
}

SCNRProcess::Settings SCNRProcess::settings() const
{
    Settings asked;
    asked.protection = m_ui.protectionType->currentText();
    asked.suppression.method =
        an::ui::processes::scnrMethodFromLabel(asked.protection).value_or(an::ChromaticNoiseMethod::AverageNeutral);
    asked.suppression.amount = amountControl->getValue();
    asked.suppression.preserveLightness = m_ui.preserveLightness->isChecked();
    return asked;
}

SCNRSettings SCNRProcess::getParams() const
{
    return settings();
}

std::string SCNRProcess::stepDescription(const Settings& settings)
{
    // The amount takes part in the two mask methods alone, and is named with them.
    const bool masked = settings.suppression.method == an::ChromaticNoiseMethod::MaximumMask ||
                        settings.suppression.method == an::ChromaticNoiseMethod::AdditiveMask;
    return fmt::format("Protection Method {}{}, preserve lightness {}", settings.protection.toStdString(),
                       masked ? fmt::format(", amount {}", settings.suppression.amount) : std::string(),
                       settings.suppression.preserveLightness);
}

an::ui::ProcessStep SCNRProcess::describeTypedProcessStep(const SCNRSettings& params) const
{
    return an::ui::ProcessStep{.name = historyStepName(), .description = stepDescription(params)};
}

an::ui::PreviewScaling SCNRProcess::previewScaling() const
{
    // Each pixel's colour is suppressed alone, so an interactive frame may run over a reduction of the target.
    return an::ui::PreviewScaling::Decimated;
}

an::Status SCNRProcess::executeTypedProcessImpl(const an::ui::ProcessSource& source,
                                                an::ui::ProcessDestination& destination, const an::ui::ProcessRun&,
                                                const SCNRSettings& params, an::ui::ExecutionScope& scope)
{
    // The framework weighs the result by the view's mask, so the suppression is handed none.
    an::Result<an::consumer::ImageAsset> suppressed =
        an::ui::processes::suppressGreen(scope, source, params.suppression, an::ui::processes::ViewMaskSnapshot{});
    if (!suppressed.hasValue())
    {
        return suppressed.status();
    }
    return destination.replace(std::move(*suppressed));
}

bool SCNRProcess::isViewControlSupported(const ImageViewControl* ctrl)
{
    return an::ui::processes::showsRgbImage(ctrl);
}

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightProcessesExport.h"

#include "processes/ColorToolsSupport.h"
#include "processes/SCNRProcessUiBuilder.h"
#include "controls/QSliderSpinBox.h"
#include "controls/TypedProcessControl.h"

#include <AfterNightEngine/Algorithms/NoiseReduction/NoiseReduction.h>

#include <QString>

#include <memory>
#include <string>

class ImageViewControl;

/// What an SCNR run asks for.
struct SCNRSettings
{
    /// The protection method's text, as the dialog lists it.
    QString protection;

    /// What the suppression runs with.
    an::ui::processes::GreenSuppression suppression;
};

/// The SCNR window: suppresses the green of its view's colour image, or of every frame of its sequence, by one of four
/// protection methods, and previews the result. The dialog is read on the GUI thread when a run is issued; the
/// suppression runs on a worker, the framework weighs it by the view's mask, and the window stays open for another
/// run.
class AFTERNIGHTPROCESSES_API SCNRProcess : public an::ui::TypedProcessControl<SCNRSettings>
{
public:
    SCNRProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    /// What the dialog asks for.
    using Settings = SCNRSettings;

    /// What the dialog asks for now. GUI thread.
    [[nodiscard]] Settings settings() const;

    /// The history step a run of these settings records.
    [[nodiscard]] static std::string stepDescription(const Settings& settings);

    ~SCNRProcess();

protected:
    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const SCNRSettings& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessStep describeTypedProcessStep(const SCNRSettings& params) const override;
    [[nodiscard]] an::ui::PreviewScaling previewScaling() const override;

private:
    void on_protectionType_currentTextChanged(const QString& text);
    void on_amountChanged(double value);
    void on_preserveLightnessChanged(Qt::CheckState state);

    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;
    void resetSettings() override;
    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;
    void refreshTheme() override;
    [[nodiscard]] SCNRSettings getParams() const override;

    bool isViewControlSupported(const ImageViewControl* ctrl) override;

    /// Enables the amount for the two mask methods, the only ones that read it.
    void updateAmountState();

    QSliderDoubleSpinBoxUPtr amountControl;

    an::ui::processes::SCNRProcessUiElements m_ui;
};

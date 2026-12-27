/// @file
/// SCNR: the green of a colour image held to one of four ceilings, its lightness optionally kept.
///
/// The suppression is `reduceImageChromaticNoise`, a derived work of the SCNR of Siril, by Cyril Richard and Vincent
/// Hourdin for team free-astro (https://gitlab.com/free-astro/siril, `siril/src/filters/scnr.c` at commit
/// 0f6fe646298d29651a2c11eaed2cb6a11d957006), whose file states
/// `Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)` and
/// `Copyright (C) 2012-2023 team free-astro (see more in AUTHORS file)` under the GNU General Public License, version 3
/// or any later version, under which this window is distributed. The four protection methods in Siril's order, the
/// amount of the two mask methods and the lightness option are Siril's; the window, its preview and its history are
/// AfterNight's. `Algorithms/NoiseReduction/NoiseReduction.h` credits the engine's part, and
/// `docs/dev/SCNR_PROVENANCE.md` is the provenance note.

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

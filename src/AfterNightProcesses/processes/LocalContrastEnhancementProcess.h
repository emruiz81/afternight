// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// Local Contrast Enhancement: the source plus the weight times its difference from a wide Gaussian blur, the part
/// above the blur weighed by the lightness level and the part below it by the darkness level, the blur repeating the
/// edge sample beyond the frame - one engine operation, the detail filter's asymmetric unsharp mask.
///
/// A derived work of "Local Contrast Enhancement" (`fx_LCE`), a filter of the G'MIC community filters by Arto Huotari
/// and PhotoComiX, latest update 2013/03/23, whose note credits the original unsharp-mask code to David Tschumperlé:
/// https://github.com/GreycLab/gmic-community/blob/master/include/arto_huotari.gmic. The file states no copyright
/// line; it says "All filters lisenced under the same Cecill lisence as G'MIC", and the CeCILL licence lets a work that
/// includes it be distributed under the GNU GPL, under which AfterNight distributes this derived work. Upstream's are
/// the method - the difference from a blur at the spatial radius, taken by the weight, its part above zero by the
/// lightness level and its part below zero by the darkness level, the blur repeating the edge sample - and the four
/// parameters with their ranges and defaults. AfterNight's are the restatement as the engine's detail filter, the
/// exact Gaussian where upstream blurs by a recursive approximation of one, the clamp to full scale, the preview and
/// the modulation. `docs/dev/LOCAL_CONTRAST_PROVENANCE.md` is the provenance note.

#pragma once

#include "AfterNightProcessesExport.h"

#include <QtWidgets/QMainWindow>
#include "processes/LocalContrastEnhancementProcessUiBuilder.h"
#include "controls/TypedProcessControl.h"
#include "controls/QSliderSpinBox.h"

#include <readerwriterqueue/readerwriterqueue.h>

class ImageViewControl;

struct LocalContrastEnhancementParams
{
    double spatialRadius = 0.0;
    double weight = 0.0;
    double darknessLevel = 0.0;
    double lightnessLevel = 0.0;
    double amount = 1.0;
};

class AFTERNIGHTPROCESSES_API LocalContrastEnhancementProcess
    : public an::ui::TypedProcessControl<LocalContrastEnhancementParams>
{
public:
    LocalContrastEnhancementProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    ~LocalContrastEnhancementProcess();

private:
    void on_spatialRadiusChanged(double value);
    void on_weightChanged(double value);
    void on_darknessLevelChanged(double value);
    void on_lightnessLevelChanged(double value);
    void on_amountChanged(double value);

private:
    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;
    [[nodiscard]] an::ui::PreviewScaling previewScaling() const override;
    [[nodiscard]] std::uint32_t typedPreviewRegionMargin(const LocalContrastEnhancementParams& params) const override;
    an::Status executeTypedProcessIteration(const an::ChannelScopeInput& input, const an::ChannelScopeOutput& output,
                                            const an::ui::ProcessRun& run, const LocalContrastEnhancementParams& params,
                                            an::ui::ExecutionScope& scope) override;
    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const LocalContrastEnhancementParams& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessStep
    describeTypedProcessStep(const LocalContrastEnhancementParams& params) const override;

    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;

    void resetSettings() override;

    ProgressDialogControl* getProgressDialogControl(const bool forSequence) override;
    [[nodiscard]] LocalContrastEnhancementParams getParams() const override;
    double getTypedModulationFromParams(const LocalContrastEnhancementParams& params) override;

    QSliderDoubleSpinBoxUPtr spatialRadiusControl;
    QSliderDoubleSpinBoxUPtr weightControl;
    QSliderDoubleSpinBoxUPtr darknessLevelControl;
    QSliderDoubleSpinBoxUPtr lightnessLevelControl;
    QSliderDoubleSpinBoxUPtr amountControl;

    an::ui::processes::LocalContrastEnhancementProcessUiElements m_ui;
};

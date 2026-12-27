// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightProcessesExport.h"

#include "controls/QSliderSpinBox.h"
#include "controls/TypedProcessControl.h"
#include "processes/ExposureCorrectionProcessUiBuilder.h"

class ImageViewControl;

struct ExposureCorrectionParams
{
    double exposure = 0.0;
};

/// Exposure correction over the channel or colour component the dialog's selector names, in stops: every sample
/// multiplied by two raised to the setting - a stop doubles the light, minus one halves it - and held to the unit
/// interval, one fused pointwise program of the engine's exposure and a clamp.
class AFTERNIGHTPROCESSES_API ExposureCorrectionProcess : public an::ui::TypedProcessControl<ExposureCorrectionParams>
{
public:
    ExposureCorrectionProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    ~ExposureCorrectionProcess();

    /// The factor a setting multiplies every sample by.
    ///
    /// @param stops the dialog's setting, in stops.
    /// @return two raised to the setting: one at zero, two at one stop, a half at minus one.
    [[nodiscard]] static double exposureFactor(double stops) noexcept;

protected:
    an::Status executeTypedProcessIteration(const an::ChannelScopeInput& input, const an::ChannelScopeOutput& output,
                                            const an::ui::ProcessRun& run, const ExposureCorrectionParams& params,
                                            an::ui::ExecutionScope& scope) override;
    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const ExposureCorrectionParams& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessBodyCoverage
    typedProcessBodyCoverage(const ExposureCorrectionParams& params) const override;
    [[nodiscard]] bool isTypedIdentity(const ExposureCorrectionParams& params) const override;
    [[nodiscard]] an::ui::ProcessStep describeTypedProcessStep(const ExposureCorrectionParams& params) const override;
    [[nodiscard]] an::ui::PreviewScaling previewScaling() const override;
    [[nodiscard]] bool mapsEachChannelAlone() const override;

private:
    void on_exposureChanged(double value);
    void refreshTheme() override;

    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;

    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;

    void resetSettings() override;
    [[nodiscard]] ExposureCorrectionParams getParams() const override;

    an::ui::processes::ExposureCorrectionProcessUiElements m_ui;
    QSliderDoubleSpinBoxUPtr exposureControl;
};

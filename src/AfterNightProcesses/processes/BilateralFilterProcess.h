// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightProcessesExport.h"

#include "processes/BilateralFilterProcessUiBuilder.h"
#include "controls/TypedProcessControl.h"
#include "controls/QSliderSpinBox.h"

#include <AfterNightEngine/Core/Result.h>

#include <cstdint>
#include <optional>

class ImageViewControl;

struct BilateralFilterParams
{
    /// Whether Sigma Color is the one the noise measured in the target set.
    bool sigmaColorFromImage = true;

    double diameter = 0.0;
    double sigmaSpace = 0.0;
    double sigmaColor = 0.0;
    double amount = 1.0;
};

class AFTERNIGHTPROCESSES_API BilateralFilterProcess : public an::ui::TypedProcessControl<BilateralFilterParams>
{
public:
    BilateralFilterProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    ~BilateralFilterProcess();

    void refreshTheme() override;

    /// The Sigma Color a measured noise level sets: three times it, held to the control's range.
    ///
    /// @param noise the noise measured in the target, as a fraction of full scale.
    /// @return the colour sigma, from 0 to 1.
    [[nodiscard]] static double sigmaColorOfNoise(double noise) noexcept;

    /// Whether the noise of the target is being measured.
    [[nodiscard]] bool isMeasuringNoise() const noexcept;

    /// The Sigma Color the noise measured in the target sets, once a measurement has landed.
    [[nodiscard]] std::optional<double> measuredSigmaColor() const noexcept;

private:
    void on_diameterChanged(double value);
    void on_sigmaSpaceChanged(double value);
    void on_sigmaColorChanged(double value);
    void on_amountChanged(double value);
    void onSigmaColorFromImageToggled(bool checked);

    void onViewControlChanged(ImageViewControl* oldCtrl, ImageViewControl* newCtrl) override;

    /// Measures the noise of the target on the thread pool; what lands sets Sigma Color while From the image is
    /// ticked.
    void measureTargetNoise();
    void landNoiseMeasurement(std::uint64_t generation, an::Result<double> noise);

    /// Sets Sigma Color to the measured one, when there is one, as the person's own value is not.
    void showMeasuredSigmaColor();

private:
    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;
    an::Status executeTypedProcessIteration(const an::ChannelScopeInput& input, const an::ChannelScopeOutput& output,
                                            const an::ui::ProcessRun& run, const BilateralFilterParams& params,
                                            an::ui::ExecutionScope& scope) override;
    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const BilateralFilterParams& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessStep describeTypedProcessStep(const BilateralFilterParams& params) const override;
    [[nodiscard]] an::ui::PreviewScaling previewScaling() const override;
    [[nodiscard]] std::uint32_t typedPreviewRegionMargin(const BilateralFilterParams& params) const override;

    void resetSettings() override;

    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;

    void initialize();

    ProgressDialogControl* getProgressDialogControl(const bool forSequence) override;
    [[nodiscard]] BilateralFilterParams getParams() const override;
    double getTypedModulationFromParams(const BilateralFilterParams& params) override;

    QSliderDoubleSpinBoxUPtr diameterControl;
    QSliderDoubleSpinBoxUPtr sigmaSpaceControl;
    QSliderDoubleSpinBoxUPtr sigmaColorControl;
    QSliderDoubleSpinBoxUPtr amountControl;

    /// The measurement whose answer is waited for; an older one's is dropped.
    std::uint64_t m_noiseGeneration = 0u;
    bool m_measuringNoise = false;
    std::optional<double> m_measuredSigmaColor;
    /// Set while the measured value is written into Sigma Color, which is then not the person's.
    bool m_showingMeasuredSigma = false;

    an::ui::processes::BilateralFilterProcessUiElements m_ui;
};

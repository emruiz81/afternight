/// @file
/// ArcSinh Stretch: the modified arcsinh curve of the engine's stretch family over the stored channels, or over an RGB
/// image's luminance with the channels scaled by one factor, with a preview.
///
/// The curve is computed by `Algorithms/Pointwise/Stretch.h`, a derived work of Siril's generalized hyperbolic
/// transforms, by Francois Meyer and team free-astro (https://gitlab.com/free-astro/siril, `siril/src/filters/ght.c`
/// and the `rgbblend` of `siril/src/core/arithm.c` at commit 72503e4be1b1cc355272fc61da2f1cb603d0c47d), whose files
/// state `Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)` and
/// `Copyright (C) 2012-2024 team free-astro (see more in AUTHORS file)` under the GNU General Public License, version 3
/// or any later version, and of GeneralisedHyperbolicStretch 2.2.9, a PixInsight script by Mike Cranfield
/// (https://github.com/mikec1485/GHS at commit 9a2604c33d4271f366ecef588863bace60c01049), which states
/// `Copyright (C) 2021-2024 Mike Cranfield` under version 3 of that licence alone. The arcsinh curve is Siril's and the
/// colour mode the script's; the window, its preview and its history are AfterNight's.
/// `docs/dev/GENERALIZED_HYPERBOLIC_STRETCH_PROVENANCE.md` is the provenance note.

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightProcessesExport.h"

#include "controls/QSliderSpinBox.h"
#include "controls/TypedProcessControl.h"
#include "processes/ArcSinhStretchProcessUiBuilder.h"

class ImageViewControl;

struct ArcSinhStretchParams
{
    double stretchFactor = 0.0;
    double blackPoint = 0.0;
    bool humanWeightedLuminance = false;
};

/// The arcsinh stretch over the whole image: each sample moved off the black point and rescaled to the unit interval,
/// then the engine's inverse-hyperbolic-sine curve applied to a colour image's luminance - the human-weighted Rec. 709
/// one or the even mean - and every channel scaled by the luminance's ratio, held to the unit interval, or to a grey
/// image's one channel.
class AFTERNIGHTPROCESSES_API ArcSinhStretchProcess : public an::ui::TypedProcessControl<ArcSinhStretchParams>
{
public:
    ArcSinhStretchProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    ~ArcSinhStretchProcess();

protected:
    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const ArcSinhStretchParams& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessBodyCoverage
    typedProcessBodyCoverage(const ArcSinhStretchParams& params) const override;
    [[nodiscard]] an::ui::ProcessStep describeTypedProcessStep(const ArcSinhStretchParams& params) const override;

private:
    void on_stretchFactorChanged(double value);
    void on_blackPointChanged(double value);
    void refreshTheme() override;

    void on_HumanWeightedLuminanceClicked(Qt::CheckState state);

    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;

    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;

    void resetSettings() override;

    void previewControlStarted() override;
    void previewControlClosed() override;
    [[nodiscard]] ArcSinhStretchParams getParams() const override;

    QSliderDoubleSpinBoxUPtr stretchFactorControl;
    QSliderDoubleSpinBoxUPtr blackPointControl;

    an::ui::processes::ArcSinhStretchProcessUiElements m_ui;
};

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightControlsExport.h"

#include <QtWidgets/QMainWindow>
#include "StarsFilterControlUiBuilder.h"

#include "StarsFilterWindow.h"
#include "controls/QSliderSpinBox.h"

// The star profiler's stars-filter window: its layout offers the instrumental magnitude, brightest first, the mean full
// width - a star's size whatever its shape - and the major and minor full widths.
class AFTERNIGHTCONTROLS_API StarsFilterControl : public StarsFilterWindow
{
public:
    StarsFilterControl(StarsFilterControlHandler* parent);

    // The window's controls, for the cases that drive it.
    [[nodiscard]] const an::ui::controls::StarsFilterControlUiElements& ui() const;

    ~StarsFilterControl();

private:
    QSliderDoubleSpinBoxUPtr magMinControl;
    QSliderDoubleSpinBoxUPtr magMaxControl;
    QSliderDoubleSpinBoxUPtr fwhmMinControl;
    QSliderDoubleSpinBoxUPtr fwhmMaxControl;
    QSliderDoubleSpinBoxUPtr fwhmxMinControl;
    QSliderDoubleSpinBoxUPtr fwhmxMaxControl;
    QSliderDoubleSpinBoxUPtr fwhmyMinControl;
    QSliderDoubleSpinBoxUPtr fwhmyMaxControl;
    QSliderDoubleSpinBoxUPtr randomSelectionControl;

    an::ui::controls::StarsFilterControlUiElements m_ui;
};

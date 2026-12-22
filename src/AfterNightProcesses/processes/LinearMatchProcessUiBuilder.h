// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include <QPushButton>
#include <QtCore/QVariant>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLayout>
#include <QtWidgets/QSizePolicy>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include "controls/RTPreviewUiCommon.h"
#include "theme/AnDesignTokens.h"

namespace an::ui::processes
{

/// The Linear Match window's controls beside its preview: the reference, the two limits a measured sample lies within,
/// the target, the preview's checkbox and the Apply, Close and Reset buttons.
struct LinearMatchProcessUiElements
{
    QHBoxLayout* horizontalLayoutMain = nullptr;
    QVBoxLayout* previewLayout = nullptr;
    QComboBox* referenceImageSelector = nullptr;
    QDoubleSpinBox* rejectLowValue = nullptr;
    QSlider* rejectLowSlider = nullptr;
    QDoubleSpinBox* rejectHighValue = nullptr;
    QSlider* rejectHighSlider = nullptr;
    QComboBox* targetImageSelector = nullptr;
    QCheckBox* preview = nullptr;
    QDialogButtonBox* buttonBox = nullptr;
};

inline LinearMatchProcessUiElements buildLinearMatchProcessUi(QWidget* parent)
{
    LinearMatchProcessUiElements ui{};
    if (!parent)
    {
        return ui;
    }
    const auto& t = an::ui::tokens();

    parent->setObjectName(QStringLiteral("LinearMatchProcess"));
    parent->resize(791, 480);
    parent->setMinimumSize(QSize(300, 200));
    parent->setWindowTitle(QCoreApplication::translate("LinearMatchProcess", "Linear Match", nullptr));

    ui.horizontalLayoutMain = new QHBoxLayout(parent);
    ui.horizontalLayoutMain->setObjectName(QStringLiteral("horizontalLayoutMain"));
    ui.horizontalLayoutMain->setSpacing(t.spacing.md);
    ui.horizontalLayoutMain->setSizeConstraint(QLayout::SetMinimumSize);
    ui.horizontalLayoutMain->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);

    const auto split = rt_preview_ui::buildMainProcessSplitter(
        ui.horizontalLayoutMain, parent, QMargins(t.spacing.lg, t.spacing.sm, t.spacing.lg, t.spacing.sm));
    auto* controlsLayout = split.controlsLayout;
    auto* controlsPanel = split.controlsPanel;
    ui.previewLayout = split.previewLayout;

    auto* formLayout = new QFormLayout();
    formLayout->setObjectName(QStringLiteral("formLayout"));
    formLayout->setHorizontalSpacing(t.spacing.md);
    formLayout->setVerticalSpacing(t.spacing.sm);

    const auto label = [controlsPanel](const char* text, const char* name) {
        auto* made = new QLabel(QCoreApplication::translate("LinearMatchProcess", text, nullptr), controlsPanel);
        made->setObjectName(QString::fromLatin1(name));
        return made;
    };
    const auto limitRow = [&t, controlsPanel](QDoubleSpinBox*& value, QSlider*& slider, const char* valueName,
                                              const char* sliderName, double initial) {
        auto* row = new QHBoxLayout();
        row->setSpacing(t.spacing.sm);
        value = new QDoubleSpinBox(controlsPanel);
        value->setObjectName(QString::fromLatin1(valueName));
        // Three decimals: the slider moves in thousandths.
        value->setDecimals(3);
        value->setMaximum(1.0);
        value->setSingleStep(0.01);
        value->setValue(initial);
        value->setMinimumWidth(80);
        row->addWidget(value);
        slider = new QSlider(Qt::Horizontal, controlsPanel);
        slider->setObjectName(QString::fromLatin1(sliderName));
        slider->setMaximum(1000);
        slider->setValue(static_cast<int>(initial * 1000.0 + 0.5));
        row->addWidget(slider, 5);
        return row;
    };

    formLayout->addRow(label("Reference Image", "label"), [&]() {
        ui.referenceImageSelector = new QComboBox(controlsPanel);
        ui.referenceImageSelector->setObjectName(QStringLiteral("referenceImageSelector"));
        ui.referenceImageSelector->setMinimumWidth(150);
        ui.referenceImageSelector->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        return ui.referenceImageSelector;
    }());
    formLayout->addRow(label("Reject low", "label_2"),
                       limitRow(ui.rejectLowValue, ui.rejectLowSlider, "rejectLowValue", "rejectLowSlider", 0.0));
    formLayout->addRow(label("Reject high", "label_3"),
                       limitRow(ui.rejectHighValue, ui.rejectHighSlider, "rejectHighValue", "rejectHighSlider", 0.92));
    formLayout->addRow(label("Target Image", "label_4"), [&]() {
        ui.targetImageSelector = new QComboBox(controlsPanel);
        ui.targetImageSelector->setObjectName(QStringLiteral("targetImageSelector"));
        ui.targetImageSelector->setMinimumWidth(150);
        ui.targetImageSelector->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        return ui.targetImageSelector;
    }());
    controlsLayout->addLayout(formLayout);
    controlsLayout->addItem(new QSpacerItem(20, 20, QSizePolicy::Minimum, QSizePolicy::Expanding));

    auto* previewRow = new QHBoxLayout();
    previewRow->setObjectName(QStringLiteral("horizontalLayout_6"));
    ui.preview = new QCheckBox(QCoreApplication::translate("LinearMatchProcess", "Preview", nullptr), controlsPanel);
    ui.preview->setObjectName(QStringLiteral("preview"));
    ui.preview->setChecked(true);
    previewRow->addWidget(ui.preview);
    previewRow->addItem(new QSpacerItem(40, 20, QSizePolicy::Expanding, QSizePolicy::Minimum));
    controlsLayout->addLayout(previewRow);

    ui.buttonBox = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close | QDialogButtonBox::Reset,
                                        controlsPanel);
    ui.buttonBox->setObjectName(QStringLiteral("buttonBox"));
    controlsLayout->addWidget(ui.buttonBox);

    ui.referenceImageSelector->setToolTip(QCoreApplication::translate(
        "LinearMatchProcess", "Select the reference image whose linear statistics will be matched.", nullptr));
    const QString lowTip = QCoreApplication::translate(
        "LinearMatchProcess", "Lower rejection threshold used during linear matching.", nullptr);
    ui.rejectLowValue->setToolTip(lowTip);
    ui.rejectLowSlider->setToolTip(lowTip);
    const QString highTip = QCoreApplication::translate(
        "LinearMatchProcess", "Upper rejection threshold used during linear matching.", nullptr);
    ui.rejectHighValue->setToolTip(highTip);
    ui.rejectHighSlider->setToolTip(highTip);
    ui.targetImageSelector->setToolTip(
        QCoreApplication::translate("LinearMatchProcess", "Choose the open image to process.", nullptr));
    ui.preview->setToolTip(
        QCoreApplication::translate("LinearMatchProcess", "Enable or disable live preview updates.", nullptr));
    if (auto* close = ui.buttonBox->button(QDialogButtonBox::Close))
    {
        close->setToolTip(QCoreApplication::translate("LinearMatchProcess",
                                                      "Close this dialog without applying any changes.", nullptr));
    }
    if (auto* reset = ui.buttonBox->button(QDialogButtonBox::Reset))
    {
        reset->setToolTip(QCoreApplication::translate("LinearMatchProcess",
                                                      "Reset all parameters to their default values.", nullptr));
    }
    return ui;
}

} // namespace an::ui::processes

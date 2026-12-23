/// @file
/// The SCNR window's controls.
///
/// The protection methods it offers, in Siril's order, and the amount of the two mask methods are those of the SCNR of
/// Siril, by Cyril Richard and Vincent Hourdin for team free-astro (https://gitlab.com/free-astro/siril,
/// `siril/src/filters/scnr.c` at commit 0f6fe646298d29651a2c11eaed2cb6a11d957006), whose file states
/// `Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)` and
/// `Copyright (C) 2012-2023 team free-astro (see more in AUTHORS file)` under the GNU General Public License, version 3
/// or any later version, under which this file is distributed; their layout is AfterNight's.
/// `docs/dev/SCNR_PROVENANCE.md` is the provenance note.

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
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include "controls/RTPreviewUiCommon.h"
#include "theme/AnDesignTokens.h"

namespace an::ui::processes
{

/// The SCNR window's controls beside its preview: the protection method, the amount the two mask methods read, the
/// lightness kept, the target, the preview's checkbox and the Apply, Close and Reset buttons.
struct SCNRProcessUiElements
{
    QHBoxLayout* horizontalLayoutMain = nullptr;
    QVBoxLayout* previewLayout = nullptr;
    QComboBox* protectionType = nullptr;
    QDoubleSpinBox* amountValue = nullptr;
    QSlider* amountSlider = nullptr;
    QCheckBox* preserveLightness = nullptr;
    QComboBox* targetImageSelector = nullptr;
    QCheckBox* preview = nullptr;
    QDialogButtonBox* buttonBox = nullptr;
};

inline SCNRProcessUiElements buildSCNRProcessUi(QWidget* parent)
{
    SCNRProcessUiElements ui{};
    if (!parent)
    {
        return ui;
    }
    const auto& t = an::ui::tokens();

    parent->setObjectName(QStringLiteral("SCNRProcess"));
    parent->resize(791, 480);
    parent->setMinimumSize(QSize(300, 200));
    parent->setWindowTitle(QCoreApplication::translate("SCNRProcess", "SCNR", nullptr));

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

    auto* protectionLabel =
        new QLabel(QCoreApplication::translate("SCNRProcess", "Protection Type", nullptr), controlsPanel);
    protectionLabel->setObjectName(QStringLiteral("label"));
    formLayout->setWidget(0, QFormLayout::LabelRole, protectionLabel);

    ui.protectionType = new QComboBox(controlsPanel);
    ui.protectionType->setObjectName(QStringLiteral("protectionType"));
    ui.protectionType->setMinimumWidth(150);
    ui.protectionType->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    formLayout->setWidget(0, QFormLayout::FieldRole, ui.protectionType);

    auto* amountLabel = new QLabel(QCoreApplication::translate("SCNRProcess", "Amount", nullptr), controlsPanel);
    amountLabel->setObjectName(QStringLiteral("label_2"));
    formLayout->setWidget(1, QFormLayout::LabelRole, amountLabel);

    auto* amountLayout = new QHBoxLayout();
    amountLayout->setSpacing(t.spacing.sm);
    ui.amountValue = new QDoubleSpinBox(controlsPanel);
    ui.amountValue->setObjectName(QStringLiteral("amountValue"));
    ui.amountValue->setMaximum(1.0);
    ui.amountValue->setSingleStep(0.05);
    ui.amountValue->setValue(1.0);
    ui.amountValue->setMinimumWidth(80);
    amountLayout->addWidget(ui.amountValue);
    ui.amountSlider = new QSlider(Qt::Horizontal, controlsPanel);
    ui.amountSlider->setObjectName(QStringLiteral("amountSlider"));
    // The window binds the slider to the amount spin box through QSliderDoubleSpinBox, which spans the spin box's range
    // in a thousand steps: the full amount of 1 is the slider's end.
    ui.amountSlider->setRange(0, 1000);
    ui.amountSlider->setValue(1000);
    ui.amountSlider->setMinimumWidth(160);
    amountLayout->addWidget(ui.amountSlider);
    formLayout->setLayout(1, QFormLayout::FieldRole, amountLayout);

    auto* targetLabel = new QLabel(QCoreApplication::translate("SCNRProcess", "Target Image", nullptr), controlsPanel);
    targetLabel->setObjectName(QStringLiteral("label_7"));
    formLayout->setWidget(2, QFormLayout::LabelRole, targetLabel);

    ui.targetImageSelector = new QComboBox(controlsPanel);
    ui.targetImageSelector->setObjectName(QStringLiteral("targetImageSelector"));
    ui.targetImageSelector->setMinimumWidth(150);
    ui.targetImageSelector->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    formLayout->setWidget(2, QFormLayout::FieldRole, ui.targetImageSelector);

    controlsLayout->addLayout(formLayout);

    ui.preserveLightness =
        new QCheckBox(QCoreApplication::translate("SCNRProcess", "Preserve Lightness", nullptr), controlsPanel);
    ui.preserveLightness->setObjectName(QStringLiteral("preserveLightness"));
    ui.preserveLightness->setChecked(true);
    controlsLayout->addWidget(ui.preserveLightness);

    controlsLayout->addItem(new QSpacerItem(20, 20, QSizePolicy::Minimum, QSizePolicy::Expanding));

    auto* previewRow = new QHBoxLayout();
    previewRow->setObjectName(QStringLiteral("horizontalLayout_4"));
    ui.preview = new QCheckBox(QCoreApplication::translate("SCNRProcess", "Preview", nullptr), controlsPanel);
    ui.preview->setObjectName(QStringLiteral("preview"));
    ui.preview->setChecked(true);
    previewRow->addWidget(ui.preview);
    previewRow->addItem(new QSpacerItem(40, 20, QSizePolicy::Expanding, QSizePolicy::Minimum));
    controlsLayout->addLayout(previewRow);

    ui.buttonBox = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close | QDialogButtonBox::Reset,
                                        controlsPanel);
    ui.buttonBox->setObjectName(QStringLiteral("buttonBox"));
    controlsLayout->addWidget(ui.buttonBox);

    ui.protectionType->setToolTip(QCoreApplication::translate(
        "SCNRProcess",
        "Select the SCNR protection model used to suppress the selected cast while preserving image structure.",
        nullptr));
    const QString amountTip = QCoreApplication::translate(
        "SCNRProcess", "Strength of the SCNR correction. Higher values remove more of the selected cast.", nullptr);
    ui.amountValue->setToolTip(amountTip);
    ui.amountSlider->setToolTip(amountTip);
    ui.preserveLightness->setToolTip(QCoreApplication::translate(
        "SCNRProcess", "Keep luminance as stable as possible while applying chromatic cast reduction.", nullptr));
    ui.targetImageSelector->setToolTip(
        QCoreApplication::translate("SCNRProcess", "Choose the open image to process.", nullptr));
    ui.preview->setToolTip(
        QCoreApplication::translate("SCNRProcess", "Enable or disable live preview updates.", nullptr));
    if (auto* close = ui.buttonBox->button(QDialogButtonBox::Close))
    {
        close->setToolTip(
            QCoreApplication::translate("SCNRProcess", "Close this dialog without applying any changes.", nullptr));
    }
    if (auto* reset = ui.buttonBox->button(QDialogButtonBox::Reset))
    {
        reset->setToolTip(
            QCoreApplication::translate("SCNRProcess", "Reset all parameters to their default values.", nullptr));
    }
    return ui;
}

} // namespace an::ui::processes

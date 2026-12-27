// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "components/AnReadoutGrid.h"
#include "controls/RTPreviewUiCommon.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QSpinBox>
#include <QString>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include "theme/AnDesignTokens.h"

namespace an::ui::processes
{

/// How the two images are compared on the canvas.
enum class ImageCompareMode : unsigned char
{
    /// One image at a time, switched with the preview's switch.
    Toggle = 0,
    /// The first image left of a divider, the second right of it.
    HorizontalSplit,
    /// The first image above a divider, the second below it.
    VerticalSplit,
    /// The absolute difference of the two, times a gain.
    Difference,
    /// The two images in turn, at an interval.
    Blink
};

/// The Difference mode's gain: its range and where it starts.
inline constexpr double kImageCompareGainMinimum = 1.0;
inline constexpr double kImageCompareGainMaximum = 1000.0;
inline constexpr double kImageCompareGainDefault = 1.0;

/// The Blink mode's interval in milliseconds - the Blink Comparator's range - and where it starts.
inline constexpr int kImageCompareBlinkMinimumMs = 50;
inline constexpr int kImageCompareBlinkMaximumMs = 2000;
inline constexpr int kImageCompareBlinkDefaultMs = 500;

struct ImageCompareProcessUiElements
{
    QHBoxLayout* horizontalLayoutMain = nullptr;
    QVBoxLayout* previewLayout = nullptr;

    QScrollArea* chartScrollArea = nullptr;
    QToolButton* zoomIn = nullptr;
    QToolButton* zoomOut = nullptr;
    QToolButton* zoomReset = nullptr;
    QToolButton* gridButton = nullptr;
    QToolButton* showClippingInfo = nullptr;
    QToolButton* localChannelNormalization = nullptr;
    QToolButton* showHistogramAreas = nullptr;
    QComboBox* plotResolution = nullptr;

    QToolButton* toggleModeButton = nullptr;
    QToolButton* horizontalSplitButton = nullptr;
    QToolButton* verticalSplitButton = nullptr;
    QToolButton* differenceModeButton = nullptr;
    QToolButton* blinkModeButton = nullptr;
    QButtonGroup* compareModeGroup = nullptr;

    QDoubleSpinBox* differenceGain = nullptr;
    QSpinBox* blinkInterval = nullptr;

    QGroupBox* differenceGroupBox = nullptr;
    QLabel* differenceSummary = nullptr;
    an::ui::AnReadoutGrid* differenceReadout = nullptr;

    QComboBox* targetImageSelector = nullptr;
    QComboBox* secondImageSelector = nullptr;

    QDialogButtonBox* buttonBox = nullptr;
};

inline ImageCompareProcessUiElements buildImageCompareProcessUi(QWidget* parent)
{
    ImageCompareProcessUiElements ui;

    if (!parent)
    {
        return ui;
    }

    parent->setObjectName(QStringLiteral("ImageCompareProcess"));
    parent->resize(1000, 627);
    parent->setMinimumSize(QSize(300, 200));
    parent->setWindowTitle(QStringLiteral("Image Compare"));

    const auto& t = an::ui::tokens();

    ui.horizontalLayoutMain = new QHBoxLayout(parent);
    ui.horizontalLayoutMain->setObjectName(QStringLiteral("horizontalLayoutMain"));
    ui.horizontalLayoutMain->setSpacing(t.spacing.md);
    ui.horizontalLayoutMain->setSizeConstraint(QLayout::SetMinimumSize);
    ui.horizontalLayoutMain->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);

    const auto split = rt_preview_ui::buildMainProcessSplitter(ui.horizontalLayoutMain, parent);
    auto* controlsLayout = split.controlsLayout;
    auto* controlsPanel = split.controlsPanel;
    ui.previewLayout = split.previewLayout;

    auto* chartLayout = new QHBoxLayout();
    chartLayout->setObjectName(QStringLiteral("horizontalLayout_5"));

    ui.chartScrollArea = new QScrollArea(controlsPanel);
    ui.chartScrollArea->setObjectName(QStringLiteral("chartScrollArea"));
    ui.chartScrollArea->setMinimumSize(QSize(380, 220));
    ui.chartScrollArea->setWidgetResizable(true);

    auto* scrollAreaWidgetContents = new QWidget();
    scrollAreaWidgetContents->setObjectName(QStringLiteral("scrollAreaWidgetContents"));
    scrollAreaWidgetContents->resize(378, 218);
    ui.chartScrollArea->setWidget(scrollAreaWidgetContents);
    chartLayout->addWidget(ui.chartScrollArea);

    controlsLayout->addLayout(chartLayout);

    auto* histogramSettingsLayout = new QHBoxLayout();
    histogramSettingsLayout->setObjectName(QStringLiteral("histogramSettingsLayout_2"));
    const auto toolbar = rt_preview_ui::buildHistogramToolbar(
        controlsPanel, histogramSettingsLayout,
        {.translationContext = "ImageCompareProcess", .includeShowHistogram = false});
    ui.zoomIn = toolbar.zoomIn;
    ui.zoomOut = toolbar.zoomOut;
    ui.zoomReset = toolbar.zoomReset;
    ui.gridButton = toolbar.gridButton;
    ui.showClippingInfo = toolbar.showClippingInfo;
    ui.localChannelNormalization = toolbar.localChannelNormalization;
    ui.showHistogramAreas = toolbar.showHistogramAreas;
    ui.plotResolution = toolbar.plotResolution;

    controlsLayout->addLayout(histogramSettingsLayout);

    // Compare mode selector
    auto* compareModeLayout = new QHBoxLayout();
    compareModeLayout->setObjectName(QStringLiteral("compareModeLayout"));
    compareModeLayout->setContentsMargins(0, 0, 0, 0);

    auto* compareModeLabel = new QLabel(QStringLiteral("Mode"), controlsPanel);
    compareModeLabel->setObjectName(QStringLiteral("compareModeLabel"));
    compareModeLayout->addWidget(compareModeLabel);

    ui.toggleModeButton = new QToolButton(controlsPanel);
    ui.toggleModeButton->setObjectName(QStringLiteral("toggleModeButton"));
    rt_preview_ui::initToolbarButton(
        ui.toggleModeButton,
        QCoreApplication::translate("ImageCompareProcess", "Toggle mode (click to switch between images)"),
        QStringLiteral("flip_camera"), true);
    ui.toggleModeButton->setCheckable(true);
    ui.toggleModeButton->setChecked(true);
    compareModeLayout->addWidget(ui.toggleModeButton);

    ui.horizontalSplitButton = new QToolButton(controlsPanel);
    ui.horizontalSplitButton->setObjectName(QStringLiteral("horizontalSplitButton"));
    rt_preview_ui::initToolbarButton(
        ui.horizontalSplitButton,
        QCoreApplication::translate("ImageCompareProcess", "Horizontal split (side by side with draggable divider)"),
        QStringLiteral("swap_horiz"), true);
    ui.horizontalSplitButton->setCheckable(true);
    compareModeLayout->addWidget(ui.horizontalSplitButton);

    ui.verticalSplitButton = new QToolButton(controlsPanel);
    ui.verticalSplitButton->setObjectName(QStringLiteral("verticalSplitButton"));
    rt_preview_ui::initToolbarButton(
        ui.verticalSplitButton,
        QCoreApplication::translate("ImageCompareProcess", "Vertical split (top/bottom with draggable divider)"),
        QStringLiteral("swap_vert"), true);
    ui.verticalSplitButton->setCheckable(true);
    compareModeLayout->addWidget(ui.verticalSplitButton);

    ui.differenceModeButton = new QToolButton(controlsPanel);
    ui.differenceModeButton->setObjectName(QStringLiteral("differenceModeButton"));
    rt_preview_ui::initToolbarButton(
        ui.differenceModeButton,
        QCoreApplication::translate("ImageCompareProcess", "Difference (how far apart the two images are, times Gain)"),
        QStringLiteral("contrast"), true);
    ui.differenceModeButton->setCheckable(true);
    compareModeLayout->addWidget(ui.differenceModeButton);

    ui.blinkModeButton = new QToolButton(controlsPanel);
    ui.blinkModeButton->setObjectName(QStringLiteral("blinkModeButton"));
    rt_preview_ui::initToolbarButton(
        ui.blinkModeButton,
        QCoreApplication::translate("ImageCompareProcess", "Blink (the two images in turn, at Blink Interval)"),
        QStringLiteral("play"), true);
    ui.blinkModeButton->setCheckable(true);
    compareModeLayout->addWidget(ui.blinkModeButton);

    ui.compareModeGroup = new QButtonGroup(parent);
    ui.compareModeGroup->setExclusive(true);
    ui.compareModeGroup->addButton(ui.toggleModeButton, static_cast<int>(ImageCompareMode::Toggle));
    ui.compareModeGroup->addButton(ui.horizontalSplitButton, static_cast<int>(ImageCompareMode::HorizontalSplit));
    ui.compareModeGroup->addButton(ui.verticalSplitButton, static_cast<int>(ImageCompareMode::VerticalSplit));
    ui.compareModeGroup->addButton(ui.differenceModeButton, static_cast<int>(ImageCompareMode::Difference));
    ui.compareModeGroup->addButton(ui.blinkModeButton, static_cast<int>(ImageCompareMode::Blink));

    compareModeLayout->addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding, QSizePolicy::Minimum));
    controlsLayout->addLayout(compareModeLayout);

    // What the Difference and Blink modes take: each enabled in its own mode.
    auto* modeSettingsLayout = new QFormLayout();
    modeSettingsLayout->setObjectName(QStringLiteral("modeSettingsLayout"));

    auto* gainLabel = new QLabel(QStringLiteral("Gain"), controlsPanel);
    gainLabel->setObjectName(QStringLiteral("differenceGainLabel"));
    ui.differenceGain = new QDoubleSpinBox(controlsPanel);
    ui.differenceGain->setObjectName(QStringLiteral("differenceGain"));
    ui.differenceGain->setRange(kImageCompareGainMinimum, kImageCompareGainMaximum);
    ui.differenceGain->setDecimals(1);
    ui.differenceGain->setSingleStep(1.0);
    ui.differenceGain->setValue(kImageCompareGainDefault);
    ui.differenceGain->setToolTip(
        QStringLiteral("What the Difference mode multiplies every difference by, so that a small one can be seen."));
    ui.differenceGain->setEnabled(false);
    gainLabel->setBuddy(ui.differenceGain);
    modeSettingsLayout->addRow(gainLabel, ui.differenceGain);

    auto* intervalLabel = new QLabel(QStringLiteral("Blink Interval"), controlsPanel);
    intervalLabel->setObjectName(QStringLiteral("blinkIntervalLabel"));
    ui.blinkInterval = new QSpinBox(controlsPanel);
    ui.blinkInterval->setObjectName(QStringLiteral("blinkInterval"));
    ui.blinkInterval->setRange(kImageCompareBlinkMinimumMs, kImageCompareBlinkMaximumMs);
    ui.blinkInterval->setSingleStep(50);
    ui.blinkInterval->setSuffix(QStringLiteral(" ms"));
    ui.blinkInterval->setValue(kImageCompareBlinkDefaultMs);
    ui.blinkInterval->setToolTip(
        QStringLiteral("How long the Blink mode shows each image before it turns to the other."));
    ui.blinkInterval->setEnabled(false);
    intervalLabel->setBuddy(ui.blinkInterval);
    modeSettingsLayout->addRow(intervalLabel, ui.blinkInterval);

    controlsLayout->addLayout(modeSettingsLayout);

    // How far apart the two images are, measured whenever both are chosen.
    ui.differenceGroupBox = new QGroupBox(QStringLiteral("Difference"), controlsPanel);
    ui.differenceGroupBox->setObjectName(QStringLiteral("differenceGroupBox"));
    auto* differenceLayout = new QVBoxLayout(ui.differenceGroupBox);
    differenceLayout->setObjectName(QStringLiteral("differenceLayout"));
    differenceLayout->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
    differenceLayout->setSpacing(t.spacing.sm);

    ui.differenceSummary = new QLabel(ui.differenceGroupBox);
    ui.differenceSummary->setObjectName(QStringLiteral("differenceSummary"));
    ui.differenceSummary->setWordWrap(true);
    differenceLayout->addWidget(ui.differenceSummary);

    ui.differenceReadout = new an::ui::AnReadoutGrid(3, ui.differenceGroupBox);
    ui.differenceReadout->setObjectName(QStringLiteral("differenceReadout"));
    ui.differenceReadout->setAccessibleName(QStringLiteral("Difference of the two images, by channel"));
    differenceLayout->addWidget(ui.differenceReadout);

    controlsLayout->addWidget(ui.differenceGroupBox);

    controlsLayout->addItem(new QSpacerItem(20, 40, QSizePolicy::Minimum, QSizePolicy::Expanding));

    auto* selectorLayout = new QFormLayout();
    selectorLayout->setObjectName(QStringLiteral("formLayout"));

    auto* targetLabel = new QLabel(QStringLiteral("Image 1"), controlsPanel);
    targetLabel->setObjectName(QStringLiteral("label_3"));
    selectorLayout->setWidget(0, QFormLayout::LabelRole, targetLabel);

    ui.targetImageSelector = new QComboBox(controlsPanel);
    ui.targetImageSelector->setObjectName(QStringLiteral("targetImageSelector"));
    ui.targetImageSelector->setToolTip(QStringLiteral("Select the first image to compare."));
    ui.targetImageSelector->setMinimumWidth(150);
    ui.targetImageSelector->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    selectorLayout->setWidget(0, QFormLayout::FieldRole, ui.targetImageSelector);

    auto* secondLabel = new QLabel(QStringLiteral("Image 2"), controlsPanel);
    secondLabel->setObjectName(QStringLiteral("label_4"));
    selectorLayout->setWidget(1, QFormLayout::LabelRole, secondLabel);

    ui.secondImageSelector = new QComboBox(controlsPanel);
    ui.secondImageSelector->setObjectName(QStringLiteral("secondImageSelector"));
    ui.secondImageSelector->setToolTip(QStringLiteral("Select the second image to compare."));
    ui.secondImageSelector->setMinimumWidth(150);
    ui.secondImageSelector->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    selectorLayout->setWidget(1, QFormLayout::FieldRole, ui.secondImageSelector);

    controlsLayout->addLayout(selectorLayout);

    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->setObjectName(QStringLiteral("horizontalLayout_3"));
    buttonLayout->setSizeConstraint(QLayout::SetDefaultConstraint);

    ui.buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, controlsPanel);
    ui.buttonBox->setObjectName(QStringLiteral("buttonBox"));
    if (auto* btn = ui.buttonBox->button(QDialogButtonBox::Close))
        btn->setToolTip(QStringLiteral("Close this dialog without applying any changes."));
    buttonLayout->addWidget(ui.buttonBox);

    controlsLayout->addLayout(buttonLayout);

    return ui;
}

} // namespace an::ui::processes

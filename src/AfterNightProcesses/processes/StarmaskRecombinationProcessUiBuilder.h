// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include <QtCore/QVariant>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include "controls/RTPreviewUiCommon.h"

#include "theme/AnDesignTokens.h"

namespace an::ui::processes
{

class StarmaskRecombinationProcessUiElements
{
public:
    QWidget* horizontalLayoutWidget_4;
    QHBoxLayout* horizontalLayoutMain;
    QVBoxLayout* verticalLayout;
    QGroupBox* groupBox;
    QGridLayout* gridLayout;
    QLabel* label;
    QComboBox* starlessImage;
    QLabel* label_2;
    QComboBox* starmaskImage;
    QGroupBox* recombinationGroupBox;
    QGridLayout* recombinationLayout;
    QLabel* blendLabel;
    QComboBox* blendSelector;
    QLabel* strengthLabel;
    QDoubleSpinBox* starsStrengthValue;
    QSlider* starsStrengthSlider;
    QLabel* tightenEdgesLabel;
    QDoubleSpinBox* tightenEdgesValue;
    QSlider* tightenEdgesSlider;
    QGroupBox* maskGroupBox;
    QGridLayout* maskLayout;
    QLabel* maskSourceLabel;
    QComboBox* maskSource;
    QCheckBox* invertMask;
    QLabel* label_4;
    QComboBox* maskImage;
    QGroupBox* profileGroupBox;
    QLabel* label_3;
    QLineEdit* starsProfile;
    QPushButton* openStarsProfileButton;
    QPushButton* reloadStarsProfileButton;
    QPushButton* clearProfileButton;
    QLabel* filteredStarsLabel;
    QLineEdit* filteredStarsTxt;
    QPushButton* starsFilterButton;
    QCheckBox* showStarProfiles;
    QGridLayout* profileGrid;
    QLabel* scaleFactorLabel;
    QDoubleSpinBox* scaleFactorValue;
    QSlider* scaleFactorSlider;
    QLabel* label_6;
    QComboBox* shapeSelector;
    QLabel* label_7;
    QDoubleSpinBox* softenEdgesValue;
    QSlider* softenEdgesSlider;
    QLabel* label_8;
    QDoubleSpinBox* percentPixelIncreaseValue;
    QSlider* percentPixelIncreaseSlider;
    QLabel* label_9;
    QSpinBox* pixelIncreaseValue;
    QSlider* pixelIncreaseSlider;
    QSpacerItem* verticalSpacer;
    QFormLayout* formLayout;
    QHBoxLayout* horizontalLayout_4;
    QCheckBox* preview;
    QSpacerItem* horizontalSpacer;
    QHBoxLayout* horizontalLayout_3;
    QDialogButtonBox* buttonBox;
    QVBoxLayout* verticalLayout_2;
    QWidget* widget;

    void setupUi(QWidget* StarmaskRecombinationProcess)
    {
        const auto& t = an::ui::tokens();

        if (StarmaskRecombinationProcess->objectName().isEmpty())
            StarmaskRecombinationProcess->setObjectName("StarmaskRecombinationProcess");
        StarmaskRecombinationProcess->resize(1469, 722);
        StarmaskRecombinationProcess->setMinimumSize(QSize(400, 200));
        horizontalLayoutWidget_4 = StarmaskRecombinationProcess;
        horizontalLayoutMain = new QHBoxLayout(horizontalLayoutWidget_4);
        horizontalLayoutMain->setSpacing(t.spacing.md);
        horizontalLayoutMain->setObjectName("horizontalLayoutMain");
        horizontalLayoutMain->setSizeConstraint(QLayout::SetMinimumSize);
        horizontalLayoutMain->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
        verticalLayout = new QVBoxLayout();
        verticalLayout->setObjectName("verticalLayout");
        verticalLayout->setSizeConstraint(QLayout::SetDefaultConstraint);
        verticalLayout->setContentsMargins(-1, t.spacing.md, -1, -1);

        // The two images.
        groupBox = new QGroupBox(horizontalLayoutWidget_4);
        groupBox->setObjectName("groupBox");
        gridLayout = new QGridLayout(groupBox);
        gridLayout->setObjectName("gridLayout");
        gridLayout->setSpacing(t.spacing.sm);
        gridLayout->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
        label = new QLabel(groupBox);
        label->setObjectName("label");
        gridLayout->addWidget(label, 0, 0, 1, 1);
        starlessImage = new QComboBox(groupBox);
        starlessImage->setObjectName("starlessImage");
        starlessImage->setMinimumSize(QSize(200, 0));
        starlessImage->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        gridLayout->addWidget(starlessImage, 0, 1, 1, 1);
        label_2 = new QLabel(groupBox);
        label_2->setObjectName("label_2");
        gridLayout->addWidget(label_2, 1, 0, 1, 1);
        starmaskImage = new QComboBox(groupBox);
        starmaskImage->setObjectName("starmaskImage");
        starmaskImage->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        gridLayout->addWidget(starmaskImage, 1, 1, 1, 1);
        gridLayout->setColumnStretch(0, 1);
        gridLayout->setColumnStretch(1, 5);
        verticalLayout->addWidget(groupBox);

        // How the stars are put back.
        recombinationGroupBox = new QGroupBox(horizontalLayoutWidget_4);
        recombinationGroupBox->setObjectName("recombinationGroupBox");
        recombinationLayout = new QGridLayout(recombinationGroupBox);
        recombinationLayout->setObjectName("recombinationLayout");
        recombinationLayout->setSpacing(t.spacing.sm);
        recombinationLayout->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
        blendLabel = new QLabel(recombinationGroupBox);
        blendLabel->setObjectName("blendLabel");
        recombinationLayout->addWidget(blendLabel, 0, 0, 1, 1);
        blendSelector = new QComboBox(recombinationGroupBox);
        blendSelector->setObjectName("blendSelector");
        blendSelector->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        recombinationLayout->addWidget(blendSelector, 0, 1, 1, 2);
        strengthLabel = new QLabel(recombinationGroupBox);
        strengthLabel->setObjectName("strengthLabel");
        recombinationLayout->addWidget(strengthLabel, 1, 0, 1, 1);
        starsStrengthValue = new QDoubleSpinBox(recombinationGroupBox);
        starsStrengthValue->setObjectName("starsStrengthValue");
        starsStrengthValue->setMaximum(2.000000000000000);
        starsStrengthValue->setSingleStep(0.050000000000000);
        starsStrengthValue->setValue(1.000000000000000);
        starsStrengthValue->setMinimumWidth(80);
        recombinationLayout->addWidget(starsStrengthValue, 1, 1, 1, 1);
        starsStrengthSlider = new QSlider(recombinationGroupBox);
        starsStrengthSlider->setObjectName("starsStrengthSlider");
        starsStrengthSlider->setMaximum(2000);
        starsStrengthSlider->setValue(1000);
        starsStrengthSlider->setOrientation(Qt::Horizontal);
        recombinationLayout->addWidget(starsStrengthSlider, 1, 2, 1, 1);
        tightenEdgesLabel = new QLabel(recombinationGroupBox);
        tightenEdgesLabel->setObjectName("tightenEdgesLabel");
        recombinationLayout->addWidget(tightenEdgesLabel, 2, 0, 1, 1);
        tightenEdgesValue = new QDoubleSpinBox(recombinationGroupBox);
        tightenEdgesValue->setObjectName("tightenEdgesValue");
        tightenEdgesValue->setMaximum(2.000000000000000);
        tightenEdgesValue->setSingleStep(0.030000000000000);
        tightenEdgesValue->setMinimumWidth(80);
        recombinationLayout->addWidget(tightenEdgesValue, 2, 1, 1, 1);
        tightenEdgesSlider = new QSlider(recombinationGroupBox);
        tightenEdgesSlider->setObjectName("tightenEdgesSlider");
        tightenEdgesSlider->setMaximum(2000);
        tightenEdgesSlider->setOrientation(Qt::Horizontal);
        recombinationLayout->addWidget(tightenEdgesSlider, 2, 2, 1, 1);
        recombinationLayout->setColumnStretch(0, 1);
        recombinationLayout->setColumnStretch(1, 1);
        recombinationLayout->setColumnStretch(2, 6);
        verticalLayout->addWidget(recombinationGroupBox);

        // Where the stars are put back: everywhere, through an image, or through a mask painted from a profile.
        maskGroupBox = new QGroupBox(horizontalLayoutWidget_4);
        maskGroupBox->setObjectName("maskGroupBox");
        auto* maskGroupLayout = new QVBoxLayout(maskGroupBox);
        maskGroupLayout->setSpacing(t.spacing.md);
        maskGroupLayout->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
        maskLayout = new QGridLayout();
        maskLayout->setObjectName("maskLayout");
        maskLayout->setSpacing(t.spacing.sm);
        maskSourceLabel = new QLabel(maskGroupBox);
        maskSourceLabel->setObjectName("maskSourceLabel");
        maskLayout->addWidget(maskSourceLabel, 0, 0, 1, 1);
        maskSource = new QComboBox(maskGroupBox);
        maskSource->setObjectName("maskSource");
        maskSource->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        maskLayout->addWidget(maskSource, 0, 1, 1, 1);
        invertMask = new QCheckBox(maskGroupBox);
        invertMask->setObjectName("invertMask");
        maskLayout->addWidget(invertMask, 0, 2, 1, 1);
        label_4 = new QLabel(maskGroupBox);
        label_4->setObjectName("label_4");
        maskLayout->addWidget(label_4, 1, 0, 1, 1);
        maskImage = new QComboBox(maskGroupBox);
        maskImage->setObjectName("maskImage");
        maskImage->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        maskLayout->addWidget(maskImage, 1, 1, 1, 2);
        maskLayout->setColumnStretch(0, 1);
        maskLayout->setColumnStretch(1, 5);
        maskLayout->setColumnStretch(2, 2);
        maskGroupLayout->addLayout(maskLayout);

        profileGroupBox = new QGroupBox(maskGroupBox);
        profileGroupBox->setObjectName("profileGroupBox");
        auto* profileLayout = new QVBoxLayout(profileGroupBox);
        profileLayout->setObjectName("profileLayout");
        profileLayout->setSpacing(t.spacing.md);
        profileLayout->setContentsMargins(t.spacing.md, t.spacing.md, t.spacing.md, t.spacing.md);
        auto* profilePathLayout = new QHBoxLayout();
        profilePathLayout->setSpacing(t.spacing.sm);
        label_3 = new QLabel(profileGroupBox);
        label_3->setObjectName("label_3");
        profilePathLayout->addWidget(label_3);
        starsProfile = new QLineEdit(profileGroupBox);
        starsProfile->setObjectName("starsProfile");
        starsProfile->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        profilePathLayout->addWidget(starsProfile, 1);
        openStarsProfileButton = new QPushButton(profileGroupBox);
        openStarsProfileButton->setObjectName("openStarsProfileButton");
        openStarsProfileButton->setMinimumSize(QSize(30, 24));
        openStarsProfileButton->setMaximumSize(QSize(30, 24));
        profilePathLayout->addWidget(openStarsProfileButton);
        reloadStarsProfileButton = new QPushButton(profileGroupBox);
        reloadStarsProfileButton->setObjectName("reloadStarsProfileButton");
        reloadStarsProfileButton->setMinimumSize(QSize(30, 24));
        reloadStarsProfileButton->setMaximumSize(QSize(30, 24));
        profilePathLayout->addWidget(reloadStarsProfileButton);
        clearProfileButton = new QPushButton(profileGroupBox);
        clearProfileButton->setObjectName("clearProfileButton");
        clearProfileButton->setMinimumSize(QSize(30, 24));
        clearProfileButton->setMaximumSize(QSize(30, 24));
        profilePathLayout->addWidget(clearProfileButton);
        profileLayout->addLayout(profilePathLayout);

        auto* profileActionsLayout = new QHBoxLayout();
        profileActionsLayout->setObjectName("profileActionsLayout");
        profileActionsLayout->setSpacing(t.spacing.sm);
        filteredStarsLabel = new QLabel(profileGroupBox);
        filteredStarsLabel->setObjectName("filteredStarsLabel");
        profileActionsLayout->addWidget(filteredStarsLabel);
        filteredStarsTxt = new QLineEdit(profileGroupBox);
        filteredStarsTxt->setObjectName("filteredStarsTxt");
        filteredStarsTxt->setReadOnly(true);
        filteredStarsTxt->setMaximumWidth(140);
        profileActionsLayout->addWidget(filteredStarsTxt);
        starsFilterButton = new QPushButton(profileGroupBox);
        starsFilterButton->setObjectName("starsFilterButton");
        profileActionsLayout->addWidget(starsFilterButton);
        showStarProfiles = new QCheckBox(profileGroupBox);
        showStarProfiles->setObjectName("showStarProfiles");
        showStarProfiles->setChecked(true);
        profileActionsLayout->addWidget(showStarProfiles);
        profileActionsLayout->addStretch();
        profileLayout->addLayout(profileActionsLayout);

        profileGrid = new QGridLayout();
        profileGrid->setObjectName("profileGrid");
        profileGrid->setSpacing(t.spacing.sm);
        label_6 = new QLabel(profileGroupBox);
        label_6->setObjectName("label_6");
        profileGrid->addWidget(label_6, 0, 0, 1, 1);
        shapeSelector = new QComboBox(profileGroupBox);
        shapeSelector->setObjectName("shapeSelector");
        shapeSelector->setSizePolicy(QSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed));
        profileGrid->addWidget(shapeSelector, 0, 1, 1, 2);
        scaleFactorLabel = new QLabel(profileGroupBox);
        scaleFactorLabel->setObjectName("scaleFactorLabel");
        profileGrid->addWidget(scaleFactorLabel, 1, 0, 1, 1);
        scaleFactorValue = new QDoubleSpinBox(profileGroupBox);
        scaleFactorValue->setObjectName("scaleFactorValue");
        scaleFactorValue->setMaximum(2.000000000000000);
        scaleFactorValue->setSingleStep(0.050000000000000);
        scaleFactorValue->setValue(1.000000000000000);
        scaleFactorValue->setMinimumWidth(80);
        profileGrid->addWidget(scaleFactorValue, 1, 1, 1, 1);
        scaleFactorSlider = new QSlider(profileGroupBox);
        scaleFactorSlider->setObjectName("scaleFactorSlider");
        scaleFactorSlider->setMaximum(2000);
        scaleFactorSlider->setValue(1000);
        scaleFactorSlider->setOrientation(Qt::Horizontal);
        profileGrid->addWidget(scaleFactorSlider, 1, 2, 1, 1);
        label_7 = new QLabel(profileGroupBox);
        label_7->setObjectName("label_7");
        profileGrid->addWidget(label_7, 2, 0, 1, 1);
        softenEdgesValue = new QDoubleSpinBox(profileGroupBox);
        softenEdgesValue->setObjectName("softenEdgesValue");
        softenEdgesValue->setMaximum(10.000000000000000);
        softenEdgesValue->setSingleStep(0.030000000000000);
        softenEdgesValue->setMinimumWidth(80);
        profileGrid->addWidget(softenEdgesValue, 2, 1, 1, 1);
        softenEdgesSlider = new QSlider(profileGroupBox);
        softenEdgesSlider->setObjectName("softenEdgesSlider");
        softenEdgesSlider->setMaximum(1000);
        softenEdgesSlider->setOrientation(Qt::Horizontal);
        profileGrid->addWidget(softenEdgesSlider, 2, 2, 1, 1);
        label_8 = new QLabel(profileGroupBox);
        label_8->setObjectName("label_8");
        profileGrid->addWidget(label_8, 3, 0, 1, 1);
        percentPixelIncreaseValue = new QDoubleSpinBox(profileGroupBox);
        percentPixelIncreaseValue->setObjectName("percentPixelIncreaseValue");
        percentPixelIncreaseValue->setMaximum(1.000000000000000);
        percentPixelIncreaseValue->setSingleStep(0.030000000000000);
        percentPixelIncreaseValue->setValue(0.500000000000000);
        percentPixelIncreaseValue->setMinimumWidth(80);
        profileGrid->addWidget(percentPixelIncreaseValue, 3, 1, 1, 1);
        percentPixelIncreaseSlider = new QSlider(profileGroupBox);
        percentPixelIncreaseSlider->setObjectName("percentPixelIncreaseSlider");
        percentPixelIncreaseSlider->setMaximum(1000);
        percentPixelIncreaseSlider->setValue(500);
        percentPixelIncreaseSlider->setOrientation(Qt::Horizontal);
        profileGrid->addWidget(percentPixelIncreaseSlider, 3, 2, 1, 1);
        label_9 = new QLabel(profileGroupBox);
        label_9->setObjectName("label_9");
        profileGrid->addWidget(label_9, 4, 0, 1, 1);
        pixelIncreaseValue = new QSpinBox(profileGroupBox);
        pixelIncreaseValue->setObjectName("pixelIncreaseValue");
        pixelIncreaseValue->setMaximum(20);
        pixelIncreaseValue->setMinimumWidth(80);
        profileGrid->addWidget(pixelIncreaseValue, 4, 1, 1, 1);
        pixelIncreaseSlider = new QSlider(profileGroupBox);
        pixelIncreaseSlider->setObjectName("pixelIncreaseSlider");
        pixelIncreaseSlider->setMaximum(20);
        pixelIncreaseSlider->setOrientation(Qt::Horizontal);
        profileGrid->addWidget(pixelIncreaseSlider, 4, 2, 1, 1);
        profileGrid->setColumnStretch(0, 2);
        profileGrid->setColumnStretch(1, 1);
        profileGrid->setColumnStretch(2, 7);
        profileLayout->addLayout(profileGrid);
        maskGroupLayout->addWidget(profileGroupBox);
        verticalLayout->addWidget(maskGroupBox);

        verticalSpacer = new QSpacerItem(20, 40, QSizePolicy::Policy::Minimum, QSizePolicy::Policy::Expanding);
        verticalLayout->addItem(verticalSpacer);

        formLayout = new QFormLayout();
        formLayout->setObjectName("formLayout");
        verticalLayout->addLayout(formLayout);

        horizontalLayout_4 = new QHBoxLayout();
        horizontalLayout_4->setObjectName("horizontalLayout_4");
        preview = new QCheckBox(horizontalLayoutWidget_4);
        preview->setObjectName("preview");
        preview->setChecked(true);
        horizontalLayout_4->addWidget(preview);
        horizontalSpacer = new QSpacerItem(40, 20, QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Minimum);
        horizontalLayout_4->addItem(horizontalSpacer);
        verticalLayout->addLayout(horizontalLayout_4);

        horizontalLayout_3 = new QHBoxLayout();
        horizontalLayout_3->setObjectName("horizontalLayout_3");
        horizontalLayout_3->setSizeConstraint(QLayout::SetDefaultConstraint);
        buttonBox = new QDialogButtonBox(horizontalLayoutWidget_4);
        buttonBox->setObjectName("buttonBox");
        buttonBox->setStandardButtons(QDialogButtonBox::Close | QDialogButtonBox::Ok | QDialogButtonBox::Reset);
        horizontalLayout_3->addWidget(buttonBox);
        verticalLayout->addLayout(horizontalLayout_3);

        const auto split = rt_preview_ui::buildMainProcessSplitter(horizontalLayoutMain, horizontalLayoutWidget_4);
        split.controlsLayout->addLayout(verticalLayout);

        verticalLayout_2 = new QVBoxLayout();
        verticalLayout_2->setObjectName("verticalLayout_2");
        widget = new QWidget(split.previewPanel);
        widget->setObjectName("widget");
        verticalLayout_2->addWidget(widget);
        split.previewLayout->addLayout(verticalLayout_2);

        retranslateUi(StarmaskRecombinationProcess);

        QMetaObject::connectSlotsByName(StarmaskRecombinationProcess);
    } // setupUi

    void retranslateUi(QWidget* StarmaskRecombinationProcess)
    {
        const auto text = [](const char* source) {
            return QCoreApplication::translate("StarmaskRecombinationProcess", source, nullptr);
        };
        StarmaskRecombinationProcess->setWindowTitle(text("Starmask Recombination"));
        groupBox->setTitle(text("Images"));
        label->setText(text("Starless Image"));
        label_2->setText(text("Stars Image"));
        recombinationGroupBox->setTitle(text("Recombination"));
        blendLabel->setText(text("Blend"));
        strengthLabel->setText(text("Stars Strength"));
        tightenEdgesLabel->setText(text("Tighten Edges"));
        maskGroupBox->setTitle(text("Mask"));
        maskSourceLabel->setText(text("Mask"));
        invertMask->setText(text("Invert"));
        label_4->setText(text("Mask Image"));
        profileGroupBox->setTitle(text("Stars Profile"));
        label_3->setText(text("Path"));
        openStarsProfileButton->setText(text("..."));
        reloadStarsProfileButton->setText(QString());
        clearProfileButton->setText(QString());
        filteredStarsLabel->setText(text("Current Stars"));
        starsFilterButton->setText(text("Stars Filter"));
        showStarProfiles->setText(text("Show Star Profiles"));
        label_6->setText(text("Shape"));
        scaleFactorLabel->setText(text("Scale Factor"));
        label_7->setText(text("Soften Edges"));
        label_8->setText(text("% Pixel Increase"));
        label_9->setText(text("Pixel Increase"));
        preview->setText(text("Preview"));

        // Tooltips
#if QT_CONFIG(tooltip)
        starlessImage->setToolTip(text("Select the starless image to use as the base for recombination."));
        starmaskImage->setToolTip(text("Select the image of the stars to put back onto the starless image."));
        blendSelector->setToolTip(text("Add puts back stars taken out by a subtraction, such as a subtractive mask; "
                                       "Screen puts back a star layer taken out by an unscreen."));
        starsStrengthValue->setToolTip(
            text("What the stars are multiplied by before they are put back: 1 puts them back as they are, 0 puts "
                 "back none."));
        starsStrengthSlider->setToolTip(starsStrengthValue->toolTip());
        tightenEdgesValue->setToolTip(
            text("How strongly the stars' edges are tightened before they are put back; 0 leaves them as they are."));
        tightenEdgesSlider->setToolTip(tightenEdgesValue->toolTip());
        maskSource->setToolTip(text("Where the stars are put back: everywhere, through a mask image, or through a "
                                    "mask painted from a star profile."));
        invertMask->setToolTip(text("Invert the mask before applying it to the recombined image."));
        maskImage->setToolTip(text("The mask image the recombination is blended through."));
        starsProfile->setToolTip(text("The star profile the mask is painted from; a typed path is read when the "
                                      "field is left."));
        openStarsProfileButton->setToolTip(text("Open stars profile file"));
        reloadStarsProfileButton->setToolTip(text("Reload stars profile file"));
        clearProfileButton->setToolTip(text("Unload stars profile"));
        filteredStarsTxt->setToolTip(text("The profile's stars the mask is painted from, as the filter left them."));
        starsFilterButton->setToolTip(text("Choose which of the profile's stars the mask is painted from."));
        showStarProfiles->setToolTip(text("Draw the profile's stars over the preview."));
        shapeSelector->setToolTip(
            text("Binary Areas paints each star as a filled ellipse of its fit; a shape paints a shaped area."));
        scaleFactorValue->setToolTip(text("The factor each star's ellipse is multiplied by."));
        scaleFactorSlider->setToolTip(scaleFactorValue->toolTip());
        softenEdgesValue->setToolTip(text("The deviation, in pixels, the ellipses' edges are softened by."));
        softenEdgesSlider->setToolTip(softenEdgesValue->toolTip());
        percentPixelIncreaseValue->setToolTip(text("The factor a shaped area's radius is multiplied by."));
        percentPixelIncreaseSlider->setToolTip(percentPixelIncreaseValue->toolTip());
        pixelIncreaseValue->setToolTip(text("The pixels added to a shaped area's radius."));
        pixelIncreaseSlider->setToolTip(pixelIncreaseValue->toolTip());
        preview->setToolTip(text("Enable real-time preview of the recombination result."));
        if (auto* btn = buttonBox->button(QDialogButtonBox::Close))
            btn->setToolTip(text("Close this dialog without applying any changes."));
#endif // QT_CONFIG(tooltip)
    } // retranslateUi
};

inline StarmaskRecombinationProcessUiElements buildStarmaskRecombinationProcessUi(QWidget* parent)
{
    StarmaskRecombinationProcessUiElements ui;
    ui.setupUi(parent);
    return ui;
}

} // namespace an::ui::processes

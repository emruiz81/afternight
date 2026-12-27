// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The geometry, filter-array and filter dialogs as their builders make them - Bilateral Filter, Binarize, CFA Integer
/// Resample, Colorize, Crop, Integer Resample, Merge CFA, Noise Generator, Resize, Rotate and Split CFA: the widgets
/// each window reads with their defaults, their sizes and their buttons; and every size field of a process, Pixel
/// Math's new image's among them, stopping at the one largest image side.

#include <gtest/gtest.h>

#include <QDialog>
#include <QDialogButtonBox>
#include <QSpinBox>
#include <QWidget>

#include <utility>
#include <vector>

#include "processes/BilateralFilterProcessUiBuilder.h"
#include "processes/BinarizeProcessUiBuilder.h"
#include "processes/CFAIntegerResampleProcessUiBuilder.h"
#include "processes/ColorizeProcessUiBuilder.h"
#include "processes/CropProcessUiBuilder.h"
#include "processes/ImageSizeLimits.h"
#include "processes/IntegerResampleProcessUiBuilder.h"
#include "processes/MergeCFAProcessUiBuilder.h"
#include "processes/NoiseGeneratorProcessUiBuilder.h"
#include "processes/PixelMathProcessUiBuilder.h"
#include "processes/ResizeProcessUiBuilder.h"
#include "processes/RotateProcessUiBuilder.h"
#include "processes/SplitCFAProcessUiBuilder.h"

namespace
{

void expectButtonSet(QDialogButtonBox* button_box, std::initializer_list<QDialogButtonBox::StandardButton> buttons)
{
    ASSERT_NE(button_box, nullptr);
    for (const auto button : buttons)
    {
        EXPECT_NE(button_box->button(button), nullptr);
    }
}

// The Bilateral Filter dialog opens with Sigma Color a fraction of full scale from 0 to 1 with four decimals, taken
// from the image, the preview on, and Apply, Close and Reset.
TEST(BilateralFilterProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildBilateralFilterProcessUi(&host);

    ASSERT_NE(ui.horizontalLayoutMain, nullptr);
    ASSERT_NE(ui.previewLayout, nullptr);
    ASSERT_NE(ui.preview, nullptr);
    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.sigmaColorValue, nullptr);
    ASSERT_NE(ui.sigmaColorFromImage, nullptr);

    EXPECT_EQ(host.windowTitle(), QStringLiteral("Bilateral Filter"));
    EXPECT_EQ(ui.sigmaColorValue->minimum(), 0.0);
    EXPECT_EQ(ui.sigmaColorValue->maximum(), 1.0);
    EXPECT_EQ(ui.sigmaColorValue->decimals(), 4);
    EXPECT_TRUE(ui.sigmaColorFromImage->isChecked());
    EXPECT_EQ(host.findChild<QCheckBox*>(QStringLiteral("linkSigmaControls")), nullptr);
    EXPECT_TRUE(ui.preview->isChecked());
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Apply, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Binarize dialog opens on one threshold for every channel, the green and blue ones out of use, the preview on, and
// Apply, Close and Reset.
TEST(BinarizeProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildBinarizeProcessUi(&host);

    ASSERT_NE(ui.horizontalLayoutMain, nullptr);
    ASSERT_NE(ui.verticalLayout_2, nullptr);
    ASSERT_NE(ui.selectionMode, nullptr);
    ASSERT_NE(ui.rgbkValue, nullptr);
    ASSERT_NE(ui.greenValue, nullptr);
    ASSERT_NE(ui.blueValue, nullptr);

    EXPECT_EQ(host.windowTitle(), QStringLiteral("Binarize"));
    EXPECT_EQ(ui.selectionMode->count(), 2);
    EXPECT_FALSE(ui.greenValue->isEnabled());
    EXPECT_FALSE(ui.blueValue->isEnabled());
    EXPECT_TRUE(ui.preview->isChecked());
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Apply, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The CFA Integer Resample dialog opens at a fixed size on downsampling by a factor of two to a hundred, with Ok, Close
// and Reset.
TEST(CFAIntegerResampleProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildCFAIntegerResampleProcessUi(&host);

    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.resampleFactor, nullptr);
    ASSERT_NE(ui.downSampleRadioButton, nullptr);
    ASSERT_NE(ui.UpsampleRadioButton, nullptr);
    ASSERT_NE(ui.downsampleMode, nullptr);
    ASSERT_NE(ui.targetImageSelector, nullptr);

    EXPECT_EQ(host.minimumSize(), QSize(400, 390));
    EXPECT_EQ(host.maximumSize(), QSize(400, 390));
    EXPECT_EQ(host.windowTitle(), QStringLiteral("CFA Integer Resample"));
    EXPECT_TRUE(ui.downSampleRadioButton->isChecked());
    EXPECT_FALSE(ui.UpsampleRadioButton->isChecked());
    EXPECT_EQ(ui.resampleFactor->minimum(), 2);
    EXPECT_EQ(ui.resampleFactor->maximum(), 100);
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Colorize dialog opens with its method, hue and saturation, lightness unused, the preview on, and Apply, Close and
// Reset.
TEST(ColorizeProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildColorizeProcessUi(&host);

    ASSERT_NE(ui.horizontalLayoutMain, nullptr);
    ASSERT_NE(ui.verticalLayout_2, nullptr);
    ASSERT_NE(ui.chartScrollArea, nullptr);
    ASSERT_NE(ui.colorizeMethod, nullptr);
    ASSERT_NE(ui.hueValue, nullptr);
    ASSERT_NE(ui.saturationValue, nullptr);
    ASSERT_NE(ui.useLightness, nullptr);

    EXPECT_EQ(host.minimumSize(), QSize(300, 200));
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Colorize"));
    EXPECT_TRUE(ui.preview->isChecked());
    EXPECT_FALSE(ui.useLightness->isChecked());
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Apply, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Crop dialog opens at a fixed width with a checkable New Selection button tall enough to be seen, and Ok, Close
// and Reset.
TEST(CropProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildCropProcessUi(&host);

    ASSERT_NE(ui.newSelectionButton, nullptr);
    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.targetPosX, nullptr);
    ASSERT_NE(ui.targetPosY, nullptr);
    ASSERT_NE(ui.targetWidth, nullptr);
    ASSERT_NE(ui.targetHeight, nullptr);
    ASSERT_NE(ui.targetImageSelector, nullptr);

    // the layout constrains the width to 360, height may grow once we make the
    // "New Selection" button taller – assert the width stays fixed and the
    // height is at least 220.
    QSize minsz = host.minimumSize();
    EXPECT_EQ(minsz.width(), 360);
    EXPECT_GE(minsz.height(), 220);
    QSize maxsz = host.maximumSize();
    EXPECT_EQ(maxsz.width(), 360);
    EXPECT_GE(maxsz.height(), minsz.height());
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Crop"));
    EXPECT_TRUE(ui.newSelectionButton->isCheckable());
    // new button should be tall enough to attract attention
    EXPECT_GE(ui.newSelectionButton->minimumHeight(), 30);
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Integer Resample dialog opens at a fixed size on downsampling by a factor of two to a hundred, with Ok, Close and
// Reset.
TEST(IntegerResampleProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildIntegerResampleProcessUi(&host);

    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.resampleFactor, nullptr);
    ASSERT_NE(ui.downSampleRadioButton, nullptr);
    ASSERT_NE(ui.UpsampleRadioButton, nullptr);
    ASSERT_NE(ui.downsampleMode, nullptr);
    ASSERT_NE(ui.targetImageSelector, nullptr);

    EXPECT_EQ(host.minimumSize(), QSize(400, 390));
    EXPECT_EQ(host.maximumSize(), QSize(400, 390));
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Integer Resample"));
    EXPECT_TRUE(ui.downSampleRadioButton->isChecked());
    EXPECT_FALSE(ui.UpsampleRadioButton->isChecked());
    EXPECT_EQ(ui.resampleFactor->minimum(), 2);
    EXPECT_EQ(ui.resampleFactor->maximum(), 100);
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Merge CFA dialog opens with its pattern and four plane selectors, and Ok and Close.
TEST(MergeCFAProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildMergeCFAProcessUi(&host);

    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.patternSelector, nullptr);
    ASSERT_NE(ui.cfa0Selector, nullptr);
    ASSERT_NE(ui.cfa1Selector, nullptr);
    ASSERT_NE(ui.cfa2Selector, nullptr);
    ASSERT_NE(ui.cfa3Selector, nullptr);
    ASSERT_NE(ui.horizontalLayoutMain, nullptr);
    ASSERT_NE(ui.previewLayout, nullptr);
    ASSERT_NE(ui.preview, nullptr);
    EXPECT_TRUE(ui.preview->isChecked()) << "the mosaic is previewed once every plane is chosen";

    EXPECT_GE(host.minimumSize().width(), 380);
    EXPECT_GE(host.minimumSize().height(), 220);
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Merge CFA"));
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close});
}

// The Noise Generator dialog opens on Gaussian noise - its mean and variance in use, the salt and pepper amounts out of
// use - with the preview on, and Apply, Close and Reset.
TEST(NoiseGeneratorProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildNoiseGeneratorProcessUi(&host);

    ASSERT_NE(ui.horizontalLayoutMain, nullptr);
    ASSERT_NE(ui.previewLayout, nullptr);
    ASSERT_NE(ui.noiseTypeSelector, nullptr);
    ASSERT_NE(ui.meanValue, nullptr);
    ASSERT_NE(ui.varValue, nullptr);
    ASSERT_NE(ui.amountValue, nullptr);
    ASSERT_NE(ui.saltVsPepperValue, nullptr);

    EXPECT_EQ(host.minimumSize(), QSize(300, 200));
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Noise Generator"));
    EXPECT_TRUE(ui.preview->isChecked());
    EXPECT_TRUE(ui.meanValue->isEnabled());
    EXPECT_TRUE(ui.varValue->isEnabled());
    EXPECT_FALSE(ui.amountValue->isEnabled());
    EXPECT_FALSE(ui.saltVsPepperValue->isEnabled());
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Apply, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Resize dialog opens at a fixed size keeping the aspect ratio at a hundred percent, with Ok, Close and Reset.
TEST(ResizeProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildResizeProcessUi(&host);

    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.keepAspectRatio, nullptr);
    ASSERT_NE(ui.targetWidth, nullptr);
    ASSERT_NE(ui.targetHeight, nullptr);
    ASSERT_NE(ui.targetWidthPercent, nullptr);
    ASSERT_NE(ui.targetHeightPercent, nullptr);
    ASSERT_NE(ui.interpolation, nullptr);
    ASSERT_NE(ui.targetImageSelector, nullptr);

    EXPECT_EQ(host.minimumSize(), QSize(400, 310));
    EXPECT_EQ(host.maximumSize(), QSize(400, 310));
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Resize"));
    EXPECT_TRUE(ui.keepAspectRatio->isChecked());
    EXPECT_DOUBLE_EQ(ui.targetWidthPercent->value(), 100.0);
    EXPECT_DOUBLE_EQ(ui.targetHeightPercent->value(), 100.0);
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Rotate dialog opens at a fixed size at no angle, the image not resized, with Ok, Close and Reset.
TEST(RotateProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildRotateProcessUi(&host);

    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.groupBox, nullptr);
    ASSERT_NE(ui.resizeImage, nullptr);
    ASSERT_NE(ui.rotationAngle, nullptr);
    ASSERT_NE(ui.rotationAngleSlider, nullptr);
    ASSERT_NE(ui.interpolation, nullptr);
    ASSERT_NE(ui.targetImageSelector, nullptr);

    EXPECT_EQ(host.minimumSize(), QSize(382, 360));
    EXPECT_EQ(host.maximumSize(), QSize(382, 360));
    EXPECT_EQ(host.windowTitle(), QStringLiteral("Rotate"));
    EXPECT_FALSE(ui.groupBox->isChecked());
    EXPECT_FALSE(ui.resizeImage->isChecked());
    EXPECT_DOUBLE_EQ(ui.rotationAngle->value(), 0.0);
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close, QDialogButtonBox::Reset});
}

// The Split CFA dialog opens at a fixed size with its method and resampling, untitled until the window titles itself
// after its target, and Ok and Close.
TEST(SplitCFAProgrammaticUiTest, ConstructorDefaultsMatchContract)
{
    QWidget host;
    auto ui = an::ui::processes::buildSplitCFAProcessUi(&host);

    ASSERT_NE(ui.buttonBox, nullptr);
    ASSERT_NE(ui.methodSelector, nullptr);
    ASSERT_NE(ui.haOIIIResamplingSelector, nullptr);
    ASSERT_NE(ui.targetImageSelector, nullptr);

    EXPECT_GE(host.minimumSize().width(), 200);
    EXPECT_GE(host.minimumSize().height(), 150);
    // Fixed-size: min == max after adjustSize + setFixedSize
    EXPECT_EQ(host.minimumSize(), host.maximumSize());
    EXPECT_TRUE(host.windowTitle().isEmpty()) << "the window titles itself after the target it splits";
    expectButtonSet(ui.buttonBox, {QDialogButtonBox::Ok, QDialogButtonBox::Close});
}

// Every size field of a process - the resamplers' sizes, the crop's and the rotation's area and a new Pixel Math
// image's width and height - stops at the one largest image side, and asks for the room of a six-digit size: the room
// of the largest, ten digits, is more than Resize's row of three fields has in a 320 px column.
TEST(ImageSizeLimitTest, EverySizeFieldStopsAtTheOneLargestSide)
{
    std::vector<std::pair<const char*, const QSpinBox*>> fields;
    QWidget resizeHost;
    const auto resize = an::ui::processes::buildResizeProcessUi(&resizeHost);
    fields.insert(fields.end(), {{"Resize original width", resize.originalWidth},
                                 {"Resize original height", resize.originalHeight},
                                 {"Resize width", resize.targetWidth},
                                 {"Resize height", resize.targetHeight}});
    QWidget integerHost;
    const auto integer = an::ui::processes::buildIntegerResampleProcessUi(&integerHost);
    fields.insert(fields.end(), {{"Integer Resample original width", integer.originalWidth},
                                 {"Integer Resample original height", integer.originalHeight},
                                 {"Integer Resample width", integer.targetWidth},
                                 {"Integer Resample height", integer.targetHeight}});
    QWidget cfaHost;
    const auto cfa = an::ui::processes::buildCFAIntegerResampleProcessUi(&cfaHost);
    fields.insert(fields.end(), {{"CFA Integer Resample original width", cfa.originalWidth},
                                 {"CFA Integer Resample original height", cfa.originalHeight},
                                 {"CFA Integer Resample width", cfa.targetWidth},
                                 {"CFA Integer Resample height", cfa.targetHeight}});
    QWidget cropHost;
    const auto crop = an::ui::processes::buildCropProcessUi(&cropHost);
    fields.insert(fields.end(), {{"Crop left", crop.targetPosX},
                                 {"Crop top", crop.targetPosY},
                                 {"Crop width", crop.targetWidth},
                                 {"Crop height", crop.targetHeight}});
    QWidget rotateHost;
    const auto rotate = an::ui::processes::buildRotateProcessUi(&rotateHost);
    fields.insert(fields.end(), {{"Rotate left", rotate.targetPosX},
                                 {"Rotate top", rotate.targetPosY},
                                 {"Rotate width", rotate.targetWidth},
                                 {"Rotate height", rotate.targetHeight}});
    QWidget pixelMathHost;
    const auto pixelMath = an::ui::processes::buildPixelMathProcessUi(&pixelMathHost);
    fields.insert(fields.end(),
                  {{"Pixel Math width", pixelMath.widthValue}, {"Pixel Math height", pixelMath.heightValue}});
    QSpinBox sixDigits;
    sixDigits.setRange(1, 999999);
    for (const auto& [name, field] : fields)
    {
        ASSERT_NE(field, nullptr) << name;
        EXPECT_EQ(field->maximum(), an::ui::processes::kMaximumImageSide) << name;
        EXPECT_EQ(field->minimumSizeHint().width(), sixDigits.minimumSizeHint().width()) << name;
    }
}

// A size field that shows a size of more than six digits asks for the room of the size it shows, and gives it back.
TEST(ImageSizeLimitTest, ASizeFieldAsksForTheRoomOfAWiderSizeWhileItShowsIt)
{
    QSpinBox widest;
    widest.setRange(1, an::ui::processes::kMaximumImageSide);
    QWidget host;
    const auto resize = an::ui::processes::buildResizeProcessUi(&host);
    QSpinBox* const field = resize.targetWidth;
    ASSERT_NE(field, nullptr);
    const QSize usual = field->minimumSizeHint();

    field->setValue(an::ui::processes::kMaximumImageSide);
    EXPECT_EQ(field->minimumSizeHint(), widest.minimumSizeHint());
    EXPECT_EQ(field->sizeHint(), widest.sizeHint());

    field->setValue(5544);
    EXPECT_EQ(field->minimumSizeHint(), usual);
}

} // anonymous namespace

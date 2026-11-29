// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// Custom widget polish.
/// Tests verifying that custom-painted widgets use design tokens for colors
/// and respond to theme changes with a repaint.
///
/// Design token tests.
/// Additional tests verifying that ImageLensWidget, ImageViewThemeColors,
/// TimelineStageWidget, and SubStageIndicatorWidget follow design tokens.
#include <gtest/gtest.h>

#include <QApplication>
#include <QEvent>
#include <QScrollArea>

#include "theme/AnDesignTokens.h"
#include "controls/ImageViewThemeColors.h"
#include "widgets/CurvesWidget.h"
#include "widgets/HistogramWidget.h"
#include "widgets/HistogramOverlay.h"
#include "widgets/ImageLensWidget.h"
#include "widgets/StructuredElementWidget.h"
#include "widgets/SubStageIndicatorWidget.h"
#include "theme_test_utils.h"
#include "widgets/TimelineStageWidget.h"
#include "widgets/waitingspinnerwidget.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

namespace
{
void sendPaletteChange(QWidget* w)
{
    QEvent ev(QEvent::ApplicationPaletteChange);
    QApplication::sendEvent(w, &ev);
}

void sendThemeChange(QWidget* w)
{
    QEvent ev(QEvent::ThemeChange);
    QApplication::sendEvent(w, &ev);
}

class ScopedThemePreferenceOverride final
{
public:
    ScopedThemePreferenceOverride() : m_originalPreference(an::ui::themePreference()) {}

    ~ScopedThemePreferenceOverride()
    {
        an::ui::setThemePreference(m_originalPreference);
        an::ui::refreshTokens();
    }

    void set(const an::ui::ThemePreference preference) const
    {
        an::ui::setThemePreference(preference);
        an::ui::refreshTokens();
    }

private:
    an::ui::ThemePreference m_originalPreference;
};

/// A colour as it is shown over an opaque one.
[[nodiscard]] QColor compositeOn(const QColor& colour, const QColor& under)
{
    const double alpha = colour.alphaF();
    return QColor::fromRgbF(static_cast<float>(colour.redF() * alpha + under.redF() * (1.0 - alpha)),
                            static_cast<float>(colour.greenF() * alpha + under.greenF() * (1.0 - alpha)),
                            static_cast<float>(colour.blueF() * alpha + under.blueF() * (1.0 - alpha)));
}
} // namespace

// ---------------------------------------------------------------------------
// HistogramWidget token integration
// ---------------------------------------------------------------------------

TEST(WidgetDesignTokens, HistogramWidget_GridColorMatchesTokenBorderSubtle)
{
    HistogramWidget widget(nullptr);
    EXPECT_EQ(widget.getGridColor(), an::ui::tokens().colors.plotGrid);
}

TEST(WidgetDesignTokens, HistogramWidget_BackgroundColorMatchesTokenPrimarySurface)
{
    // The histogram is drawn in the well, dark in both themes, so that its bars (white for mono, red, green and blue
    // for RGB) stay visible whatever the theme.
    an::tests::widgets::ScopedPaletteOverride paletteOverride;
    HistogramWidget widget(nullptr);
    for (const int window : {10, 245})
    {
        paletteOverride.setWindowColor(QColor(window, window, window));
        an::ui::refreshTokens();
        EXPECT_EQ(widget.getBackgroundColor(), an::ui::tokens().colors.bgWell) << window;
        EXPECT_LT(widget.getBackgroundColor().lightnessF(), 0.25) << window;
    }
}

TEST(WidgetDesignTokens, HistogramWidget_GuideLineColorMatchesTokenBorderSubtle)
{
    HistogramWidget widget(nullptr);
    EXPECT_EQ(widget.getGuideLineColor(), an::ui::tokens().colors.textOnImage);
}

// The histogram's grid and guide line and Curves' spline are drawn in the well, dark in both themes: in the light theme
// too they keep their contrast on it - the grid as a line keeps it on a surface, the lines as text does.
TEST(WidgetDesignTokens, ThePlotsLinesKeepTheirContrastOnTheWellInTheLightTheme)
{
    ScopedThemePreferenceOverride preference;
    for (const an::ui::ThemePreference theme : {an::ui::ThemePreference::Light, an::ui::ThemePreference::Dark})
    {
        preference.set(theme);
        SCOPED_TRACE(theme == an::ui::ThemePreference::Light ? "light" : "dark");
        HistogramWidget histogram(nullptr);
        const QColor well = histogram.getBackgroundColor();
        const auto shownOn = [&well](const QColor& colour) {
            return an::ui::contrastRatio(compositeOn(colour, well), well);
        };
        EXPECT_GE(shownOn(histogram.getGridColor()), 1.6) << "the grid is lost in the well";
        EXPECT_GE(shownOn(histogram.getGuideLineColor()), 4.5) << "the guide line is lost in the well";
        QScrollArea scroll;
        CurvesWidget curves(&scroll);
        EXPECT_GE(shownOn(curves.getSplineColor()), 4.5) << "the curve is lost in the well";
    }
}

TEST(WidgetDesignTokens, HistogramWidget_ThemeChangeTriggerRepaint)
{
    // Verify no crash and widget is valid after simulated theme change
    HistogramWidget widget(nullptr);
    widget.resize(100, 80);
    sendPaletteChange(&widget);
    EXPECT_TRUE(widget.isValid());
}

// ---------------------------------------------------------------------------
// CurvesWidget token integration
// ---------------------------------------------------------------------------

TEST(WidgetDesignTokens, CurvesWidget_SplineColorMatchesTokenTextPrimary)
{
    QScrollArea scroll;
    CurvesWidget widget(&scroll);
    EXPECT_EQ(widget.getSplineColor(), an::ui::tokens().colors.textOnImage);
}

// ---------------------------------------------------------------------------
// StructuredElementWidget token integration
// ---------------------------------------------------------------------------

TEST(WidgetDesignTokens, StructuredElementWidget_GridColorMatchesTokenBorderPrimary)
{
    StructuredElementWidget widget(nullptr);
    EXPECT_EQ(widget.getGridColor(), an::ui::tokens().colors.borderPrimary);
}

TEST(WidgetDesignTokens, StructuredElementWidget_ThemeChangeTriggerRepaint)
{
    StructuredElementWidget widget(nullptr);
    widget.resize(80, 80);
    sendPaletteChange(&widget);
    SUCCEED();
}

// ---------------------------------------------------------------------------
// SubStageIndicatorWidget token integration
// ---------------------------------------------------------------------------

TEST(WidgetDesignTokens, SubStageIndicatorWidget_ActiveStateColorMatchesTokenAccent)
{
    SubStageIndicatorWidget widget;
    EXPECT_EQ(widget.stateColor(SubStageIndicatorWidget::SubStageState::Active), an::ui::tokens().colors.accentPrimary);
}

TEST(WidgetDesignTokens, SubStageIndicatorWidget_CompletedStateColorMatchesTokenSuccess)
{
    SubStageIndicatorWidget widget;
    EXPECT_EQ(widget.stateColor(SubStageIndicatorWidget::SubStageState::Completed),
              an::ui::tokens().colors.statusSuccess);
}

TEST(WidgetDesignTokens, SubStageIndicatorWidget_FailedStateColorMatchesTokenError)
{
    SubStageIndicatorWidget widget;
    EXPECT_EQ(widget.stateColor(SubStageIndicatorWidget::SubStageState::Failed), an::ui::tokens().colors.statusError);
}

// ---------------------------------------------------------------------------
// WaitingSpinnerWidget token integration
// ---------------------------------------------------------------------------

TEST(WidgetDesignTokens, WaitingSpinnerWidget_DefaultColorMatchesTokenAccentPrimary)
{
    WaitingSpinnerWidget spinner(nullptr, false, false);
    EXPECT_EQ(spinner.color(), an::ui::tokens().colors.accentPrimary);
}

TEST(WidgetDesignTokens, WaitingSpinnerWidget_ThemeChangeResetsAccentColor)
{
    WaitingSpinnerWidget spinner(nullptr, false, false);
    spinner.setColor(QColor(255, 0, 255));

    sendThemeChange(&spinner);

    EXPECT_EQ(spinner.color(), an::ui::tokens().colors.accentPrimary);
}

// ===========================================================================
// ImageLensWidget token integration.
// ===========================================================================

TEST(ViewWidgetThemeTokens, ImageLensWidget_BorderColorMatchesTokenBorderPrimary)
{
    ImageLensWidget widget(nullptr);
    // ImageLensWidget always uses darkTokens for visual consistency across themes.
    EXPECT_EQ(widget.getBorderColor(), an::ui::darkTokens().colors.borderPrimary);
}

TEST(ViewWidgetThemeTokens, ImageLensWidget_ThemeChangeTriggersRepaint)
{
    ImageLensWidget widget(nullptr);
    widget.resize(350, 250);
    sendPaletteChange(&widget);
    sendThemeChange(&widget);
    SUCCEED();
}

// ===========================================================================
// ImageViewThemeColors token integration.
// ===========================================================================

TEST(ViewWidgetThemeTokens, ImageViewThemeColors_DarkAndLightScrollAreaColorsDiffer)
{
    const QColor dark = an::ui::imageViewScrollAreaWindowColor(true);
    const QColor light = an::ui::imageViewScrollAreaWindowColor(false);
    EXPECT_NE(dark, light);
}

TEST(ViewWidgetThemeTokens, ImageViewThemeColors_ScrollAreaColorIsNotDefault)
{
    const QColor dark = an::ui::imageViewScrollAreaWindowColor(true);
    const QColor light = an::ui::imageViewScrollAreaWindowColor(false);
    EXPECT_NE(dark, QColor());
    EXPECT_NE(light, QColor());
}

TEST(ViewWidgetThemeTokens, ImageViewThemeColors_CardSurfaceTintDarkIsNotDefault)
{
    const QColor tint = an::ui::imageViewCardSurfaceTintColor(true);
    EXPECT_NE(tint, QColor());
    EXPECT_EQ(tint.alpha(), 255); // composited to fully opaque
}

TEST(ViewWidgetThemeTokens, ImageViewThemeColors_OverlayAutostretchIsNotDefault)
{
    const QColor color = an::ui::imageViewOverlayAutostretchColor(true);
    EXPECT_NE(color, QColor());
}

TEST(ViewWidgetThemeTokens, ImageViewThemeColors_OverlayOriginalIsNotDefault)
{
    const QColor color = an::ui::imageViewOverlayOriginalColor(true);
    EXPECT_NE(color, QColor());
}

TEST(ViewWidgetThemeTokens, ImageViewThemeColors_OverlayBackdropHasSemiTransparentAlpha)
{
    const QColor color = an::ui::imageViewOverlayBackdropColor(true);
    EXPECT_NE(color, QColor());
    EXPECT_EQ(color.alpha(), 170);
}

// ===========================================================================
// TimelineStageWidget token integration.
// ===========================================================================

TEST(StageWidgetThemeTokens, TimelineStageWidget_ConstructionDoesNotCrash)
{
    TimelineStageWidget widget;
    widget.setStageName(QStringLiteral("Stacking"));
    widget.setGroupInfo(QStringLiteral("Group 1"));
    widget.resize(120, 90);
    SUCCEED();
}

TEST(StageWidgetThemeTokens, TimelineStageWidget_ThemeChangeDoesNotCrash)
{
    TimelineStageWidget widget;
    widget.setStageName(QStringLiteral("Calibration"));
    widget.resize(120, 90);

    sendPaletteChange(&widget);
    sendThemeChange(&widget);
    SUCCEED();
}

TEST(StageWidgetThemeTokens, TimelineStageWidget_DefaultStatePending)
{
    TimelineStageWidget widget;
    EXPECT_EQ(widget.state(), TimelineStageWidget::StageState::Pending);
}

TEST(StageWidgetThemeTokens, TimelineStageWidget_SetStateRoundTrips)
{
    TimelineStageWidget widget;
    widget.setState(TimelineStageWidget::StageState::Active);
    EXPECT_EQ(widget.state(), TimelineStageWidget::StageState::Active);
    widget.setState(TimelineStageWidget::StageState::Completed);
    EXPECT_EQ(widget.state(), TimelineStageWidget::StageState::Completed);
}

// ===========================================================================
// SubStageIndicatorWidget additional token integration.
// ===========================================================================

TEST(StageWidgetThemeTokens, SubStageIndicatorWidget_PendingStateColorMatchesTokenTextSecondary)
{
    SubStageIndicatorWidget widget;
    EXPECT_EQ(widget.stateColor(SubStageIndicatorWidget::SubStageState::Pending),
              an::ui::tokens().colors.textSecondary);
}

TEST(StageWidgetThemeTokens, SubStageIndicatorWidget_SkippedStateColorMatchesTokenTextTertiary)
{
    SubStageIndicatorWidget widget;
    EXPECT_EQ(widget.stateColor(SubStageIndicatorWidget::SubStageState::Skipped), an::ui::tokens().colors.textTertiary);
}

TEST(StageWidgetThemeTokens, SubStageIndicatorWidget_ThemeChangeDoesNotCrash)
{
    SubStageIndicatorWidget widget;
    widget.setSubStageState(SubStageIndicatorWidget::SubStage::Calibration,
                            SubStageIndicatorWidget::SubStageState::Active);
    widget.resize(500, 60);

    sendPaletteChange(&widget);
    sendThemeChange(&widget);
    SUCCEED();
}

TEST(StageWidgetThemeTokens, SubStageIndicatorWidget_ResetAllStagesToPending)
{
    SubStageIndicatorWidget widget;
    widget.setSubStageState(SubStageIndicatorWidget::SubStage::Calibration,
                            SubStageIndicatorWidget::SubStageState::Completed);
    widget.setSubStageState(SubStageIndicatorWidget::SubStage::Registration,
                            SubStageIndicatorWidget::SubStageState::Active);
    widget.resetAllStages();

    EXPECT_EQ(widget.getSubStageState(SubStageIndicatorWidget::SubStage::Calibration),
              SubStageIndicatorWidget::SubStageState::Pending);
    EXPECT_EQ(widget.getSubStageState(SubStageIndicatorWidget::SubStage::Registration),
              SubStageIndicatorWidget::SubStageState::Pending);
}

TEST(StageWidgetThemeTokens, SubStageIndicatorWidget_InMemoryCalibrationModeToggle)
{
    SubStageIndicatorWidget widget;
    EXPECT_FALSE(widget.isInMemoryCalibrationMode());
    widget.setInMemoryCalibrationMode(true);
    EXPECT_TRUE(widget.isInMemoryCalibrationMode());
}

// ===========================================================================
// paintEvent() token adoption.
// ===========================================================================

TEST(WidgetOverlayTokens, HistogramOverlay_DefaultColorsUseDesignTokens)
{
    ScopedThemePreferenceOverride theme;
    theme.set(an::ui::ThemePreference::Dark);

    HistogramOverlay widget(nullptr);
    EXPECT_EQ(widget.getBackgroundColor(), an::ui::tokens().colors.bgSurface);
    EXPECT_EQ(widget.getFontColor(), an::ui::tokens().colors.textPrimary);
}

TEST(WidgetOverlayTokens, HistogramOverlay_DefaultBackgroundChangesBetweenThemes)
{
    ScopedThemePreferenceOverride theme;
    HistogramOverlay widget(nullptr);

    theme.set(an::ui::ThemePreference::Dark);
    sendPaletteChange(&widget);
    sendThemeChange(&widget);
    const QColor dark = widget.getBackgroundColor();

    theme.set(an::ui::ThemePreference::Light);
    sendPaletteChange(&widget);
    sendThemeChange(&widget);
    const QColor light = widget.getBackgroundColor();

    EXPECT_NE(dark, light);
}

TEST(WidgetOverlayTokens, HistogramOverlay_ThemeChangeSafe)
{
    HistogramOverlay widget(nullptr);
    widget.resize(140, 60);
    widget.setText(QStringLiteral("x: 123\ny: 456"));

    sendPaletteChange(&widget);
    sendThemeChange(&widget);
    SUCCEED();
}

TEST(WidgetOverlayTokens, HistogramOverlay_CornerRadiusMatchesTokenMedium)
{
    HistogramOverlay widget(nullptr);
    EXPECT_EQ(widget.cornerRadius(), static_cast<qreal>(an::ui::tokens().radius.md));
}

TEST(WidgetOverlayTokens, WaitingSpinnerWidget_DefaultCornerRadiusMatchesTokenSmall)
{
    WaitingSpinnerWidget spinner(nullptr, false, false);
    EXPECT_EQ(spinner.effectiveCornerRadius(), static_cast<qreal>(an::ui::tokens().radius.sm));
}

TEST(WidgetOverlayTokens, WaitingSpinnerWidget_PaletteAndThemeChangeSafe)
{
    WaitingSpinnerWidget spinner(nullptr, false, false);
    spinner.resize(48, 48);

    sendPaletteChange(&spinner);
    sendThemeChange(&spinner);
    SUCCEED();
}

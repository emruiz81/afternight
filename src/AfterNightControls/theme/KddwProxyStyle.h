// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightControlsExport.h"

#include <QProxyStyle>
#include <QRect>

#include <optional>

namespace an::ui
{

struct DesignTokens;

/// The style of the dock library's tab strips and of a workspace's dock main window.
///
/// Installed on a dock main window, it gives the window the dock palette, which the parts inside the dock area inherit;
/// a style set on a widget is that widget's alone - Qt hands it to no child - so the parts themselves, the title bars,
/// the separators, the groups and their buttons, are drawn by their own paint events (`controls/KDDockWidgetsHelper.h`)
/// and by the application's style. Standard painting is delegated to an AfterNight base style through the proxy chain.
///
/// Usage:
/// @code
///   auto* kddwStyle = an::ui::installKddwProxyStyle(dockMainWindow);
///   // ... on theme change:
///   kddwStyle->refreshThemeTokens();
/// @endcode
///
/// It is also the style of each tab strip of the dock library (`AN_TabBar` sets it, in place of the library's own),
/// so that what the library paints itself - the tabs, and the picture of a tab dragged along its strip - is drawn in
/// the Observatory look: the strip tells it what each tab shows (`ObservatoryDockTabSource`), and it places the tab's
/// close button and keeps the library's rule that tabs are not animated. Each override hands a tab strip's element to
/// the strip's code in one line at its top; what that code leaves falls through to the base style.
class AFTERNIGHTCONTROLS_API KddwProxyStyle : public QProxyStyle
{
public:
    /// Constructs the KDDW proxy style.
    /// @param baseStyle  Optional owned base style. If null, an independent AfterNight base style is created.
    explicit KddwProxyStyle(QStyle* baseStyle = nullptr);
    ~KddwProxyStyle() override;

    // ── Primitives ──────────────────────────────────────────────
    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget = nullptr) const override;

    // ── Controls ────────────────────────────────────────────────
    void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                     const QWidget* widget = nullptr) const override;

    // ── Geometry ────────────────────────────────────────────────
    [[nodiscard]] int pixelMetric(PixelMetric metric, const QStyleOption* option = nullptr,
                                  const QWidget* widget = nullptr) const override;

    [[nodiscard]] QRect subElementRect(SubElement element, const QStyleOption* option,
                                       const QWidget* widget = nullptr) const override;

    [[nodiscard]] int styleHint(StyleHint hint, const QStyleOption* option = nullptr, const QWidget* widget = nullptr,
                                QStyleHintReturn* returnData = nullptr) const override;

    // ── Polish / Unpolish ───────────────────────────────────────
    void polish(QWidget* widget) override;
    void polish(QPalette& palette) override;

    // ── Theme API ───────────────────────────────────────────────
    /// Refresh token pointer and re-polish all KDDW widgets.
    void refreshThemeTokens();

private:
    // The drawing of a dock tab strip. Each answers whether it decided the element; what it leaves is the overrides'
    // of the other dock widgets.
    [[nodiscard]] bool drawObservatoryPrimitive(PrimitiveElement element, const QStyleOption* option,
                                                const QWidget* widget) const;
    [[nodiscard]] bool drawObservatoryControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                                              const QWidget* widget) const;
    [[nodiscard]] std::optional<int> observatoryPixelMetric(PixelMetric metric, const QWidget* widget) const;
    [[nodiscard]] std::optional<QRect> observatorySubElementRect(SubElement element, const QStyleOption* option,
                                                                 const QWidget* widget) const;
    [[nodiscard]] std::optional<int> observatoryStyleHint(StyleHint hint, const QWidget* widget) const;

    void setupDockPalette(QPalette& palette) const;

    const DesignTokens* m_tokens = nullptr;
};

/// Install a KddwProxyStyle on @p dockMainWindow. Call once during bootstrap.
/// Returns a non-owning pointer (the widget takes ownership).
AFTERNIGHTCONTROLS_API KddwProxyStyle* installKddwProxyStyle(QWidget* dockMainWindow);

/// Returns the currently installed KddwProxyStyle, or nullptr.
[[nodiscard]] AFTERNIGHTCONTROLS_API KddwProxyStyle* installedKddwProxyStyle();

} // namespace an::ui

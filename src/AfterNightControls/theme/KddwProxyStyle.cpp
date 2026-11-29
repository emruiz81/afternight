// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "theme/KddwProxyStyle.h"

#include "theme/AnDesignTokens.h"
#include "theme/AnProxyStyle.h"
#include "theme/ObservatoryDock.h"

#include <QApplication>
#include <QPainter>
#include <QStyleOption>
#include <QStyleOptionTab>
#include <QTabBar>
#include <QToolButton>

namespace
{

/// Global raw pointer — the dock main window owns the style via setStyle().
an::ui::KddwProxyStyle* g_installedKddwStyle = nullptr;

} // anonymous namespace

namespace an::ui
{

// ════════════════════════════════════════════════════════════════════════════
// Construction
// ════════════════════════════════════════════════════════════════════════════

KddwProxyStyle::KddwProxyStyle(QStyle* baseStyle)
    : QProxyStyle(baseStyle ? baseStyle : new AnProxyStyle()), m_tokens(&tokens())
{
}

KddwProxyStyle::~KddwProxyStyle()
{
    if (g_installedKddwStyle == this)
    {
        g_installedKddwStyle = nullptr;
    }
}

void KddwProxyStyle::refreshThemeTokens()
{
    m_tokens = &tokens();

    // Re-polish the dock main window to cascade updated palettes.
    if (auto* dockWindow = qobject_cast<QWidget*>(parent()))
    {
        QPalette pal = dockWindow->palette();
        setupDockPalette(pal);
        dockWindow->setPalette(pal);

        for (auto* child : dockWindow->findChildren<QWidget*>())
        {
            polish(child);
            child->update();
        }
    }
}

// ════════════════════════════════════════════════════════════════════════════
// Polish
// ════════════════════════════════════════════════════════════════════════════

void KddwProxyStyle::polish(QWidget* widget)
{
    QProxyStyle::polish(widget);

    if (!widget)
        return;

    // Enable hover tracking for interactive KDDW widgets
    if (qobject_cast<QTabBar*>(widget) || qobject_cast<QToolButton*>(widget) || qobject_cast<QPushButton*>(widget))
    {
        widget->setAttribute(Qt::WA_Hover, true);
    }
}

void KddwProxyStyle::polish(QPalette& palette)
{
    setupDockPalette(palette);
}

void KddwProxyStyle::setupDockPalette(QPalette& palette) const
{
    const auto& c = m_tokens->colors;
    const auto& layers = m_tokens->layers;
    const auto& materials = m_tokens->materials;

    palette.setColor(QPalette::Window, materials.micaSurface);
    palette.setColor(QPalette::WindowText, c.textPrimary);
    palette.setColor(QPalette::Base, materials.solidSurface);
    palette.setColor(QPalette::AlternateBase, materials.acrylicSurface);
    palette.setColor(QPalette::Text, c.textPrimary);
    palette.setColor(QPalette::BrightText, c.textAccent);
    palette.setColor(QPalette::Button, layers.surface2);
    palette.setColor(QPalette::ButtonText, c.textPrimary);
    palette.setColor(QPalette::Highlight, c.accentPrimary);
    palette.setColor(QPalette::HighlightedText, c.textOnAccent);
    palette.setColor(QPalette::Mid, c.borderSubtle); // used by Group frame border
    palette.setColor(QPalette::Light, layers.surface4);
    palette.setColor(QPalette::Dark, c.borderSubtle);
    palette.setColor(QPalette::Shadow, c.shadowOverlay);
}

// ════════════════════════════════════════════════════════════════════════════
// drawPrimitive
// ════════════════════════════════════════════════════════════════════════════

void KddwProxyStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                                   const QWidget* widget) const
{
    if (drawObservatoryPrimitive(element, option, widget))
    {
        return;
    }
    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

// ════════════════════════════════════════════════════════════════════════════
// drawControl
// ════════════════════════════════════════════════════════════════════════════

void KddwProxyStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                                 const QWidget* widget) const
{
    if (drawObservatoryControl(element, option, painter, widget))
    {
        return;
    }
    QProxyStyle::drawControl(element, option, painter, widget);
}

// ════════════════════════════════════════════════════════════════════════════
// pixelMetric
// ════════════════════════════════════════════════════════════════════════════

int KddwProxyStyle::pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const
{
    if (const std::optional<int> answer = observatoryPixelMetric(metric, widget))
    {
        return *answer;
    }
    switch (metric)
    {
    case PM_DockWidgetTitleBarButtonMargin:
        return m_tokens->spacing.xs;

    case PM_DockWidgetTitleMargin:
        return m_tokens->spacing.sm;

    case PM_SplitterWidth:
        return 3; // thin separator – accent glow on hover makes it easy to grab

    case PM_TabBarTabHSpace:
        return m_tokens->spacing.lg;

    case PM_TabBarTabVSpace:
        return m_tokens->spacing.sm;

    case PM_TabCloseIndicatorWidth:
    case PM_TabCloseIndicatorHeight:
        return 14;

    default:
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
}

QRect KddwProxyStyle::subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const
{
    if (const std::optional<QRect> answer = observatorySubElementRect(element, option, widget))
    {
        return *answer;
    }
    return QProxyStyle::subElementRect(element, option, widget);
}

int KddwProxyStyle::styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget,
                              QStyleHintReturn* returnData) const
{
    if (const std::optional<int> answer = observatoryStyleHint(hint, widget))
    {
        return *answer;
    }
    return QProxyStyle::styleHint(hint, option, widget, returnData);
}

// ════════════════════════════════════════════════════════════════════════════
// A dock tab strip
// ════════════════════════════════════════════════════════════════════════════

namespace
{

/// The tab strip the style paints, when it tells what its tabs show.
const ObservatoryDockTabSource* tabSourceOf(const QWidget* widget)
{
    return dynamic_cast<const ObservatoryDockTabSource*>(widget);
}

/// The index of the tab an option is for: the one it names, or the strip's tab with its rectangle.
int tabIndexOf(const QStyleOptionTab& tab, const QWidget* widget)
{
    if (tab.tabIndex >= 0)
    {
        return tab.tabIndex;
    }
    if (const auto* strip = qobject_cast<const QTabBar*>(widget))
    {
        for (int index = 0; index < strip->count(); ++index)
        {
            if (strip->tabRect(index) == tab.rect)
            {
                return index;
            }
        }
    }
    return -1;
}

} // namespace

bool KddwProxyStyle::drawObservatoryPrimitive(PrimitiveElement element, const QStyleOption* /*option*/,
                                              const QWidget* widget) const
{
    if (tabSourceOf(widget) == nullptr)
    {
        return false;
    }
    switch (element)
    {
    case PE_FrameTabBarBase:
    case PE_IndicatorTabTear:
    case PE_IndicatorTabTearRight:
        // The strip's ground and hairline are its stack's; a cut tab shows no tear.
        return true;
    default:
        return false;
    }
}

bool KddwProxyStyle::drawObservatoryControl(ControlElement element, const QStyleOption* option, QPainter* painter,
                                            const QWidget* widget) const
{
    const ObservatoryDockTabSource* source = tabSourceOf(widget);
    const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option);
    if (source == nullptr || tab == nullptr)
    {
        return false;
    }
    switch (element)
    {
    case CE_TabBarTab: {
        const int index = tabIndexOf(*tab, widget);
        if (index < 0)
        {
            return true;
        }
        ObservatoryDockTabState state;
        state.enabled = (tab->state & State_Enabled) != 0;
        state.current = (tab->state & State_Selected) != 0;
        state.hovered = state.enabled && (tab->state & State_MouseOver) != 0;
        state.activeGroup = !widget->property("forceUnselected").toBool();
        paintObservatoryDockTab(*painter, tab->rect, source->observatoryDockTab(index), state);
        return true;
    }
    case CE_TabBarTabShape:
    case CE_TabBarTabLabel:
        // Drawn whole as the tab.
        return true;
    default:
        return false;
    }
}

std::optional<int> KddwProxyStyle::observatoryPixelMetric(PixelMetric metric, const QWidget* widget) const
{
    if (tabSourceOf(widget) == nullptr)
    {
        return std::nullopt;
    }
    switch (metric)
    {
    case PM_TabBarTabOverlap:
    case PM_TabBarTabShiftHorizontal:
    case PM_TabBarTabShiftVertical:
    case PM_TabBarBaseOverlap:
    case PM_TabBarBaseHeight:
        // Tabs side by side, none raised over another, no base under them.
        return 0;
    default:
        return std::nullopt;
    }
}

std::optional<QRect> KddwProxyStyle::observatorySubElementRect(SubElement element, const QStyleOption* option,
                                                               const QWidget* widget) const
{
    const ObservatoryDockTabSource* source = tabSourceOf(widget);
    const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option);
    if (source == nullptr || tab == nullptr)
    {
        return std::nullopt;
    }
    const int index = tabIndexOf(*tab, widget);
    if (index < 0)
    {
        return std::nullopt;
    }
    const ObservatoryDockTabParts parts = observatoryDockTabParts(tab->rect, source->observatoryDockTab(index));
    switch (element)
    {
    case SE_TabBarTabRightButton:
        return parts.close;
    case SE_TabBarTabLeftButton:
        return QRect();
    case SE_TabBarTabText:
        return parts.name;
    default:
        return std::nullopt;
    }
}

std::optional<int> KddwProxyStyle::observatoryStyleHint(StyleHint hint, const QWidget* widget) const
{
    if (tabSourceOf(widget) == nullptr)
    {
        return std::nullopt;
    }
    switch (hint)
    {
    case SH_Widget_Animation_Duration:
        // The dock library sets a style of its own on its strips for this: a tab removed while an animation runs would
        // be painted after it is gone.
        return 0;
    case SH_TabBar_CloseButtonPosition:
        return static_cast<int>(QTabBar::RightSide);
    case SH_TabBar_Alignment:
        return static_cast<int>(Qt::AlignLeft);
    case SH_TabBar_ElideMode:
        return static_cast<int>(Qt::ElideMiddle);
    default:
        return std::nullopt;
    }
}

// ════════════════════════════════════════════════════════════════════════════
// Install / query
// ════════════════════════════════════════════════════════════════════════════

KddwProxyStyle* installKddwProxyStyle(QWidget* dockMainWindow)
{
    if (!dockMainWindow)
        return nullptr;

    auto* style = new KddwProxyStyle();
    style->setParent(dockMainWindow); // ensure lifetime management
    dockMainWindow->setStyle(style);
    g_installedKddwStyle = style;
    return style;
}

KddwProxyStyle* installedKddwProxyStyle()
{
    return g_installedKddwStyle;
}

} // namespace an::ui

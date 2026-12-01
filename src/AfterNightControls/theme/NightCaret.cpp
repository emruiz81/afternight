// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "theme/NightCaret.h"

#include "theme/AnDesignTokens.h"

#include <QAbstractScrollArea>
#include <QEvent>
#include <QLineEdit>
#include <QPaintEngine>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScopeGuard>
#include <QTextEdit>
#include <QWidget>

namespace an::ui
{
namespace
{

/// The features a paint engine says it has, `QPaintEngine::gccaps`: what its own class sets as it is made, and reaches
/// here through a pointer to the member, which a class derived from the engine's may form. Never made, it leaves the
/// engine's pure functions as they are, so it is abstract and not final: Clang refuses a class that is both.
struct EngineFeatures : QPaintEngine
{
    [[nodiscard]] static QPaintEngine::PaintEngineFeatures QPaintEngine::* member()
    {
        return &EngineFeatures::gccaps;
    }
};

/// What a scroll area paints its viewport with, `QAbstractScrollArea::viewportEvent`, which Qt's own filter on the
/// viewport hands each of its events to; reached through a pointer to the member, as the engine's features are.
struct ViewportEvents final : QAbstractScrollArea
{
    [[nodiscard]] static bool (QAbstractScrollArea::* member())(QEvent*)
    {
        return &ViewportEvents::viewportEvent;
    }
};

/// The text edit or plain text edit a widget is the viewport of, which paints the text and the caret on it.
QAbstractScrollArea* textEditPaintingOn(const QWidget* widget)
{
    QWidget* const parent = widget->parentWidget();
    if (auto* const text = qobject_cast<QTextEdit*>(parent); text != nullptr && text->viewport() == widget)
    {
        return text;
    }
    if (auto* const plain = qobject_cast<QPlainTextEdit*>(parent); plain != nullptr && plain->viewport() == widget)
    {
        return plain;
    }
    return nullptr;
}

/// Whether a caret is painted on a widget: a line edit's on itself, a text edit's and a plain text edit's on their
/// viewport.
bool paintsACaret(const QWidget* widget)
{
    return qobject_cast<const QLineEdit*>(widget) != nullptr || textEditPaintingOn(widget) != nullptr;
}

/// The viewport a text edit or a plain text edit paints its text on; nothing for another widget.
QWidget* viewportOf(QWidget* widget)
{
    if (auto* const text = qobject_cast<QTextEdit*>(widget))
    {
        return text->viewport();
    }
    if (auto* const plain = qobject_cast<QPlainTextEdit*>(widget))
    {
        return plain->viewport();
    }
    return nullptr;
}

} // namespace

NightCaret::NightCaret(QObject* parent) : QObject(parent) {}

NightCaret::~NightCaret() = default;

void NightCaret::watch(QWidget* widget)
{
    if (widget == nullptr)
    {
        return;
    }
    if (paintsACaret(widget))
    {
        widget->installEventFilter(this);
    }
    // A text edit is polished before its viewport is; a viewport set later is polished as a widget of its own.
    if (QWidget* const viewport = viewportOf(widget))
    {
        viewport->installEventFilter(this);
    }
}

void NightCaret::forget(QWidget* widget)
{
    if (widget == nullptr)
    {
        return;
    }
    widget->removeEventFilter(this);
    if (QWidget* const viewport = viewportOf(widget))
    {
        viewport->removeEventFilter(this);
    }
}

bool NightCaret::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::Paint || !isNightMode())
    {
        return QObject::eventFilter(watched, event);
    }
    // Only widgets are watched. The engine the field is about to paint with is the one a painter opened on it now
    // has: the window's backing store's, or the picture's a render draws it into.
    auto* const surface = static_cast<QWidget*>(watched);
    QPaintEngine* engine = nullptr;
    {
        const QPainter probe(surface);
        engine = probe.paintEngine();
    }
    if (engine == nullptr || !engine->hasFeature(QPaintEngine::RasterOpModes))
    {
        return false;
    }
    // The field paints itself, its engine saying meanwhile that it cannot invert, so Qt fills the caret with the pen it
    // writes the text in; then the engine says what it said before. A text edit paints its viewport as Qt's own filter
    // on the viewport has it paint, through the edit's viewport events. The paint is the field's whole paint, so it is
    // never delivered again.
    QPaintEngine::PaintEngineFeatures& features = engine->*EngineFeatures::member();
    const QPaintEngine::PaintEngineFeatures said = features;
    const auto sayAgain = qScopeGuard([&features, said]() { features = said; });
    features &= ~QPaintEngine::RasterOpModes;
    if (QAbstractScrollArea* const edit = textEditPaintingOn(surface))
    {
        (void)(edit->*ViewportEvents::member())(event);
    }
    else
    {
        (void)watched->event(event);
    }
    return true;
}

} // namespace an::ui

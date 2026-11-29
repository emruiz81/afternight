// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "components/BodyWheel.h"

#include <QAbstractScrollArea>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QPointer>
#include <QScrollArea>
#include <QScrollBar>
#include <QWidget>

namespace an::ui
{

namespace
{

/// What marks a body the wheel scrolls: once for a body, the guard going with it.
constexpr char kGuarded[] = "anWheelScrollsBody";

/// Watches the wheel for one body: the application's filter, so that it sees a notch over any field of the body, as
/// deep and as late as the field was made.
class BodyWheelGuard final : public QObject
{
public:
    explicit BodyWheelGuard(QScrollArea& body) : QObject(&body), m_body(&body)
    {
        qApp->installEventFilter(this);
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() != QEvent::Wheel || m_body.isNull())
        {
            return false;
        }
        auto* const widget = qobject_cast<QWidget*>(watched);
        QWidget* const content = m_body->widget();
        if (widget == nullptr || content == nullptr || !content->isAncestorOf(widget))
        {
            return false;
        }
        QWidget* const field = fieldUnder(*widget, *content);
        if (field == nullptr || field->hasFocus() || field->isAncestorOf(QApplication::focusWidget()))
        {
            return false;
        }
        // The body takes the notch, as its bar does.
        QApplication::sendEvent(m_body->verticalScrollBar(), event);
        return true;
    }

private:
    /// The field the pointer is over - a combo box, a spin box, a slider - or none: a list or a table of the body
    /// scrolls itself.
    [[nodiscard]] static QWidget* fieldUnder(QWidget& widget, const QWidget& content)
    {
        for (QWidget* part = &widget; part != nullptr && part != &content; part = part->parentWidget())
        {
            if (qobject_cast<QComboBox*>(part) != nullptr || qobject_cast<QAbstractSpinBox*>(part) != nullptr ||
                qobject_cast<QAbstractSlider*>(part) != nullptr)
            {
                return part;
            }
            if (qobject_cast<QAbstractScrollArea*>(part) != nullptr)
            {
                return nullptr;
            }
        }
        return nullptr;
    }

    QPointer<QScrollArea> m_body;
};

} // namespace

void letTheWheelScroll(QScrollArea& body)
{
    if (!body.property(kGuarded).toBool())
    {
        body.setProperty(kGuarded, true);
        new BodyWheelGuard(body);
    }
}

bool wheelScrollsTheBody(const QScrollArea& body)
{
    return body.property(kGuarded).toBool();
}

} // namespace an::ui

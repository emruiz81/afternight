// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The caret of the text fields under Night. Qt draws a text field's caret as the inverse of the pixels under it, and
/// no token reaches it: on Night's dark red the inverse is a cyan. `THEME_SYSTEM.md`, "Night", says how the style has
/// Qt draw it in the text's colour instead.

#include <QObject>

class QEvent;
class QWidget;

namespace an::ui
{

/// Has Qt draw the caret of the text fields the style polishes in the field's text colour while Night is in force.
///
/// Qt inverts the pixels under a caret only on a paint engine that says it can (`QPaintEngine::RasterOpModes`), and
/// otherwise fills the caret with the pen it writes the text in. Under Night this paints each text field - a line edit,
/// and the viewport of a text edit or of a plain text edit - itself, its engine saying for the length of that paint
/// that it cannot invert: the caret is Qt's own in all but its colour, where Qt places it, as wide and blinking as Qt
/// draws it, and shown when Qt shows one. Every other paint is the field's own, and by day nothing changes.
class NightCaret final : public QObject
{
public:
    explicit NightCaret(QObject* parent = nullptr);
    ~NightCaret() override;

    NightCaret(const NightCaret&) = delete;
    NightCaret& operator=(const NightCaret&) = delete;
    NightCaret(NightCaret&&) = delete;
    NightCaret& operator=(NightCaret&&) = delete;

    /// Watches a widget the style polishes when a caret is painted on it: a line edit, a text edit's or a plain text
    /// edit's viewport, or a text edit, whose viewport it then watches. Watching one again changes nothing.
    void watch(QWidget* widget);

    /// Lets a widget the style unpolishes go.
    void forget(QWidget* widget);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};

} // namespace an::ui

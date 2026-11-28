// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// What a settings dialog's height does when one of its sections folds or opens. Such a dialog is as high as what it
/// holds and no higher than its screen leaves it; past that its body scrolls or gives way to its least
/// (`scheduleDialogResize`, `processes/FixedDialogUiSizing.h`). So where the screen leaves the open dialog room to
/// spare, a fold makes it lower; where the screen holds it, a fold leaves it no higher and its body asks for less. A
/// case that states both holds on a screen shorter than the dialog - the suites' 800 px one, where a dialog drawn in
/// Noto Sans can need more than that with a section folded - as on one that holds it whole.

#include <gtest/gtest.h>

#include <QMargins>
#include <QScreen>
#include <QScrollArea>
#include <QWidget>
#include <QWindow>

namespace an::tests::integration
{

/// A dialog's size, the room its screen leaves it and what its body asks for, read at one moment.
struct DialogExtent
{
    int width = 0;
    int height = 0;
    /// The most height the screen leaves the dialog: its available area's, the window's frame taken out.
    int room = 0;
    /// The height the dialog's own scroll areas' contents ask for: 0 where it has none.
    int body = 0;
};

/// Reads `dialog`'s extent. A scroll area of a dialog it owns, a window of its own, is not its body.
inline DialogExtent extentOf(const QWidget& dialog)
{
    DialogExtent extent{dialog.width(), dialog.height(), 0, 0};
    if (const QScreen* screen = dialog.screen())
    {
        QMargins frame;
        if (const QWindow* native = dialog.windowHandle())
        {
            frame = native->frameMargins();
        }
        extent.room = screen->availableGeometry().marginsRemoved(frame).height();
    }
    for (const QScrollArea* area : dialog.findChildren<QScrollArea*>())
    {
        if (area->window() == &dialog && area->isVisible() && area->widget() != nullptr)
        {
            extent.body += area->widget()->sizeHint().height();
        }
    }
    return extent;
}

/// Expects a dialog to have followed its body between `folded`, its extent with a section folded, and `open`, with
/// the section open: its width the same; where the screen leaves it room to spare open, lower folded; where the screen
/// holds it open, no higher folded, and its body asking for less.
inline void expectTheDialogFollowsItsBody(const DialogExtent& folded, const DialogExtent& open)
{
    EXPECT_EQ(folded.width, open.width);
    if (open.height < open.room)
    {
        EXPECT_LT(folded.height, open.height) << "the screen leaves the open dialog " << open.room - open.height
                                              << " px to spare, so with the section folded the dialog is lower";
    }
    else
    {
        EXPECT_LE(folded.height, open.height)
            << "the screen holds the open dialog at " << open.room << " px; with the section folded it is no higher";
        EXPECT_LT(folded.body, open.body) << "the screen holds the open dialog at " << open.room
                                          << " px; with the section folded its body asks for less";
    }
}

} // namespace an::tests::integration

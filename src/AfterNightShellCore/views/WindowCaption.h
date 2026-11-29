// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// A window's title bar in the form Night is in: under Night a white caption would undo the dark adaptation Night is
/// for, so a shell's window gives its title bar Night's form when it is shown and after every change of the look.

#include "AfterNightShellCoreExport.h"

#include <optional>

class QWidget;

namespace an::ui::shell
{

/// Gives a window's title bar the form Night is in: under Night the darkest surface with the primary text, and the
/// system's own otherwise. On Windows the window manager draws it so where the system has the attributes
/// (`DWMWA_CAPTION_COLOR`, `DWMWA_TEXT_COLOR`, Windows 11); elsewhere the title bar stays the system's.
///
/// @param window the window, which must be made - shown once - for its title bar to be given anything.
/// @return the form given: Night's (true) or the system's (false); none for a window not made yet.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::optional<bool> giveTitleBarNightsForm(QWidget& window);

} // namespace an::ui::shell

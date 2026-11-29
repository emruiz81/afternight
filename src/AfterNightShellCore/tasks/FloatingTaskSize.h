// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The size a task's window opens at and keeps: a shell floats a task's page in a window, and the window is sized as
/// the process's own window was, where a process window's size is kept.

#include "AfterNightShellCoreExport.h"

#include <QSize>
#include <QString>

#include <optional>

namespace an::ui
{
class IProcessSettingsProvider;
} // namespace an::ui

namespace an::ui::shell
{

/// The size a task's window opens at: the size its process's window was last given, kept with the process's settings,
/// or three quarters of `centre` when it was never given one; within `available` - the screen's available area - when
/// that holds `least`, and never under `least`.
///
/// @param settings where a process window's size is kept; null keeps none.
/// @param processName the process's name, as its settings are kept under it.
/// @param centre the size of the place a page is shown in.
/// @param least the least size a task's window has.
/// @param available the available area of the screen the window opens on; none bounds nothing.
[[nodiscard]] AFTERNIGHTSHELLCORE_API QSize floatingTaskSize(an::ui::IProcessSettingsProvider* settings,
                                                             const QString& processName, QSize centre, QSize least,
                                                             std::optional<QSize> available);

/// Keeps the size a task's window was given, where its process's window's size is kept: the process's settings and
/// its window's state stay as they are. An empty or invalid size keeps nothing.
///
/// @param settings where a process window's size is kept; null keeps nothing.
/// @param processName the process's name.
/// @param size the window's size.
AFTERNIGHTSHELLCORE_API void keepFloatingTaskSize(an::ui::IProcessSettingsProvider* settings,
                                                  const QString& processName, QSize size);

} // namespace an::ui::shell

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// What a shell's window gives back to the core as it goes, in the order the core needs: any shell's window ends so.

#include "AfterNightShellCoreExport.h"

#include <functional>

namespace an::ui::shell
{

class ApplicationCore;

/// Ends what a shell's window holds of the core as the window goes, once its own units have let go of the core: the
/// extensions' background work and sessions stop; the open process windows stop what they run and go, the thread pool
/// drained while every one is still there; `afterProcessWindows` runs - a shell's windows that held a process go after
/// it; the stores close after the windows that read them; the work handed to the window and not run yet goes; the
/// context takes back what the window handed it and is no one's context any more; the services answer through no
/// window; the views still listed go; the actions are given back; and the core holds no engine session provider.
/// Called once, from the window's destructor, before its base class deletes its children.
AFTERNIGHTSHELLCORE_API void endShellWindow(ApplicationCore& core,
                                            const std::function<void()>& afterProcessWindows = {});

} // namespace an::ui::shell

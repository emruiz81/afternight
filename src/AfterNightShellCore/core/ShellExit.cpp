// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "core/ShellExit.h"

#include "actions/ActionBindings.h"
#include "actions/ActionCatalogue.h"
#include "actions/ActionStateCoordinator.h"
#include "actions/ProcessMenuModel.h"
#include "core/ApplicationContext.h"
#include "core/ApplicationCore.h"
#include "services/DialogService.h"
#include "services/ExtensionService.h"
#include "services/FileDropHandler.h"
#include "services/OpenProcessRegistry.h"
#include "views/ViewService.h"

#include "controls/IAppContext.h"
#include "controls/ImageViewControlManager.h"
#include "controls/TopLevelProcessBaseControl.h"

#include <QPointer>

#include <vector>

namespace an::ui::shell
{

void endShellWindow(ApplicationCore& core, const std::function<void()>& afterProcessWindows)
{
    core.extensions().cancelBackgroundWork();
    core.extensions().stopSessions();

    // The process windows go before the stores they read: each stops what it still runs, the thread pool is drained
    // while every window is still there, only then are they deleted.
    const std::vector<TopLevelProcessBaseControl*> open = core.openProcesses().snapshot();
    const std::vector<QPointer<TopLevelProcessBaseControl>> openProcesses(open.begin(), open.end());
    an::ui::destroyProcessWindowsAtExit(openProcesses);
    if (afterProcessWindows)
    {
        afterProcessWindows();
    }

    // The stores go after the windows that read them.
    core.closeStores();

    // The work handed to the window and not run yet goes with it.
    core.discardPendingEvents();
    core.setEventTarget(nullptr);

    // The context is the core's: the window takes back what it handed it, and the windows destroyed after it - its
    // children - find no context.
    if (ApplicationContext* const context = core.context())
    {
        context->setDependencies({});
        if (an::ui::appContext() == context)
        {
            an::ui::clearAppContext();
        }
    }

    // The services answer through the window no more, and the views still listed go with it.
    ViewService& views = core.viewService();
    views.setHooks({});
    views.clearTaskSubject();
    views.manager().clear();
    core.dialogService().setHooks({});
    core.fileDrops().setHooks({});
    core.extensions().setHooks({});
    core.actionState().setHooks({});
    core.processMenus().setHooks({});
    core.actionBindings().setTargets({});
    // The actions are the core's: the window gives them back before its base class deletes its children.
    core.actions().release();
    core.setEngineSessionProvider(nullptr);
}

} // namespace an::ui::shell

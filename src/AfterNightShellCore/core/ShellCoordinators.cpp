// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "core/ShellCoordinators.h"

#include "actions/ActionCatalogue.h"
#include "actions/ActionStateCoordinator.h"
#include "core/ApplicationCore.h"
#include "services/AppEventBus.h"
#include "services/DialogService.h"
#include "services/ExtensionService.h"
#include "services/OpenProcessRegistry.h"
#include "services/RecentFilesModel.h"
#include "services/WindowGeometryStore.h"
#include "views/ViewService.h"

#include "app/AppLifecycleCoordinator.h"
#include "app/ChannelExtractor.h"
#include "app/DialogOrchestrationCoordinator.h"
#include "app/FileManager.h"
#include "app/IconManager.h"
#include "app/ImageOperationsCoordinator.h"
#include "app/MaskOverlayCoordinator.h"
#include "app/RuntimeStorageCoordinator.h"
#include "app/ThemeManager.h"
#include "controls/ExportSequenceControl.h"
#include "controls/ImageViewControlManager.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "theme/AnProxyStyle.h"

#include <QMainWindow>

namespace an::ui::shell
{

ShellCoordinators::ShellCoordinators() = default;
ShellCoordinators::~ShellCoordinators() = default;
ShellCoordinators::ShellCoordinators(ShellCoordinators&&) noexcept = default;
ShellCoordinators& ShellCoordinators::operator=(ShellCoordinators&&) noexcept = default;

ShellCoordinators makeShellCoordinators(ApplicationCore& core, ShellWindowParts parts)
{
    ShellCoordinators made;
    ImageViewControlManager* const viewManager = &core.viewService().manager();
    QMainWindow* const window = parts.window;
    const auto call = [](const std::function<void()>& hook) {
        if (hook)
        {
            hook();
        }
    };

    an::ui::ThemeManager::Dependencies themeDeps;
    themeDeps.darkMode = parts.darkMode;
    themeDeps.reloadIcons = [&core](const an::ui::ThemeIconRefreshRequest& request) {
        const std::shared_ptr<IconManager>& icons = core.iconManager();
        if (!icons)
        {
            return;
        }
        icons->setColors(request.normalIconColor, request.disabledIconColor);
        icons->setSemanticColors(request.infoIconColor, request.warningIconColor, request.errorIconColor,
                                 request.questionIconColor, request.successIconColor);
        icons->loadIcons(QStringLiteral(":/AfterNight/icons/SVG"));
        icons->loadIcons(QStringLiteral(":/AfterNight/icons/PNG"));
    };
    themeDeps.setActionIcons = [call, hook = parts.setActionIcons]() { call(hook); };
    themeDeps.toolbarLockLayout = parts.lockButton;
    themeDeps.isLayoutLocked = [hook = parts.isLayoutLocked]() { return hook && hook(); };
    themeDeps.imageViewControlManager = viewManager;
    themeDeps.dockMainWindow = parts.dockArea;
    themeDeps.forEachOpenProcess = [&core](const std::function<void(TopLevelProcessBaseControl*)>& visit) {
        core.openProcesses().forEach(visit);
    };
    themeDeps.mainWindow = window;
    const auto icon = [&core](const std::string& iconName) {
        const std::shared_ptr<IconManager>& icons = core.iconManager();
        return icons ? icons->getIcon(QString::fromUtf8(iconName)) : QIcon();
    };
    themeDeps.iconProvider = icon;
    made.theme = std::make_unique<an::ui::ThemeManager>(themeDeps);
    an::ui::ThemeManager* const theme = made.theme.get();

    an::ui::FileManager::Dependencies fileDeps;
    fileDeps.signalContext = window;
    fileDeps.recentFilesMenu = parts.recentFilesMenu;
    fileDeps.recentFiles = &core.recentFiles().entriesForEdit();
    fileDeps.lastOpenDirectory = &core.lastOpenDirectoryForEdit();
    fileDeps.recentFilesLimit = [&core]() { return core.recentFiles().limit(); };
    fileDeps.saveRecentFiles = [&core]() { core.recentFiles().save(); };
    fileDeps.reloadRecentFilesThumbnails = [call, hook = parts.recentFilesChanged]() { call(hook); };
    fileDeps.notifyRecentFilesListDeleted = [call, hook = parts.recentFilesCleared]() { call(hook); };
    fileDeps.rawOpenPolicy = [&core]() { return core.rawOpenPolicy(); };
    fileDeps.persistLastOpenDirectory = [&core](const QString& path) { core.setLastOpenDirectory(path); };
    fileDeps.switchToDockManager = [call, hook = parts.showViews]() { call(hook); };
    fileDeps.thumbnailsDirPath = [&core]() { return core.runtimeStorage().getThumbnailsDirPath(); };
    // A file the person opens is shown in a view of theirs; what a run wrote, in views of the run's.
    fileDeps.viewFactory = &core.viewService().userViews();
    fileDeps.resultViewFactory = &core.viewService();
    made.files = std::make_unique<an::ui::FileManager>(fileDeps);
    an::ui::FileManager* const files = made.files.get();

    an::ui::ImageOperationsCoordinator::Dependencies imageDeps;
    // On a task's page the image operations act on its target and the looking ones on its canvas.
    imageDeps.activeViewControl = [&core]() -> ImageViewControl* { return core.viewService().subjectView(); };
    imageDeps.lookingViewControl = [&core]() -> ImageViewControl* {
        return core.viewService().hasTaskSubject() ? core.viewService().lookingView() : nullptr;
    };
    imageDeps.listViewControls = [viewManager]() -> std::vector<ImageViewControl*> {
        return viewManager->getListOfImageViewControls();
    };
    imageDeps.messageParent = [window]() -> QWidget* { return window; };
    imageDeps.notifyErrorMessage = [&core, window](const QString& title, const QString& text) {
        core.dialogService().notifyErrorMessage(window, title, text);
    };
    // The image menu's actions that open no window: the processes library's table.
    imageDeps.nonInteractive = an::ui::nonInteractiveImageOperations();
    imageDeps.exportSequence = [](ImageViewControl* control) {
        if (control != nullptr)
        {
            (void)ExportSequenceControl::openFor(*control);
        }
    };
    made.imageOperations = std::make_unique<an::ui::ImageOperationsCoordinator>(imageDeps);

    an::ui::MaskOverlayCoordinator::Dependencies maskDeps;
    maskDeps.actions = core.actions().lookup();
    maskDeps.imageViewControlManager = viewManager;
    maskDeps.subjectView = [&core]() -> ImageViewControl* { return core.viewService().subjectView(); };
    maskDeps.notifyErrorMessage = [&core, window](const QString& title, const QString& text) {
        core.dialogService().notifyErrorMessage(window, title, text);
    };
    made.maskOverlay = std::make_unique<an::ui::MaskOverlayCoordinator>(maskDeps);

    an::ui::DialogOrchestrationCoordinator::Dependencies dialogDeps;
    dialogDeps.mainWindow = window;
    dialogDeps.darkMode = parts.darkMode;
    dialogDeps.extensionBackgroundWorkCancellationToken = core.extensions().cancellationToken();
    dialogDeps.globalSettingsPersistence = [&core]() { return core.globalSettingsStore(); };
    dialogDeps.recentFiles = &core.recentFiles().entriesForEdit();
    dialogDeps.getRecentFilesLimit = [&core]() { return core.recentFiles().limit(); };
    dialogDeps.iconProvider = icon;
    dialogDeps.removeRecentFileThumbnail = [files](const std::string& fileName) {
        files->removeRecentFileThumbnail(fileName);
    };
    dialogDeps.persistRecentFiles = [&core]() { core.recentFiles().save(); };
    dialogDeps.settingsApplied = [&core]() { core.extensions().settingsApplied(); };
    // The shell's Settings: its menu bar, shown on Alt or kept shown, where it has one.
    dialogDeps.keepMenuBarShown = parts.keepMenuBarShown;
    dialogDeps.updateRecentFilesMenuEntries = [files, call, hook = parts.recentFilesChanged]() {
        files->updateRecentFilesMenuEntries();
        // The settings changed the recent files: what shows them reads them again.
        call(hook);
    };
    made.dialogs = std::make_unique<an::ui::DialogOrchestrationCoordinator>(dialogDeps);

    an::ui::AppLifecycleCoordinator::Dependencies lifecycleDeps;
    lifecycleDeps.mainWindow = window;
    lifecycleDeps.globalSettingsPersistence = [&core]() { return core.globalSettingsStore(); };
    lifecycleDeps.imageViewControlManager = viewManager;
    lifecycleDeps.isTerminating = parts.terminating;
    lifecycleDeps.maxThreadsForBatchProcess = parts.batchThreads;
    lifecycleDeps.maxThreadsForPreviewProcess = parts.previewThreads;
    lifecycleDeps.initializePersistence = [call, hook = parts.readyFiles]() { call(hook); };
    lifecycleDeps.cleanTemporaryFiles = [&core]() { core.runtimeStorage().cleanTemporaryFiles(); };
    lifecycleDeps.applyTheme = [hook = parts.applyTheme](const QString& themeId) {
        if (hook)
        {
            hook(themeId);
        }
    };
    lifecycleDeps.loadIcons = [theme]() { theme->loadIcons(); };
    lifecycleDeps.setActionIcons = [call, hook = parts.setActionIcons]() { call(hook); };
    lifecycleDeps.refreshProxyStyleTokens = []() {
        if (auto* proxyStyle = an::ui::installedAnProxyStyle())
        {
            proxyStyle->refreshThemeTokens();
        }
    };
    lifecycleDeps.setEnableImageActions = [&core](const bool enable) {
        core.actionState().setEnableImageActions(enable);
    };
    lifecycleDeps.updateRecentFilesMenuEntries = [files]() { files->updateRecentFilesMenuEntries(); };
    // The layout starts locked when the person asked for it.
    lifecycleDeps.lockLayout = [call, hook = parts.lockLayout]() { call(hook); };
    lifecycleDeps.cancelBackgroundWork = [&core]() { core.extensions().cancelBackgroundWork(); };
    lifecycleDeps.notifyApplicationClose = [&core, call, hook = parts.keepProjectArrangement]() {
        // The application ends, and the person agreed to it: the open project keeps the workspaces as they are now,
        // before the views go.
        call(hook);
        core.eventBus().notifyApplicationClose();
    };
    lifecycleDeps.getNumOfOpenProcesses = [&core]() {
        return core.openProcesses().size() + core.extensions().activeSessionCount();
    };
    lifecycleDeps.closeOpenProcesses = [&core]() { core.extensions().stopSessions(); };
    // A run on its way is asked about by its task's name before the window closes, and stopped once that is agreed.
    lifecycleDeps.runningTasks = [&core]() { return an::ui::runningProcessNames(core.openProcesses().snapshot()); };
    lifecycleDeps.stopRunningTasks = [&core]() { an::ui::stopRunningProcesses(core.openProcesses().snapshot()); };
    lifecycleDeps.messageBoxYesNo = [&core](QWidget* parent, const QString& title, const QString& text, const bool warn,
                                            int* ret) {
        core.dialogService().messageBoxYesNo(parent, title, text, warn, ret);
    };
    lifecycleDeps.showWindowWhereItWas = [&core](QWidget& shown) { WindowGeometryStore(core).show(shown); };
    lifecycleDeps.keepWindowPlace = [&core](const QWidget& kept) { WindowGeometryStore(core).save(kept); };
    made.lifecycle = std::make_unique<an::ui::AppLifecycleCoordinator>(lifecycleDeps);
    return made;
}

} // namespace an::ui::shell

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The coordinators of Controls a shell's window composes - the theme, the files, the image operations, the mask
/// overlay, the dialogs and the application's lifecycle - wired over the core: what they need of the core is the core's
/// to give, and a window lends them only what is its own.

#include "AfterNightShellCoreExport.h"

#include <QString>

#include <functional>
#include <memory>

class QMainWindow;
class QMenu;
class QToolButton;

namespace KDDockWidgets::QtWidgets
{
class MainWindow;
} // namespace KDDockWidgets::QtWidgets

namespace an::ui
{
class AppLifecycleCoordinator;
class DialogOrchestrationCoordinator;
class FileManager;
class ImageOperationsCoordinator;
class MaskOverlayCoordinator;
class ThemeManager;
} // namespace an::ui

namespace an::ui::shell
{

class ApplicationCore;

/// What a shell's window lends the coordinators it composes: what is the window's own. Each pointer is the window's
/// and lives as long as the coordinators do; a hook left empty does nothing.
struct ShellWindowParts
{
    /// The main window: the parent of messages and dialogs, the window whose place is kept.
    QMainWindow* window = nullptr;

    /// Whether the dark look is in force, the window's state that the theme and the dialogs read and set.
    bool* darkMode = nullptr;

    /// Whether the application is ending.
    bool* terminating = nullptr;

    /// The threads the settings give batch and preview work.
    int* batchThreads = nullptr;
    int* previewThreads = nullptr;

    /// The menu the recent files are listed in.
    QMenu* recentFilesMenu = nullptr;

    /// The window's button that locks the layout, and its dock area the theme refreshes; each the window's own field.
    QToolButton** lockButton = nullptr;
    KDDockWidgets::QtWidgets::MainWindow** dockArea = nullptr;

    /// Whether the layout on screen is locked.
    std::function<bool()> isLayoutLocked;

    /// Sets the actions' icons, and the icons of the window's pages.
    std::function<void()> setActionIcons;

    /// Shows the place of the views.
    std::function<void()> showViews;

    /// Readies what the window reads of the stores, once they are open.
    std::function<void()> readyFiles;

    /// Puts a theme in force on the window.
    std::function<void(const QString& themeId)> applyTheme;

    /// Locks the layout, as a start does when the person asked for it.
    std::function<void()> lockLayout;

    /// Keeps the open project's arrangement as the application ends, before the views go.
    std::function<void()> keepProjectArrangement;

    /// The recent files changed, or were cleared: what shows them reads them again.
    std::function<void()> recentFilesChanged;
    std::function<void()> recentFilesCleared;

    /// Keeps the window's menu bar shown, or shows it on Alt alone.
    std::function<void(bool shown)> keepMenuBarShown;
};

/// The coordinators a window composes.
struct AFTERNIGHTSHELLCORE_API ShellCoordinators
{
    ShellCoordinators();
    ~ShellCoordinators();
    ShellCoordinators(ShellCoordinators&&) noexcept;
    ShellCoordinators& operator=(ShellCoordinators&&) noexcept;
    ShellCoordinators(const ShellCoordinators&) = delete;
    ShellCoordinators& operator=(const ShellCoordinators&) = delete;

    std::unique_ptr<an::ui::ThemeManager> theme;
    std::unique_ptr<an::ui::FileManager> files;
    std::unique_ptr<an::ui::ImageOperationsCoordinator> imageOperations;
    std::unique_ptr<an::ui::MaskOverlayCoordinator> maskOverlay;
    std::unique_ptr<an::ui::DialogOrchestrationCoordinator> dialogs;
    std::unique_ptr<an::ui::AppLifecycleCoordinator> lifecycle;
};

/// Makes the coordinators over the core, with what the window lends them. The dialogs and the lifecycle reach the
/// file manager and the theme made with them, so they go before those - as the order of the members has them go when
/// the window holds them in the same order.
[[nodiscard]] AFTERNIGHTSHELLCORE_API ShellCoordinators makeShellCoordinators(ApplicationCore& core,
                                                                              ShellWindowParts parts);

} // namespace an::ui::shell

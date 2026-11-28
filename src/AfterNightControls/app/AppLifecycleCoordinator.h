// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightControlsExport.h"

#include <cstddef>
#include <functional>
#include <memory>

#include <QPointer>
#include <QString>
#include <QStringList>
#include <QtGlobal>

class GlobalSettingsPersistence;
class ImageViewControlManager;
class QMainWindow;
class QMessageBox;
class QWidget;

namespace an::ui
{

inline constexpr int kMainWindowMinimumWidth = 1200;
inline constexpr int kMainWindowMinimumHeight = 720;

/// The object names of the message a close shows while it waits for the runs it asked to stop, and of the button that
/// gives the close up.
inline constexpr char kCloseWaitsForRunsName[] = "closeWaitsForRuns";
inline constexpr char kCloseWaitsForRunsKeepOpenName[] = "closeWaitsForRunsKeepOpen";

inline bool shouldPromptOnUnsavedChanges(const bool confirmCloseUnsaved, const bool hasPendingChanges)
{
    return confirmCloseUnsaved && hasPendingChanges;
}

inline bool shouldPromptOnOpenProcesses(const bool confirmCloseUnsaved, const bool hasPendingChanges,
                                        const size_t openProcessCount)
{
    return confirmCloseUnsaved && !hasPendingChanges && openProcessCount > 0;
}

inline int computeBatchThreadBudget(const unsigned int hardwareConcurrency)
{
    int threads = static_cast<int>(hardwareConcurrency);
    if (threads > 8)
    {
        threads -= 2;
    }
    else if (threads > 2)
    {
        --threads;
    }

    return threads;
}

inline int computePreviewThreadBudget(const unsigned int hardwareConcurrency)
{
    int threads = static_cast<int>(hardwareConcurrency);
    if (threads > 16)
    {
        threads -= 4;
    }
    else if (threads > 8)
    {
        threads -= 2;
    }
    else if (threads > 2)
    {
        --threads;
    }

    return threads;
}

class AFTERNIGHTCONTROLS_API AppLifecycleCoordinator
{
public:
    struct Dependencies
    {
        QMainWindow* mainWindow = nullptr;
        ImageViewControlManager* imageViewControlManager = nullptr;
        bool* isTerminating = nullptr;
        int* maxThreadsForBatchProcess = nullptr;
        int* maxThreadsForPreviewProcess = nullptr;
        std::function<GlobalSettingsPersistence*()> globalSettingsPersistence;

        std::function<void()> initializePersistence;
        std::function<void()> cleanTemporaryFiles;
        std::function<void(const QString&)> applyTheme;
        std::function<void()> loadIcons;
        std::function<void()> setActionIcons;
        std::function<void()> refreshProxyStyleTokens;
        std::function<void()> createAuxToolBars;
        std::function<void(bool)> setEnableImageActions;
        std::function<void()> updateRecentFilesMenuEntries;
        std::function<void()> initializeDockManager;
        std::function<void()> initializeMaximizedView;
        std::function<void()> lockLayout;
        std::function<void()> cancelBackgroundWork;
        std::function<void()> notifyApplicationClose;
        std::function<size_t()> getNumOfOpenProcesses;
        std::function<void()> closeOpenProcesses;
        /// The tasks whose run is on its way, by the names a person knows them by; none while nothing runs.
        std::function<QStringList()> runningTasks;
        /// Asks every run on its way to stop and waits for none.
        std::function<void()> stopRunningTasks;
        std::function<void(QWidget*, const QString&, const QString&, bool, int*)> messageBoxYesNo;
        /// Shows the window where it was, or maximized: the shell core's WindowGeometryStore.
        std::function<void(QWidget&)> showWindowWhereItWas;
        /// Keeps where the window is for the next run: the shell core's WindowGeometryStore.
        std::function<void(const QWidget&)> keepWindowPlace;
    };

    explicit AppLifecycleCoordinator(const Dependencies& dependencies);

    void initialize() const;

    /// Asks what a close has to ask and, agreed to, does what goes before the window closes.
    ///
    /// A run on its way is asked about by its task's name, whatever the setting says of unsaved images: closing stops
    /// it. Agreed to, the runs are asked to stop and the close waits for them where the person sees it - a message
    /// over the application that lets nothing else be done and offers to keep the application open - and the main
    /// window is closed again once they have stopped, which asks nothing a second time. The window is never closed
    /// over a run: the application would then wait for the run's end out of sight, as a process that shows no window
    /// and lets no other start.
    ///
    /// @return whether the window closes now. False when the person declined, and while the close waits for runs.
    bool prepareForClose() const;

    void loadSettings() const;
    void showWithSavedGeometry() const;
    void saveWindowGeometry() const;

private:
    bool shouldCleanTempFilesOnExit() const;
    bool isCloseConfirmationEnabled() const;
    void closeWhenRunsHaveEnded(const QStringList& running) const;

    /// Where a close over runs stands, shared with the message that waits for them.
    struct CloseState
    {
        /// The close was agreed to and the runs it waited for have stopped: the close that follows asks nothing.
        bool agreed = false;
        /// The message shown while the close waits for the runs to stop; null otherwise.
        QPointer<QMessageBox> waiting;
    };

    Dependencies m_dependencies;
    std::shared_ptr<CloseState> m_close = std::make_shared<CloseState>();
};

} // namespace an::ui

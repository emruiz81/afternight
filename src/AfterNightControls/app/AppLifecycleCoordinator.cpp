// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "app/AppLifecycleCoordinator.h"

#include "app/MessageBoxes.h"
#include "controls/ImageViewControl.h"
#include "controls/ImageViewControlManager.h"
#include "controls/GlobalSettingsPersistence.h"
#include "controls/settings/SettingsDefaults.h"
#include "controls/settings/SettingsKeys.h"

#include <AfterNightPlatform/Logging.h>

#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>

#include <chrono>
#include <cstddef>
#include <thread>
#include <utility>

namespace an::ui
{

namespace
{

/// How often a close that waits for runs looks whether they have stopped.
constexpr std::chrono::milliseconds kRunsEndedPoll{40};

/// Names as a sentence lists them: "Crop", "Crop and Rotate", "Crop, Rotate and StarNet".
[[nodiscard]] QString listed(const QStringList& names)
{
    if (names.size() < 2)
    {
        return names.join(QString());
    }
    return names.mid(0, names.size() - 1).join(QStringLiteral(", ")) + QStringLiteral(" and ") + names.back();
}

} // namespace

AppLifecycleCoordinator::AppLifecycleCoordinator(const Dependencies& dependencies) : m_dependencies(dependencies) {}

void AppLifecycleCoordinator::initialize() const
{
    // The application was initialized before the window was made (the shell core's ApplicationCore::initialize): its
    // session is open, the interface's settings are in force and the temporary folders are being swept. What is left
    // is the window's.
    if (m_dependencies.initializePersistence)
    {
        m_dependencies.initializePersistence();
    }

    GlobalSettingsPersistence* globalSettings =
        m_dependencies.globalSettingsPersistence ? m_dependencies.globalSettingsPersistence() : nullptr;

    loadSettings();

    if (globalSettings && m_dependencies.applyTheme)
    {
        const QString theme =
            globalSettings->select(SettingsKeys::INTERFACE_THEME, QString(SettingsDefaults::INTERFACE_THEME));
        m_dependencies.applyTheme(theme);
    }
    else
    {
        if (m_dependencies.loadIcons)
        {
            m_dependencies.loadIcons();
        }
        if (m_dependencies.setActionIcons)
        {
            m_dependencies.setActionIcons();
        }
        if (m_dependencies.refreshProxyStyleTokens)
        {
            m_dependencies.refreshProxyStyleTokens();
        }
    }

    if (m_dependencies.createAuxToolBars)
    {
        m_dependencies.createAuxToolBars();
    }

    if (m_dependencies.setEnableImageActions)
    {
        m_dependencies.setEnableImageActions(false);
    }

    if (m_dependencies.updateRecentFilesMenuEntries)
    {
        m_dependencies.updateRecentFilesMenuEntries();
    }

    if (m_dependencies.initializeDockManager)
    {
        m_dependencies.initializeDockManager();
    }
    if (m_dependencies.initializeMaximizedView)
    {
        m_dependencies.initializeMaximizedView();
    }

    if (globalSettings && m_dependencies.lockLayout)
    {
        const QString lockLayoutStr =
            globalSettings->select(SettingsKeys::INTERFACE_LOCK_LAYOUT_BY_DEFAULT,
                                   SettingsDefaults::INTERFACE_LOCK_LAYOUT_BY_DEFAULT ? "1" : "0");
        if (lockLayoutStr == "1")
        {
            m_dependencies.lockLayout();
        }
    }
}

bool AppLifecycleCoordinator::prepareForClose() const
{
    GlobalSettingsPersistence* globalSettings =
        m_dependencies.globalSettingsPersistence ? m_dependencies.globalSettingsPersistence() : nullptr;

    if (!m_dependencies.imageViewControlManager)
    {
        if (m_dependencies.cancelBackgroundWork)
        {
            m_dependencies.cancelBackgroundWork();
        }
        return true;
    }

    if (!m_close->waiting.isNull())
    {
        // The close was agreed to and waits for the runs to stop: asked for again meanwhile, it still waits.
        LOG_INFO("Closing the application still waits for the runs that were asked to stop");
        return false;
    }
    const QStringList running = m_dependencies.runningTasks ? m_dependencies.runningTasks() : QStringList();
    // A close agreed to over runs that have since stopped asks nothing again: it was answered a moment ago, under a
    // message that let nothing else be done meanwhile.
    const bool agreed = std::exchange(m_close->agreed, false) && running.isEmpty();

    const bool confirmCloseUnsaved = isCloseConfirmationEnabled();
    const auto viewControls = m_dependencies.imageViewControlManager->getListOfImageViewControls();
    const size_t openProcessCount = m_dependencies.getNumOfOpenProcesses ? m_dependencies.getNumOfOpenProcesses() : 0;

    std::size_t unsavedImages = 0u;
    for (auto* vc : viewControls)
    {
        if (vc && vc->hasPendingChanges())
        {
            ++unsavedImages;
        }
    }
    const bool pendingChanges = unsavedImages > 0u;
    // What the close finds, and below whether it asked and what it was told: the log says how an application ended.
    LOG_INFO("Closing the application finds {} image(s) with changes not saved, {} process(es) open and {} run(s) on "
             "their way; it asks before closing over images and processes: {}",
             unsavedImages, openProcessCount, running.size(), confirmCloseUnsaved ? "yes" : "no");

    if (!agreed && !running.isEmpty())
    {
        // A run is asked about by its task's name whatever the setting says of unsaved images: closing stops it, and
        // a close over it that asked nothing would lose what it was doing.
        int ret = QMessageBox::No;
        if (m_dependencies.messageBoxYesNo)
        {
            const QString names = listed(running);
            m_dependencies.messageBoxYesNo(
                m_dependencies.mainWindow, QStringLiteral("Close AfterNight"),
                running.size() == 1
                    ? QStringLiteral("%1 is still running. Closing AfterNight stops it, and what it has not finished "
                                     "is lost.\n\nDo you want to stop it and close AfterNight?")
                          .arg(names)
                    : QStringLiteral("%1 are still running. Closing AfterNight stops them, and what they have not "
                                     "finished is lost.\n\nDo you want to stop them and close AfterNight?")
                          .arg(names),
                true, &ret);
        }
        LOG_INFO("Asked whether to stop {} and close, the answer was {}", listed(running).toStdString(),
                 ret == QMessageBox::No ? "No" : "Yes");
        if (ret == QMessageBox::No)
        {
            return false;
        }
    }

    if (agreed)
    {
        LOG_INFO("The runs the close waited for have stopped: it asks nothing again");
    }
    else if (shouldPromptOnUnsavedChanges(confirmCloseUnsaved, pendingChanges))
    {
        int ret = QMessageBox::No;
        if (m_dependencies.messageBoxYesNo)
        {
            m_dependencies.messageBoxYesNo(
                m_dependencies.mainWindow, QStringLiteral("Close AfterNight"),
                QStringLiteral(
                    "There are some loaded images with pending changes, if you close the application without saving "
                    "them all changes will be lost.\n\nAre you sure you want to close the application?"),
                true, &ret);
        }

        LOG_INFO("Asked whether to close over the images not saved, the answer was {}",
                 ret == QMessageBox::No ? "No" : "Yes");
        if (ret == QMessageBox::No)
        {
            return false;
        }
    }
    else if (running.isEmpty() && shouldPromptOnOpenProcesses(confirmCloseUnsaved, pendingChanges, openProcessCount))
    {
        int ret = QMessageBox::No;
        if (m_dependencies.messageBoxYesNo)
        {
            m_dependencies.messageBoxYesNo(
                m_dependencies.mainWindow, QStringLiteral("Close AfterNight"),
                QStringLiteral("There are some processes still open, if you close the application without saving them "
                               "all changes will be lost.\n\nAre you sure you want to close the application?"),
                true, &ret);
        }

        LOG_INFO("Asked whether to close over the processes open, the answer was {}",
                 ret == QMessageBox::No ? "No" : "Yes");
        if (ret == QMessageBox::No)
        {
            return false;
        }
    }

    if (!running.isEmpty())
    {
        // Every question is answered: the runs are asked to stop, and the window closes once they have. It is not
        // closed over them, which would leave the application waiting for their end out of sight.
        if (m_dependencies.stopRunningTasks)
        {
            m_dependencies.stopRunningTasks();
        }
        if (!m_dependencies.runningTasks().isEmpty())
        {
            closeWhenRunsHaveEnded(running);
            return false;
        }
    }

    if (m_dependencies.cancelBackgroundWork)
    {
        m_dependencies.cancelBackgroundWork();
    }

    if (globalSettings)
    {
        const QString rememberSizeStr = globalSettings->select(
            SettingsKeys::INTERFACE_REMEMBER_WINDOW_SIZE, SettingsDefaults::INTERFACE_REMEMBER_WINDOW_SIZE ? "1" : "0");
        if (rememberSizeStr == "1")
        {
            saveWindowGeometry();
        }
    }

    if (m_dependencies.isTerminating)
    {
        *m_dependencies.isTerminating = true;
    }

    if (m_dependencies.notifyApplicationClose)
    {
        m_dependencies.notifyApplicationClose();
    }

    // A question shows a box of its own whose loop runs the application's events: a view can have closed or landed
    // while it was up, so the views and the processes are taken as they are now, not as they were before it.
    const size_t processesOpenNow =
        m_dependencies.getNumOfOpenProcesses ? m_dependencies.getNumOfOpenProcesses() : openProcessCount;
    if (processesOpenNow > 0 && m_dependencies.closeOpenProcesses)
    {
        m_dependencies.closeOpenProcesses();
    }

    for (auto* vc : m_dependencies.imageViewControlManager->getListOfImageViewControls())
    {
        if (vc)
        {
            vc->deepClose();
        }
    }

    if (shouldCleanTempFilesOnExit() && m_dependencies.cleanTemporaryFiles)
    {
        m_dependencies.cleanTemporaryFiles();
    }

    return true;
}

void AppLifecycleCoordinator::closeWhenRunsHaveEnded(const QStringList& running) const
{
    QMainWindow* const window = m_dependencies.mainWindow;
    // Over the whole application, so nothing is edited or started under a close that was agreed to; shown, never run
    // as a loop of its own.
    auto* const box = new QMessageBox(window);
    box->setObjectName(QString::fromLatin1(kCloseWaitsForRunsName));
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::ApplicationModal);
    box->setIcon(QMessageBox::Information);
    box->setWindowTitle(QStringLiteral("Close AfterNight"));
    const bool one = running.size() == 1;
    box->setText((one ? QStringLiteral("%1 is stopping.") : QStringLiteral("%1 are stopping.")).arg(listed(running)));
    box->setInformativeText(one ? QStringLiteral("AfterNight closes as soon as it has stopped.")
                                : QStringLiteral("AfterNight closes as soon as they have stopped."));
    box->setStandardButtons(QMessageBox::NoButton);
    QPushButton* const keep = box->addButton(QStringLiteral("Keep AfterNight Open"), QMessageBox::RejectRole);
    keep->setObjectName(QString::fromLatin1(kCloseWaitsForRunsKeepOpenName));
    applyModernMessageBoxButtonRoles(*box);

    const std::shared_ptr<CloseState> state = m_close;
    QObject::connect(box, &QDialog::finished, box, [state]() {
        if (!state->agreed)
        {
            LOG_INFO("The close that waited for runs to stop was given up: the application stays open");
        }
    });
    auto* const watch = new QTimer(box);
    watch->setInterval(kRunsEndedPoll);
    QObject::connect(
        watch, &QTimer::timeout, box,
        [state, watch, box, guard = QPointer<QMainWindow>(window), runningTasks = m_dependencies.runningTasks]() {
            if (runningTasks && !runningTasks().isEmpty())
            {
                return;
            }
            watch->stop();
            state->agreed = true;
            state->waiting.clear();
            box->close();
            if (!guard.isNull())
            {
                LOG_INFO("The runs the close waited for have stopped: the main window closes");
                guard->close();
            }
        });
    m_close->waiting = box;
    box->show();
    watch->start();
}

void AppLifecycleCoordinator::loadSettings() const
{
    const unsigned int hardwareConcurrency = std::thread::hardware_concurrency();

    if (m_dependencies.maxThreadsForBatchProcess)
    {
        *m_dependencies.maxThreadsForBatchProcess = computeBatchThreadBudget(hardwareConcurrency);
    }

    if (m_dependencies.maxThreadsForPreviewProcess)
    {
        *m_dependencies.maxThreadsForPreviewProcess = computePreviewThreadBudget(hardwareConcurrency);
    }
}

void AppLifecycleCoordinator::showWithSavedGeometry() const
{
    if (!m_dependencies.mainWindow)
    {
        return;
    }

    // Where the window was is the shell core's WindowGeometryStore: at its place when that place is on a screen there
    // is now, maximized otherwise.
    if (m_dependencies.showWindowWhereItWas)
    {
        m_dependencies.showWindowWhereItWas(*m_dependencies.mainWindow);
    }
    else
    {
        m_dependencies.mainWindow->showMaximized();
    }

    GlobalSettingsPersistence* globalSettings =
        m_dependencies.globalSettingsPersistence ? m_dependencies.globalSettingsPersistence() : nullptr;
    if (!globalSettings || !m_dependencies.applyTheme)
    {
        return;
    }

    const QString persistedTheme =
        globalSettings->select(SettingsKeys::INTERFACE_THEME, QString(SettingsDefaults::INTERFACE_THEME));
    const auto reapplyTheme = [applyTheme = m_dependencies.applyTheme, persistedTheme]() {
        applyTheme(persistedTheme);
    };

    // Apply once after entering the event loop so widgets created during
    // startup pick up the persisted theme without a later visible reapply.
    QTimer::singleShot(0, m_dependencies.mainWindow, reapplyTheme);
}

void AppLifecycleCoordinator::saveWindowGeometry() const
{
    if (m_dependencies.mainWindow && m_dependencies.keepWindowPlace)
    {
        m_dependencies.keepWindowPlace(*m_dependencies.mainWindow);
    }
}

bool AppLifecycleCoordinator::shouldCleanTempFilesOnExit() const
{
    GlobalSettingsPersistence* globalSettings =
        m_dependencies.globalSettingsPersistence ? m_dependencies.globalSettingsPersistence() : nullptr;

    if (!globalSettings)
    {
        return false;
    }

    const QString clearTempStr = globalSettings->select(SettingsKeys::GENERAL_CLEAR_TEMP_ON_EXIT, "1");
    return clearTempStr == "1";
}

bool AppLifecycleCoordinator::isCloseConfirmationEnabled() const
{
    GlobalSettingsPersistence* globalSettings =
        m_dependencies.globalSettingsPersistence ? m_dependencies.globalSettingsPersistence() : nullptr;

    if (!globalSettings)
    {
        return true;
    }

    const QString confirmStr = globalSettings->select(SettingsKeys::GENERAL_CONFIRM_CLOSE_UNSAVED, "1");
    return confirmStr == "1";
}

} // namespace an::ui

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// One AfterNight at a time for an account. A start that finds one running hands it the files it names on its command
/// line, asks it to come forward and ends; the one running brings its windows forward and opens them. The one running
/// reads what a start says as it arrives - its GUI thread never waits for a start - and lets go a start that says
/// nothing. Once its event loop has ended it answers no start, so one made while it drains its work runs as an
/// application of its own instead of asking one that is going.

#pragma once

#include <QLocalServer>
#include <QString>
#include <QStringList>

#include <functional>

namespace an::ui
{

/// The name the running application answers under.
[[nodiscard]] QString instanceServerName();

/// The files a start names on its command line: each argument after the program's that is no option and names a file
/// there is, made absolute against `workingFolder` - the folder the start was made in, which the running application's
/// is not. An option's value that names no file is left out with the others.
[[nodiscard]] QStringList filesNamedOnCommandLine(const QStringList& arguments, const QString& workingFolder);

/// Hands the application running under `serverName` the files a start names and asks it to come forward; whether one
/// answered. It waits a moment for the one running: the start that asks has no window yet.
[[nodiscard]] bool handToRunningInstance(const QString& serverName, const QStringList& files);

/// What the application running answers a start with.
class InstanceServer final
{
public:
    /// What a start asks of the application: the window's.
    struct Hooks
    {
        /// Brings the application's windows forward.
        std::function<void()> raise;

        /// Opens the files a start named; called only when it named some.
        std::function<void(const QStringList& files)> openFiles;
    };

    explicit InstanceServer(Hooks hooks);
    ~InstanceServer();

    InstanceServer(const InstanceServer&) = delete;
    InstanceServer& operator=(const InstanceServer&) = delete;

    /// Answers starts under `serverName` from now on, taking the name over from an application that ended without
    /// giving it back; whether it does.
    bool listen(const QString& serverName);

    /// Answers no start from now on: one made then runs as an application of its own.
    void close();

    [[nodiscard]] bool isListening() const;

private:
    void takeConnections();

    QLocalServer m_server;
    Hooks m_hooks;
};

} // namespace an::ui

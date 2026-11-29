// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// One AfterNight at a time: a start hands the one running the files it names, and that one comes forward and opens
/// them; it reads a start without waiting on the GUI thread, lets go a start that says nothing, and answers no start
/// once it was closed. Each case answers under a name of its own, never the application's.

#include "app/SingleInstance.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QLocalSocket>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QUuid>

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <future>

namespace
{

/// A name no other run answers under.
[[nodiscard]] QString caseServerName()
{
    return QStringLiteral("AfterNight-SingleInstanceTest-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
}

/// Runs the GUI thread's events until `done` holds, for at most `ms`; whether it held.
template <typename Done> [[nodiscard]] bool pumpUntil(Done done, const int ms = 3000)
{
    QElapsedTimer waited;
    waited.start();
    while (!done())
    {
        if (waited.elapsed() > ms)
        {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

/// What a running application was asked.
struct Asked
{
    int raised = 0;
    QList<QStringList> opened;
};

[[nodiscard]] an::ui::InstanceServer::Hooks recording(Asked& asked)
{
    return {.raise = [&asked]() { ++asked.raised; },
            .openFiles = [&asked](const QStringList& files) { asked.opened.append(files); }};
}

/// Hands the one running under `name` the files on another thread, as another start does, while the GUI thread runs
/// the running one's events.
[[nodiscard]] std::future<bool> startElsewhere(const QString& name, const QStringList& files)
{
    return std::async(std::launch::async, [name, files]() { return an::ui::handToRunningInstance(name, files); });
}

} // namespace

// A start hands the one running the files it names: the one running comes forward and opens them, in order.
TEST(SingleInstance, AStartHandsTheRunningOneItsFilesAndBringsItForward)
{
    Asked asked;
    an::ui::InstanceServer server(recording(asked));
    const QString name = caseServerName();
    ASSERT_TRUE(server.listen(name));

    const QStringList files = {QStringLiteral("C:/Night/M42 Light.fits"),
                               QStringLiteral("D:/\u00e9toiles/NGC7000.xisf")};
    std::future<bool> handed = startElsewhere(name, files);
    ASSERT_TRUE(pumpUntil([&asked]() { return asked.raised > 0; })) << "the one running was not asked";
    EXPECT_TRUE(handed.get());
    EXPECT_EQ(asked.raised, 1);
    ASSERT_EQ(asked.opened.size(), 1);
    EXPECT_EQ(asked.opened.front(), files);

    // A start that names no file only brings it forward.
    std::future<bool> again = startElsewhere(name, {});
    ASSERT_TRUE(pumpUntil([&asked]() { return asked.raised > 1; }));
    EXPECT_TRUE(again.get());
    EXPECT_EQ(asked.opened.size(), 1) << "a start that named no file asked for one to be opened";
}

// The one running never waits for a start on its GUI thread: a start that connects and says nothing holds up no event,
// another start is answered meanwhile, and the silent one is let go.
TEST(SingleInstance, AStartThatSaysNothingHoldsUpNothing)
{
    Asked asked;
    an::ui::InstanceServer server(recording(asked));
    const QString name = caseServerName();
    ASSERT_TRUE(server.listen(name));

    QLocalSocket silent;
    silent.connectToServer(name);
    ASSERT_TRUE(silent.waitForConnected(1000));

    // The GUI thread's longest gap between two ticks while the silent start is taken.
    QElapsedTimer sinceTick;
    sinceTick.start();
    qint64 longestGap = 0;
    QTimer tick;
    QObject::connect(&tick, &QTimer::timeout,
                     [&sinceTick, &longestGap]() { longestGap = (std::max)(longestGap, sinceTick.restart()); });
    tick.start(5);
    QElapsedTimer pumped;
    pumped.start();
    while (pumped.elapsed() < 300)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    EXPECT_LT(longestGap, 80) << "the GUI thread waited for a start that said nothing";

    std::future<bool> other = startElsewhere(name, {QStringLiteral("C:/Night/other.fits")});
    EXPECT_TRUE(pumpUntil([&asked]() { return asked.opened.size() == 1; })) << "another start was not answered";
    EXPECT_TRUE(other.get());
    tick.stop();

    EXPECT_TRUE(pumpUntil([&silent]() { return silent.state() == QLocalSocket::UnconnectedState; }, 5000))
        << "the silent start was not let go";
}

// Once closed - its event loop has ended and it drains its work - the one running answers no start, which then runs
// as an application of its own.
TEST(SingleInstance, OnceClosedItAnswersNoStart)
{
    Asked asked;
    an::ui::InstanceServer server(recording(asked));
    const QString name = caseServerName();
    ASSERT_TRUE(server.listen(name));
    server.close();
    EXPECT_FALSE(server.isListening());

    std::future<bool> handed = startElsewhere(name, {QStringLiteral("C:/Night/late.fits")});
    for (int round = 0; round < 20; ++round)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    EXPECT_FALSE(handed.get()) << "a start asked an application that was going";
    EXPECT_EQ(asked.raised, 0);
}

// A start names the files on its command line that are there, made absolute against the folder it was made in: the
// program, options and their values that name no file are left out.
TEST(SingleInstance, AStartNamesTheFilesOnItsCommandLine)
{
    QTemporaryDir folder;
    ASSERT_TRUE(folder.isValid());
    for (const char* name : {"light.fits", "dark one.xisf"})
    {
        QFile file(QDir(folder.path()).filePath(QString::fromLatin1(name)));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly));
        file.write("x");
    }
    const QString absolute = QDir::cleanPath(QDir(folder.path()).filePath(QStringLiteral("dark one.xisf")));
    const QStringList arguments = {QStringLiteral("AfterNight.exe"),
                                   QStringLiteral("--shell=observatory"),
                                   QStringLiteral("-platform"),
                                   QStringLiteral("offscreen"),
                                   QStringLiteral("light.fits"),
                                   QStringLiteral("missing.fits"),
                                   absolute};
    EXPECT_EQ(an::ui::filesNamedOnCommandLine(arguments, folder.path()),
              (QStringList{QDir::cleanPath(QDir(folder.path()).filePath(QStringLiteral("light.fits"))), absolute}));
    EXPECT_TRUE(an::ui::filesNamedOnCommandLine({QStringLiteral("AfterNight.exe")}, folder.path()).isEmpty());
}

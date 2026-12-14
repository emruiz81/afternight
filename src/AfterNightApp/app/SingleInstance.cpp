// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "app/SingleInstance.h"

#include <AfterNightPlatform/Logging.h>

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>

#include <memory>
#include <utility>

namespace an::ui
{

namespace
{

constexpr char kServerName[] = "__AfterNightAppServer__";

/// How long a start is given to say what it asks before it is let go.
constexpr int kSilentStartMs = 2000;

/// How long a start waits for the one running to take what it says.
constexpr int kHandOverMs = 1000;

/// The most a start may say: a long list of files, and no more.
constexpr qint64 kMostSaid = 1 << 20;

/// What a start says: that the application comes forward, and the files it opens, as one line.
[[nodiscard]] QByteArray startMessage(const QStringList& files)
{
    QJsonObject message;
    message.insert(QStringLiteral("raise"), true);
    message.insert(QStringLiteral("files"), QJsonArray::fromStringList(files));
    return QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
}

/// The files a start's line names; whether it was a start's line at all.
[[nodiscard]] bool readStartMessage(const QByteArray& line, QStringList& files)
{
    const QJsonDocument document = QJsonDocument::fromJson(line.trimmed());
    if (!document.isObject())
    {
        return false;
    }
    for (const QJsonValue& file : document.object().value(QStringLiteral("files")).toArray())
    {
        if (file.isString() && !file.toString().isEmpty())
        {
            files.append(file.toString());
        }
    }
    return true;
}

} // namespace

QString instanceServerName()
{
    return QString::fromLatin1(kServerName);
}

QStringList filesNamedOnCommandLine(const QStringList& arguments, const QString& workingFolder)
{
    QStringList files;
    const QDir folder(workingFolder);
    for (qsizetype index = 1; index < arguments.size(); ++index)
    {
        const QString& argument = arguments[index];
        if (argument.isEmpty() || argument.startsWith(QLatin1Char('-')))
        {
            continue;
        }
        const QFileInfo named(folder.absoluteFilePath(argument));
        if (named.isFile())
        {
            files.append(QDir::cleanPath(named.absoluteFilePath()));
        }
    }
    return files;
}

bool handToRunningInstance(const QString& serverName, const QStringList& files)
{
    QLocalSocket socket;
    socket.connectToServer(serverName);
    if (!socket.waitForConnected(100))
    {
        return false;
    }
    socket.write(startMessage(files));
    socket.flush();
    (void)socket.waitForBytesWritten(kHandOverMs);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
    {
        (void)socket.waitForDisconnected(kHandOverMs);
    }
    return true;
}

InstanceServer::InstanceServer(Hooks hooks) : m_hooks(std::move(hooks))
{
    QObject::connect(&m_server, &QLocalServer::newConnection, &m_server, [this]() { takeConnections(); });
}

InstanceServer::~InstanceServer()
{
    close();
}

bool InstanceServer::listen(const QString& serverName)
{
    // A name an application that crashed left behind is taken over.
    QLocalServer::removeServer(serverName);
    if (!m_server.listen(serverName))
    {
        LOG_WARNING("AfterNight does not answer other starts: {}", m_server.errorString().toStdString());
        return false;
    }
    return true;
}

void InstanceServer::close()
{
    if (m_server.isListening())
    {
        m_server.close();
        LOG_INFO("AfterNight answers no other start from now on");
    }
}

bool InstanceServer::isListening() const
{
    return m_server.isListening();
}

void InstanceServer::takeConnections()
{
    while (QLocalSocket* const client = m_server.nextPendingConnection())
    {
        // What a start says is read as it arrives: nothing here waits for it. A start that says nothing in time, or
        // more than a start says, is let go; the socket is the server's child, so it goes with the server at the
        // latest.
        auto answered = std::make_shared<bool>(false);
        auto* const silence = new QTimer(client);
        silence->setSingleShot(true);
        const auto answer = [this, client, silence, answered](const bool ending) {
            if (*answered)
            {
                return;
            }
            if (!client->canReadLine() && !ending)
            {
                if (client->bytesAvailable() > kMostSaid)
                {
                    *answered = true;
                    silence->stop();
                    LOG_WARNING("A start of AfterNight said more than a start says: it is let go");
                    client->abort();
                }
                return;
            }
            *answered = true;
            silence->stop();
            const QByteArray line = client->canReadLine() ? client->readLine(kMostSaid) : client->readAll();
            QStringList files;
            if (!readStartMessage(line, files))
            {
                LOG_WARNING("A start of AfterNight said something it does not ask: it is let go");
                client->disconnectFromServer();
                return;
            }
            LOG_INFO("Another start of AfterNight asked this one to come forward and open {} file(s)", files.size());
            if (m_hooks.raise)
            {
                m_hooks.raise();
            }
            if (!files.isEmpty() && m_hooks.openFiles)
            {
                m_hooks.openFiles(files);
            }
            client->disconnectFromServer();
        };
        QObject::connect(client, &QLocalSocket::readyRead, client, [answer]() { answer(false); });
        QObject::connect(client, &QLocalSocket::disconnected, client, [answer, client]() {
            if (client->bytesAvailable() > 0)
            {
                answer(true);
            }
            client->deleteLater();
        });
        QObject::connect(silence, &QTimer::timeout, client, [client, answered]() {
            if (!*answered)
            {
                *answered = true;
                LOG_INFO("A start of AfterNight said nothing in time: it is let go");
                client->abort();
            }
        });
        silence->start(kSilentStartMs);
        // What arrived with the connection is answered now.
        if (client->bytesAvailable() > 0)
        {
            answer(false);
        }
    }
}

} // namespace an::ui

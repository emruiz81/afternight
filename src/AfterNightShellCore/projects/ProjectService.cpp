// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "projects/ProjectService.h"

#include "controls/IAppContext.h"
#include "controls/ImageHistoryIndex.h"
#include "controls/settings/ProjectSettings.h"
#include "controls/settings/SettingsKeys.h"
#include "processes/ImageIntegration/ImageIntegrationConstants.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QMetaObject>
#include <QPointer>
#include <QSet>
#include <QStorageInfo>
#include <QThread>
#include <QHash>
#include <QThreadPool>
#include <QUuid>

#include <algorithm>
#include <filesystem>
#include <map>
#include <system_error>

namespace an::ui::shell
{

namespace
{

constexpr char kContext[] = "an::ui::shell::ProjectService";

[[nodiscard]] QString translated(const char* text)
{
    return QCoreApplication::translate(kContext, text);
}

/// A path as the service compares and records it: absolute separators forward, no `.` or `..` left in it.
[[nodiscard]] QString cleaned(const QString& path)
{
    return path.trimmed().isEmpty() ? QString() : QDir::cleanPath(QDir::fromNativeSeparators(path.trimmed()));
}

/// Whether two paths name one place, as the host's file systems tell names apart.
[[nodiscard]] bool samePath(const QString& left, const QString& right)
{
#ifdef Q_OS_WIN
    return left.compare(right, Qt::CaseInsensitive) == 0;
#else
    return left == right;
#endif
}

/// Whether two folders are one place: their spellings, or - for folders that are there - the file system's own identity
/// of what each leads to, through a link, a junction or a short name.
[[nodiscard]] bool samePlace(const QString& left, const QString& right)
{
    if (samePath(left, right))
    {
        return true;
    }
    if (left.isEmpty() || right.isEmpty())
    {
        return false;
    }
    std::error_code failed;
    const bool one = std::filesystem::equivalent(std::filesystem::path(left.toStdU16String()),
                                                 std::filesystem::path(right.toStdU16String()), failed);
    return !failed && one;
}

/// Whether a clean path lies below a folder: in it, at any depth.
[[nodiscard]] bool isBelow(const QString& folder, const QString& path)
{
    const QString base = QDir::cleanPath(folder);
    if (base.isEmpty() || path.size() <= base.size() + 1 || path[base.size()] != QLatin1Char('/'))
    {
        return false;
    }
#ifdef Q_OS_WIN
    return path.startsWith(base, Qt::CaseInsensitive);
#else
    return path.startsWith(base);
#endif
}

/// Where the file of an image is now, asking `isFile` of each place. An image that lies in the project's folder is the
/// project's own and travels with it: its path from the folder comes first. A project that was copied, or renamed
/// with its old name given to another folder, would otherwise open the other folder's files - a file is still where
/// the record says - and write its records to them. An image outside the folder is referenced where it is, and found
/// from the folder only once it is not there. Empty when no place holds a file.
template <typename IsFile>
[[nodiscard]] QString placeOf(const QString& folder, const ProjectImage& image, const IsFile& isFile)
{
    const QString moved =
        image.relativePath.isEmpty() ? QString() : QDir::cleanPath(QDir(folder).filePath(image.relativePath));
    if (!moved.isEmpty() && isBelow(folder, moved))
    {
        if (isFile(moved))
        {
            // A record that already states this place keeps the letter case the host's file system took it in.
            return samePath(moved, image.path) ? image.path : moved;
        }
        return isFile(image.path) ? image.path : QString();
    }
    if (isFile(image.path))
    {
        return image.path;
    }
    return !moved.isEmpty() && isFile(moved) ? moved : QString();
}

/// Makes the record of every image that lies in a project's folder state where its file is now. Such an image is the
/// project's own and travels with it: in a project that was copied, or renamed with its old name given to another
/// folder, a file is still where the record says, and it is another project's. What lists the images, and what tells
/// whether an opened file is one of them, reads the record, so the record follows as the project opens. No file is
/// asked about while a record already states this place: a project that was not moved costs nothing.
void followHeldImages(const QString& folder, ProjectDocument& document)
{
    for (ProjectImage& image : document.images)
    {
        if (image.relativePath.isEmpty())
        {
            continue;
        }
        const QString held = QDir::cleanPath(QDir(folder).filePath(image.relativePath));
        if (!samePath(held, image.path) && isBelow(folder, held) && QFileInfo(held).isFile())
        {
            image.path = held;
        }
    }
}

[[nodiscard]] QString native(const QString& path)
{
    return QDir::toNativeSeparators(path);
}

[[nodiscard]] QString documentPathOf(const QString& folder)
{
    return QDir(folder).filePath(QString::fromLatin1(kProjectFileName));
}

[[nodiscard]] QString lockPathOf(const QString& folder)
{
    return QDir(folder).filePath(QString::fromLatin1(kProjectLockFileName));
}

/// A new id: a UUID, which a folder can be named by.
[[nodiscard]] QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

/// Takes the views of an image out of a document: the ones its workspaces list, and the ones that floated.
void forgetViewsOf(ProjectDocument& document, const QString& imageId)
{
    const auto shows = [&imageId](const ProjectWorkspaceView& view) { return view.image == imageId; };
    for (ProjectWorkspace& workspace : document.workspaces)
    {
        workspace.views.erase(std::remove_if(workspace.views.begin(), workspace.views.end(), shows),
                              workspace.views.end());
    }
    document.floatingViews.erase(std::remove_if(document.floatingViews.begin(), document.floatingViews.end(), shows),
                                 document.floatingViews.end());
}

[[nodiscard]] ProjectOutcome refusedOutcome(const ProjectRefusal refusal, const QString& folder, const QString& why)
{
    ProjectOutcome outcome;
    outcome.refusal = refusal;
    outcome.folder = folder;
    outcome.why = why;
    return outcome;
}

/// The projects used last as the settings hold them: a JSON array of each one's folder and name.
[[nodiscard]] std::vector<RecentProject> recentsFromText(const QString& text)
{
    std::vector<RecentProject> recents;
    const QJsonDocument stored = QJsonDocument::fromJson(text.toUtf8());
    if (!stored.isArray())
    {
        return recents;
    }
    for (const QJsonValue& entry : stored.array())
    {
        const QJsonObject object = entry.toObject();
        const QString folder = cleaned(object.value(QLatin1String("folder")).toString());
        const bool listed = std::any_of(recents.begin(), recents.end(), [&folder](const RecentProject& recent) {
            return samePlace(recent.folder, folder);
        });
        if (folder.isEmpty() || listed)
        {
            continue;
        }
        QString name = object.value(QLatin1String("name")).toString();
        if (name.trimmed().isEmpty())
        {
            name = QFileInfo(folder).fileName();
        }
        recents.push_back(RecentProject{folder, name});
        if (recents.size() == ProjectService::kRecentLimit)
        {
            break;
        }
    }
    return recents;
}

[[nodiscard]] QString recentsText(const std::vector<RecentProject>& recents)
{
    QJsonArray stored;
    for (const RecentProject& recent : recents)
    {
        stored.append(QJsonObject{{QStringLiteral("folder"), recent.folder}, {QStringLiteral("name"), recent.name}});
    }
    return QString::fromUtf8(QJsonDocument(stored).toJson(QJsonDocument::Compact));
}

/// The bytes of everything below a directory.
[[nodiscard]] std::uint64_t bytesBelow(const QString& directory)
{
    std::uint64_t bytes = 0;
    QDirIterator entries(directory, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (entries.hasNext())
    {
        entries.next();
        bytes += static_cast<std::uint64_t>(entries.fileInfo().size());
    }
    return bytes;
}

/// Whether a folder's name is one a run keeps intermediate frames in.
[[nodiscard]] bool isIntermediateFrameFolder(const QString& name)
{
    return std::any_of(ImageIntegration::Config::kIntermediateFrameFolders.begin(),
                       ImageIntegration::Config::kIntermediateFrameFolders.end(),
                       [&name](const char* frames) { return name == QLatin1String(frames); });
}

/// What a project's own folder holds that is the project's and no job's: its document, its lock, its notes and its
/// folders. The integration folder is the jobs', and is gone through by itself.
[[nodiscard]] bool isProjectsOwnEntry(const QString& name)
{
    for (const char* own : {kProjectFileName, kProjectLockFileName, kProjectNotesFileName, kProjectHistoryFolder,
                            kProjectWorkspacesFolder, kProjectThumbnailsFolder, kProjectIntegrationFolder})
    {
        if (samePath(name, QString::fromLatin1(own)))
        {
            return true;
        }
    }
    return false;
}

/// Whether a folder of a project's history folder is the archive of a job's run, and no image's undo history: a job
/// whose output folder the project was made of keeps its runs' archives there, each with its manifest.
[[nodiscard]] bool isRunArchive(const QString& directory)
{
    return QFileInfo::exists(QDir(directory).filePath(QStringLiteral("workflow_manifest.json")));
}

/// Goes through a jobs' folder: the folders of intermediate frames - at any depth, and not gone into - and the bytes
/// of everything else. For a worker: it reads the folder.
void measureIntegration(const QString& folder, std::uint64_t& kept, QStringList& intermediateFolders)
{
    const QDir directory(folder);
    for (const QFileInfo& entry :
         directory.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
    {
        if (entry.isDir() && !entry.isSymLink())
        {
            if (isIntermediateFrameFolder(entry.fileName()))
            {
                intermediateFolders.append(entry.absoluteFilePath());
            }
            else
            {
                measureIntegration(entry.absoluteFilePath(), kept, intermediateFolders);
            }
        }
        else if (entry.isFile())
        {
            kept += static_cast<std::uint64_t>(entry.size());
        }
    }
}

/// What a project's jobs keep on disk: the folders of intermediate frames, and the bytes of the rest. The jobs'
/// folder is the project's integration folder; a project made of a job's output folder also holds that job's files in
/// its own folder - everything there that is not the project's own - and its runs' archives in its history folder.
struct JobsOnDisk
{
    std::uint64_t keptBytes = 0;
    QStringList intermediateFolders;
};

[[nodiscard]] JobsOnDisk measureJobs(const QString& folder, const ProjectOrigin origin)
{
    JobsOnDisk jobs;
    const QDir project(folder);
    measureIntegration(project.filePath(QString::fromLatin1(kProjectIntegrationFolder)), jobs.keptBytes,
                       jobs.intermediateFolders);
    if (origin != ProjectOrigin::IntegrationJob)
    {
        return jobs;
    }
    for (const QFileInfo& entry :
         project.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
    {
        if (isProjectsOwnEntry(entry.fileName()))
        {
            continue;
        }
        if (entry.isDir() && !entry.isSymLink())
        {
            if (isIntermediateFrameFolder(entry.fileName()))
            {
                jobs.intermediateFolders.append(entry.absoluteFilePath());
            }
            else
            {
                measureIntegration(entry.absoluteFilePath(), jobs.keptBytes, jobs.intermediateFolders);
            }
        }
        else if (entry.isFile())
        {
            jobs.keptBytes += static_cast<std::uint64_t>(entry.size());
        }
    }
    const QDir histories(project.filePath(QString::fromLatin1(kProjectHistoryFolder)));
    for (const QString& name : histories.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (isRunArchive(histories.filePath(name)))
        {
            jobs.keptBytes += bytesBelow(histories.filePath(name));
        }
    }
    return jobs;
}

/// Removes the folders of intermediate frames of a project's jobs; the bytes of the files it removed. For a worker.
[[nodiscard]] std::uint64_t removeIntermediateFrames(const QString& folder, const ProjectOrigin origin)
{
    std::uint64_t freed = 0;
    for (const QString& frames : measureJobs(folder, origin).intermediateFolders)
    {
        QDirIterator files(frames, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext())
        {
            files.next();
            const std::uint64_t bytes = static_cast<std::uint64_t>(files.fileInfo().size());
            if (QFile::remove(files.filePath()))
            {
                freed += bytes;
            }
        }
        // The folders go once they are empty; one that still holds a file that could not be removed stays.
        QStringList folders{frames};
        QDirIterator below(frames, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (below.hasNext())
        {
            folders.append(below.next());
        }
        std::sort(folders.begin(), folders.end(),
                  [](const QString& left, const QString& right) { return left.size() > right.size(); });
        for (const QString& emptied : folders)
        {
            (void)QDir().rmdir(emptied);
        }
    }
    return freed;
}

/// Removes history folders of a project by their names; the bytes of the files it removed. A run's archive of a job
/// that writes to the project's own folder is the job's and stays. For a worker.
///
/// Each folder is claimed first, as a compaction claims one: a history whose view has just closed is finishing its
/// writes there - its index lands on a worker a moment later - and the removal waits for them, so nothing the history
/// wrote last is left behind; a folder a view's history keeps is not removed.
[[nodiscard]] std::uint64_t removeHistoryFolders(const QString& folder, const QStringList& names,
                                                 const ProjectOrigin origin)
{
    std::uint64_t freed = 0;
    const QDir histories(QDir(folder).filePath(QString::fromLatin1(kProjectHistoryFolder)));
    for (const QString& name : names)
    {
        const QString history = histories.filePath(name);
        if (!QFileInfo(history).isDir() || (origin == ProjectOrigin::IntegrationJob && isRunArchive(history)))
        {
            continue;
        }
        bool kept = false;
        const std::shared_ptr<void> claim =
            an::ui::history::detail::claimHistoryHome(history, an::ui::history::detail::HomeUse::Worker, {}, kept);
        if (!claim)
        {
            continue;
        }
        QDirIterator files(history, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext())
        {
            files.next();
            const std::uint64_t bytes = static_cast<std::uint64_t>(files.fileInfo().size());
            if (QFile::remove(files.filePath()))
            {
                freed += bytes;
            }
        }
        // The folder goes once it is empty; one that still holds a file that could not be removed stays.
        QStringList folders{history};
        QDirIterator below(history, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (below.hasNext())
        {
            folders.append(below.next());
        }
        std::sort(folders.begin(), folders.end(),
                  [](const QString& left, const QString& right) { return left.size() > right.size(); });
        for (const QString& emptied : folders)
        {
            (void)QDir().rmdir(emptied);
        }
    }
    return freed;
}

[[nodiscard]] ProjectStorageReport measureStorage(const QString& folder, const std::vector<ProjectImage>& images,
                                                  const ProjectOrigin origin)
{
    ProjectStorageReport report;
    report.folder = folder;
    QCoreApplication* const application = QCoreApplication::instance();
    report.measuredOnGuiThread = application != nullptr && QThread::currentThread() == application->thread();
    if (folder.isEmpty())
    {
        return report;
    }
    const QDir project(folder);
    const QDir histories(project.filePath(QString::fromLatin1(kProjectHistoryFolder)));
    QSet<QString> named;
    for (const ProjectImage& image : images)
    {
        const an::ui::history::StoredHistorySize size =
            an::ui::history::measureStoredHistory(histories.filePath(image.id));
        ProjectImageStorage storage;
        storage.imageId = image.id;
        storage.path = image.path;
        storage.steps = size.steps;
        storage.historyBytes = size.bytes;
        storage.detachedBytes = size.detachedBytes;
        report.historyBytes += size.bytes + size.detachedBytes;
        report.images.push_back(std::move(storage));
        named.insert(image.id);
    }
    const QStringList folders = histories.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& name : folders)
    {
        // A run's archive of a job that writes to the project's own folder is the job's, counted with it below.
        if (!named.contains(name) &&
            !(origin == ProjectOrigin::IntegrationJob && isRunArchive(histories.filePath(name))))
        {
            report.unlistedHistoryBytes += bytesBelow(histories.filePath(name));
            report.unlistedHistories.append(name);
        }
    }
    const JobsOnDisk jobs = measureJobs(folder, origin);
    report.integrationBytes = jobs.keptBytes;
    for (const QString& frames : jobs.intermediateFolders)
    {
        report.intermediateBytes += bytesBelow(frames);
    }
    const std::uint64_t whole = bytesBelow(folder);
    const std::uint64_t counted =
        report.historyBytes + report.unlistedHistoryBytes + report.integrationBytes + report.intermediateBytes;
    report.otherBytes = whole > counted ? whole - counted : 0;
    const QStorageInfo drive(folder);
    report.freeBytes = drive.isValid() && drive.isReady() ? drive.bytesAvailable() : -1;
    return report;
}

/// What taking a project's lock came to.
struct LockAttempt
{
    std::unique_ptr<QLockFile> lock;
    std::optional<ProjectRefusal> refusal;
    QString why;
    ProjectLockHolder holder;
};

/// Takes the lock of a project's folder. A lock a process that no longer runs on this machine left is taken over by
/// the lock itself; any other is refused naming who holds it, unless the policy says to take it.
[[nodiscard]] LockAttempt takeLock(const QString& folder, const QString& projectName, const ProjectLockPolicy policy)
{
    LockAttempt attempt;
    auto lock = std::make_unique<QLockFile>(lockPathOf(folder));
    // No stale time: a lock is never taken for being old, only for its process being gone.
    lock->setStaleLockTime(0);
    if (lock->tryLock(0))
    {
        attempt.lock = std::move(lock);
        return attempt;
    }
    if (lock->error() != QLockFile::LockFailedError)
    {
        attempt.refusal = ProjectRefusal::WriteFailed;
        attempt.why = translated("The project '%1' cannot be opened: its folder '%2' cannot be written.")
                          .arg(projectName, native(folder));
        return attempt;
    }
    (void)lock->getLockInfo(&attempt.holder.processId, &attempt.holder.machine, &attempt.holder.application);
    if (policy == ProjectLockPolicy::TakeOver)
    {
        if (lock->removeStaleLockFile() && lock->tryLock(0))
        {
            attempt.holder = {};
            attempt.lock = std::move(lock);
            return attempt;
        }
        attempt.refusal = ProjectRefusal::Locked;
        attempt.why = translated("The project '%1' is in use and its lock could not be taken: the session that "
                                 "holds it is still running.")
                          .arg(projectName);
        return attempt;
    }
    attempt.refusal = ProjectRefusal::Locked;
    const QString machine = attempt.holder.machine.isEmpty() ? translated("another computer") : attempt.holder.machine;
    const QString application =
        attempt.holder.application.isEmpty() ? translated("another program") : attempt.holder.application;
    attempt.why = translated("The project '%1' is open in %2 on %3. AfterNight cannot tell a session that crashed "
                             "there from one that is running: open it anyway only if that session is closed.")
                      .arg(projectName, application, machine);
    return attempt;
}

} // namespace

struct ProjectService::Impl
{
    an::ui::IGlobalSettingsProvider* settings = nullptr;

    // The open project: its folder, its document and its lock; all empty with none open.
    QString folder;
    std::optional<ProjectDocument> document;
    std::unique_ptr<QLockFile> lock;

    // The projects used last and the one used last, as kept when there are no settings to keep them in.
    std::vector<RecentProject> recents;
    QString last;
    bool recentsRead = false;

    // What the settings name as the project a start was opening by itself: nothing; this start's project, or one no
    // start would open any more; or the project the start before never finished opening, which this start refused.
    enum class StartMark : std::uint8_t
    {
        None,
        Own,
        Older
    };
    StartMark startMark = StartMark::None;

    std::map<std::size_t, Observer> observers;
    std::size_t nextToken = 1;

    // What is asked before the open project is left, and whether it is being asked: a guard that closes the project
    // itself is not asked again.
    LeaveGuard leaveGuard;
    bool leaving = false;

    /// Whether the open project may be left: there is none, or its guard lets it go.
    [[nodiscard]] bool mayLeave()
    {
        if (!document.has_value() || !leaveGuard || leaving)
        {
            return true;
        }
        leaving = true;
        // The guard may take itself back while it answers.
        const LeaveGuard guard = leaveGuard;
        const bool left = guard();
        leaving = false;
        return left;
    }

    // Says, to a report measured on a worker, whether the service is still there to be told.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);

    void tell(const Change change) const
    {
        // An observer may leave while it is told: the ones to tell are taken first.
        std::vector<Observer> told;
        told.reserve(observers.size());
        for (const auto& [token, observer] : observers)
        {
            told.push_back(observer);
        }
        for (const Observer& observer : told)
        {
            if (observer)
            {
                observer(change);
            }
        }
    }

    void readRecents()
    {
        if (recentsRead || settings == nullptr)
        {
            return;
        }
        recents = recentsFromText(settings->select(QString::fromLatin1(SettingsKeys::PROJECTS_RECENT)));
        last = cleaned(settings->select(QString::fromLatin1(SettingsKeys::PROJECTS_LAST)));
        recentsRead = true;
    }

    /// Puts a project at the front of the ones used last, and makes it the last.
    void remember(const QString& projectFolder, const QString& name)
    {
        readRecents();
        recents.erase(std::remove_if(recents.begin(), recents.end(),
                                     [&projectFolder](const RecentProject& recent) {
                                         return samePlace(recent.folder, projectFolder);
                                     }),
                      recents.end());
        recents.insert(recents.begin(), RecentProject{projectFolder, name});
        if (recents.size() > kRecentLimit)
        {
            recents.resize(kRecentLimit);
        }
        last = projectFolder;
        if (settings != nullptr)
        {
            (void)settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_RECENT), recentsText(recents));
            (void)settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_LAST), last);
        }
    }

    /// Lets go of the open project: its lock is released and removed.
    bool release()
    {
        if (!document.has_value())
        {
            return false;
        }
        if (lock)
        {
            lock->unlock();
        }
        lock.reset();
        document.reset();
        folder.clear();
        return true;
    }

    /// Makes a project the open one, closing the one that was, and tells of it.
    void adopt(const QString& projectFolder, ProjectDocument&& opened, std::unique_ptr<QLockFile> taken)
    {
        if (release())
        {
            tell(Change::Closed);
        }
        folder = projectFolder;
        document = std::move(opened);
        lock = std::move(taken);
        remember(folder, document->name);
        tell(Change::Opened);
        tell(Change::Recents);
    }

    /// Makes the records of the open project follow the files found for them, in one write of the document. Nothing
    /// follows when the project asked about is not the open one any more, and a record that changed since it was
    /// asked about is left as it is. The files are found whether or not that is written.
    void follow(const QString& askedFolder, const std::vector<ProjectImage>& asked,
                const std::vector<ProjectImagePlace>& places)
    {
        if (!document.has_value() || !samePath(folder, askedFolder))
        {
            return;
        }
        ProjectDocument changed = *document;
        bool followed = false;
        for (std::size_t at = 0; at < places.size() && at < asked.size(); ++at)
        {
            const qsizetype index = indexOfId(places[at].imageId);
            if (index < 0 || places[at].path.isEmpty())
            {
                continue;
            }
            ProjectImage& record = changed.images[static_cast<std::size_t>(index)];
            if (record.path == asked[at].path && record.path != places[at].path)
            {
                record.path = places[at].path;
                followed = true;
            }
        }
        if (followed && commit(std::move(changed)))
        {
            tell(Change::Images);
        }
    }

    /// Writes a changed document whole and takes it as the open project's; false leaves the project as it was.
    bool commit(ProjectDocument&& changed)
    {
        const QString problem = writeProjectDocument(documentPathOf(folder), changed);
        if (!problem.isEmpty())
        {
            LOG_WARNING("{}", problem.toStdString());
            return false;
        }
        document = std::move(changed);
        return true;
    }

    /// The index of the image a file is, by its path or by its path from the project's folder; -1 for none.
    [[nodiscard]] qsizetype indexOfFile(const QString& path) const
    {
        if (!document.has_value() || path.isEmpty())
        {
            return -1;
        }
        const QString relative = projectRelativePath(folder, path);
        qsizetype byRelative = -1;
        for (std::size_t index = 0; index < document->images.size(); ++index)
        {
            const ProjectImage& image = document->images[index];
            if (samePath(image.path, path))
            {
                return static_cast<qsizetype>(index);
            }
            if (byRelative < 0 && !relative.isEmpty() && samePath(image.relativePath, relative))
            {
                byRelative = static_cast<qsizetype>(index);
            }
        }
        return byRelative;
    }

    [[nodiscard]] qsizetype indexOfId(const QString& imageId) const
    {
        if (!document.has_value())
        {
            return -1;
        }
        for (std::size_t index = 0; index < document->images.size(); ++index)
        {
            if (document->images[index].id == imageId)
            {
                return static_cast<qsizetype>(index);
            }
        }
        return -1;
    }
};

ProjectService::ProjectService() : m_impl(std::make_unique<Impl>()) {}

ProjectService::~ProjectService()
{
    m_impl->alive.reset();
    m_impl->observers.clear();
    (void)m_impl->release();
}

void ProjectService::setSettings(an::ui::IGlobalSettingsProvider* settings) noexcept
{
    m_impl->settings = settings;
    m_impl->recentsRead = false;
}

QString ProjectService::projectFolder(const QString& location, const QString& name)
{
    const QString place = cleaned(location);
    return place.isEmpty() ? QString() : QDir::cleanPath(QDir(place).filePath(name));
}

ProjectFolderState ProjectService::folderState(const QString& folder)
{
    const QString place = cleaned(folder);
    const QFileInfo info(place);
    if (!info.exists())
    {
        return ProjectFolderState::Free;
    }
    if (!info.isDir())
    {
        return ProjectFolderState::Occupied;
    }
    if (isProjectFolder(place))
    {
        return ProjectFolderState::Project;
    }
    const QDir directory(place);
    return directory.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)
               ? ProjectFolderState::Free
               : ProjectFolderState::Occupied;
}

bool ProjectService::isProjectFolder(const QString& folder)
{
    const QString place = cleaned(folder);
    return !place.isEmpty() && QFileInfo(documentPathOf(place)).isFile();
}

ProjectOutcome ProjectService::create(const ProjectCreateRequest& request)
{
    if (!an::ui::isValidProjectName(request.name))
    {
        return refusedOutcome(ProjectRefusal::InvalidName, QString(),
                              translated("'%1' is not a name a project's folder can take.").arg(request.name));
    }
    const QString location = cleaned(request.location);
    if (location.isEmpty() || !QDir::isAbsolutePath(location) ||
        (QFileInfo::exists(location) && !QFileInfo(location).isDir()))
    {
        return refusedOutcome(ProjectRefusal::InvalidLocation, QString(),
                              translated("'%1' is not a folder a project can be made in.").arg(native(location)));
    }
    const QString folder = projectFolder(location, request.name);
    switch (folderState(folder))
    {
    case ProjectFolderState::Project:
        return refusedOutcome(ProjectRefusal::AlreadyAProject, folder,
                              translated("The folder '%1' is a project already.").arg(native(folder)));
    case ProjectFolderState::Occupied:
        return refusedOutcome(ProjectRefusal::FolderNotEmpty, folder,
                              translated("The folder '%1' holds files and is not a project. Choose another name or "
                                         "another location.")
                                  .arg(native(folder)));
    case ProjectFolderState::Free:
        break;
    }
    return makeIn(folder, request);
}

ProjectOutcome ProjectService::createInFolder(const QString& folder, const ProjectCreateRequest& request)
{
    const QString where = cleaned(folder);
    if (where.isEmpty() || !QDir::isAbsolutePath(where) || (QFileInfo::exists(where) && !QFileInfo(where).isDir()))
    {
        return refusedOutcome(ProjectRefusal::InvalidLocation, where,
                              translated("'%1' is not a folder a project can be made in.").arg(native(where)));
    }
    if (request.name.trimmed().isEmpty())
    {
        return refusedOutcome(ProjectRefusal::InvalidName, where, translated("A project needs a name."));
    }
    if (folderState(where) == ProjectFolderState::Project)
    {
        return refusedOutcome(ProjectRefusal::AlreadyAProject, where,
                              translated("The folder '%1' is a project already.").arg(native(where)));
    }
    return makeIn(where, request);
}

ProjectOutcome ProjectService::makeIn(const QString& folder, const ProjectCreateRequest& request)
{
    Impl& impl = *m_impl;
    // The folder and what it holds beside the document; what was made is removed again if the project is not, and
    // what was there before is left as it was.
    const bool madeFolder = !QFileInfo::exists(folder);
    const bool madeNotes = !QFileInfo::exists(QDir(folder).filePath(QString::fromLatin1(kProjectNotesFileName)));
    const auto undo = [&folder, madeFolder, madeNotes]() {
        QDir directory(folder);
        for (const char* sub :
             {kProjectHistoryFolder, kProjectWorkspacesFolder, kProjectIntegrationFolder, kProjectThumbnailsFolder})
        {
            // A folder that holds something - a job's own - is not empty and stays.
            (void)directory.rmdir(QString::fromLatin1(sub));
        }
        if (madeNotes)
        {
            (void)QFile::remove(directory.filePath(QString::fromLatin1(kProjectNotesFileName)));
        }
        (void)QFile::remove(documentPathOf(folder));
        if (madeFolder)
        {
            (void)QDir().rmdir(folder);
        }
    };
    const auto cannotWrite = [&folder]() {
        return refusedOutcome(ProjectRefusal::WriteFailed, folder,
                              translated("The project's folder '%1' could not be made.").arg(native(folder)));
    };
    if (!QDir().mkpath(folder))
    {
        return refusedOutcome(ProjectRefusal::InvalidLocation, folder,
                              translated("The folder '%1' could not be made.").arg(native(folder)));
    }
    QDir directory(folder);
    for (const char* sub :
         {kProjectHistoryFolder, kProjectWorkspacesFolder, kProjectIntegrationFolder, kProjectThumbnailsFolder})
    {
        if (!directory.mkpath(QString::fromLatin1(sub)))
        {
            undo();
            return cannotWrite();
        }
    }
    if (madeNotes)
    {
        QFile notes(directory.filePath(QString::fromLatin1(kProjectNotesFileName)));
        if (!notes.open(QIODevice::WriteOnly))
        {
            undo();
            return cannotWrite();
        }
    }

    ProjectDocument document;
    document.id = newId();
    document.name = request.name;
    document.created = QDateTime::currentDateTimeUtc();
    document.lastOpened = document.created;
    document.origin = request.origin;
    document.object = request.object;
    if (document.object.has_value() && document.object->name.trimmed().isEmpty())
    {
        document.object.reset();
    }
    document.historyCompression = request.compression;

    LockAttempt attempt = takeLock(folder, document.name, ProjectLockPolicy::Respect);
    if (!attempt.lock)
    {
        undo();
        ProjectOutcome outcome = refusedOutcome(*attempt.refusal, folder, attempt.why);
        outcome.holder = attempt.holder;
        return outcome;
    }
    if (const QString problem = writeProjectDocument(documentPathOf(folder), document); !problem.isEmpty())
    {
        attempt.lock->unlock();
        attempt.lock.reset();
        undo();
        return refusedOutcome(ProjectRefusal::WriteFailed, folder, problem);
    }
    // The new project is sure to open: the one that is open is left now, or kept, and then nothing was made.
    if (!impl.mayLeave())
    {
        attempt.lock->unlock();
        attempt.lock.reset();
        undo();
        return refusedOutcome(ProjectRefusal::OpenProjectKept, folder,
                              translated("The project that is open was not closed, so no project was made."));
    }

    impl.adopt(folder, std::move(document), std::move(attempt.lock));
    ProjectOutcome outcome;
    outcome.folder = folder;
    return outcome;
}

ProjectOutcome ProjectService::open(const QString& folder, const ProjectLockPolicy policy)
{
    Impl& impl = *m_impl;
    const QString place = cleaned(folder);
    if (impl.document.has_value() && samePath(place, impl.folder))
    {
        ProjectOutcome outcome;
        outcome.folder = impl.folder;
        return outcome;
    }
    if (!isProjectFolder(place))
    {
        return refusedOutcome(ProjectRefusal::NotAProject, place,
                              QFileInfo(place).isDir()
                                  ? translated("The folder '%1' holds no project.").arg(native(place))
                                  : translated("The project's folder '%1' is not there.").arg(native(place)));
    }
    ProjectDocumentRead read = readProjectDocument(documentPathOf(place));
    if (!read.isRead())
    {
        ProjectOutcome outcome = refusedOutcome(ProjectRefusal::DocumentRefused, place, read.why);
        outcome.documentRefusal = read.refusal;
        return outcome;
    }

    LockAttempt attempt = takeLock(place, read.document->name, policy);
    if (!attempt.lock)
    {
        ProjectOutcome outcome = refusedOutcome(*attempt.refusal, place, attempt.why);
        outcome.holder = attempt.holder;
        return outcome;
    }
    // The project says when it was last opened: a project that cannot be written is not opened.
    ProjectDocument document = std::move(*read.document);
    document.lastOpened = QDateTime::currentDateTimeUtc();
    followHeldImages(place, document);
    if (const QString problem = writeProjectDocument(documentPathOf(place), document); !problem.isEmpty())
    {
        attempt.lock->unlock();
        return refusedOutcome(ProjectRefusal::WriteFailed, place, problem);
    }
    // The project is sure to open: the one that is open is left now, or kept.
    if (!impl.mayLeave())
    {
        attempt.lock->unlock();
        attempt.lock.reset();
        return refusedOutcome(
            ProjectRefusal::OpenProjectKept, place,
            translated("The project that is open was not closed, so '%1' was not opened.").arg(native(place)));
    }

    impl.adopt(place, std::move(document), std::move(attempt.lock));
    ProjectOutcome outcome;
    outcome.folder = place;
    return outcome;
}

std::optional<ProjectOutcome> ProjectService::openLastIfAsked()
{
    Impl& impl = *m_impl;
    if (impl.settings == nullptr)
    {
        return std::nullopt;
    }
    an::ui::IGlobalSettingsProvider* const settings = impl.settings;
    const an::ui::ProjectSettings stored = an::ui::readProjectSettings(
        [settings](const QString& key, const QString& fallback) { return settings->select(key, fallback); });
    const QString last = lastProject();
    const QString markKey = QString::fromLatin1(SettingsKeys::PROJECTS_STARTING);
    const QString marked = cleaned(settings->select(markKey));
    impl.startMark = marked.isEmpty() ? Impl::StartMark::None : Impl::StartMark::Own;
    if (!stored.openLastOnStartup || last.isEmpty())
    {
        return std::nullopt;
    }
    // The start before this one marked the project and never said its opening had ended: the application died
    // there. The project is not opened by itself again, and the mark stays until an opening of it ends - the
    // person's.
    if (!marked.isEmpty() && samePath(marked, last))
    {
        impl.startMark = Impl::StartMark::Older;
        return refusedOutcome(ProjectRefusal::StartNotFinished, last,
                              translated("AfterNight did not finish opening this project the last time it started, "
                                         "so it did not open it by itself this time."));
    }
    if (settings->upsert(markKey, last))
    {
        impl.startMark = Impl::StartMark::Own;
    }
    ProjectOutcome outcome = open(last);
    if (!outcome.ok())
    {
        // A project that was refused is not on its way: there is nothing to end.
        startOpeningEnded();
    }
    return outcome;
}

void ProjectService::startOpeningEnded()
{
    Impl& impl = *m_impl;
    if (impl.startMark == Impl::StartMark::None || impl.settings == nullptr)
    {
        return;
    }
    // A mark that could not be removed is kept, and removed at the next opening that ends.
    if (impl.settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_STARTING), QString()))
    {
        impl.startMark = Impl::StartMark::None;
    }
}

void ProjectService::applicationEnding()
{
    if (m_impl->startMark == Impl::StartMark::Own)
    {
        startOpeningEnded();
    }
}

bool ProjectService::close()
{
    if (!m_impl->mayLeave() || !m_impl->release())
    {
        return false;
    }
    // A project that was left as it should be is not one its start died opening.
    applicationEnding();
    m_impl->tell(Change::Closed);
    return true;
}

void ProjectService::setLeaveGuard(LeaveGuard guard)
{
    m_impl->leaveGuard = std::move(guard);
}

bool ProjectService::isOpen() const noexcept
{
    return m_impl->document.has_value();
}

const ProjectDocument* ProjectService::current() const noexcept
{
    return m_impl->document.has_value() ? &*m_impl->document : nullptr;
}

const QString& ProjectService::currentFolder() const noexcept
{
    return m_impl->folder;
}

std::vector<RecentProject> ProjectService::recent() const
{
    m_impl->readRecents();
    return m_impl->recents;
}

QString ProjectService::lastProject() const
{
    m_impl->readRecents();
    return m_impl->last;
}

bool ProjectService::forgetRecent(const QString& folder)
{
    Impl& impl = *m_impl;
    impl.readRecents();
    const QString place = cleaned(folder);
    const auto listed = [&place](const RecentProject& recent) { return samePlace(recent.folder, place); };
    if (place.isEmpty() || std::none_of(impl.recents.begin(), impl.recents.end(), listed))
    {
        return false;
    }
    impl.recents.erase(std::remove_if(impl.recents.begin(), impl.recents.end(), listed), impl.recents.end());
    if (samePlace(impl.last, place))
    {
        impl.last.clear();
    }
    if (impl.settings != nullptr)
    {
        (void)impl.settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_RECENT), recentsText(impl.recents));
        (void)impl.settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_LAST), impl.last);
    }
    impl.tell(Change::Recents);
    return true;
}

const ProjectImage* ProjectService::addImage(const QString& filePath, const ProjectImageKind kind)
{
    Impl& impl = *m_impl;
    const QString path = cleaned(filePath);
    if (!impl.document.has_value() || path.isEmpty())
    {
        return nullptr;
    }
    ProjectDocument changed = *impl.document;
    qsizetype index = impl.indexOfFile(path);
    if (index < 0)
    {
        ProjectImage image;
        image.id = newId();
        image.kind = kind;
        changed.images.push_back(std::move(image));
        index = static_cast<qsizetype>(changed.images.size()) - 1;
    }
    // The record states where the file is now, and where that is from the folder.
    ProjectImage& image = changed.images[static_cast<std::size_t>(index)];
    image.path = path;
    image.relativePath = projectRelativePath(impl.folder, path);
    image.lastOpened = QDateTime::currentDateTimeUtc();
    if (!impl.commit(std::move(changed)))
    {
        return nullptr;
    }
    impl.tell(Change::Images);
    return impl.document.has_value() && static_cast<std::size_t>(index) < impl.document->images.size()
               ? &impl.document->images[static_cast<std::size_t>(index)]
               : nullptr;
}

bool ProjectService::removeImage(const QString& imageId)
{
    Impl& impl = *m_impl;
    const qsizetype index = impl.indexOfId(imageId);
    if (index < 0)
    {
        return false;
    }
    ProjectDocument changed = *impl.document;
    changed.images.erase(changed.images.begin() + index);
    // No workspace lists a view of an image the project no longer holds, and none floats.
    forgetViewsOf(changed, imageId);
    if (!impl.commit(std::move(changed)))
    {
        return false;
    }
    impl.tell(Change::Images);
    return true;
}

const ProjectImage* ProjectService::imageFor(const QString& filePath) const
{
    const qsizetype index = m_impl->indexOfFile(cleaned(filePath));
    return index < 0 ? nullptr : &m_impl->document->images[static_cast<std::size_t>(index)];
}

const ProjectImage* ProjectService::image(const QString& imageId) const
{
    const qsizetype index = m_impl->indexOfId(imageId);
    return index < 0 ? nullptr : &m_impl->document->images[static_cast<std::size_t>(index)];
}

bool ProjectService::setImagePath(const QString& imageId, const QString& filePath)
{
    Impl& impl = *m_impl;
    const QString path = cleaned(filePath);
    qsizetype index = impl.indexOfId(imageId);
    if (index < 0 || path.isEmpty())
    {
        return false;
    }
    ProjectDocument changed = *impl.document;
    // An image that already was that file gives way to the one saved over it.
    const qsizetype other = impl.indexOfFile(path);
    if (other >= 0 && other != index)
    {
        const QString otherId = changed.images[static_cast<std::size_t>(other)].id;
        changed.images.erase(changed.images.begin() + other);
        forgetViewsOf(changed, otherId);
        if (other < index)
        {
            --index;
        }
    }
    ProjectImage& moved = changed.images[static_cast<std::size_t>(index)];
    moved.path = path;
    moved.relativePath = projectRelativePath(impl.folder, path);
    if (!impl.commit(std::move(changed)))
    {
        return false;
    }
    impl.tell(Change::Images);
    return true;
}

bool ProjectService::relocateImage(const QString& imageId, const QString& filePath, QString* takenBy)
{
    Impl& impl = *m_impl;
    const QString path = cleaned(filePath);
    const qsizetype index = impl.indexOfId(imageId);
    if (index < 0 || path.isEmpty())
    {
        return false;
    }
    const qsizetype other = impl.indexOfFile(path);
    if (other >= 0 && other != index)
    {
        if (takenBy != nullptr)
        {
            *takenBy = impl.document->images[static_cast<std::size_t>(other)].id;
        }
        return false;
    }
    return setImagePath(imageId, path);
}

QString ProjectService::locateImage(const QString& imageId)
{
    Impl& impl = *m_impl;
    const qsizetype index = impl.indexOfId(imageId);
    if (index < 0)
    {
        return {};
    }
    const ProjectImage& image = impl.document->images[static_cast<std::size_t>(index)];
    const QString found = placeOf(impl.folder, image, [](const QString& path) { return QFileInfo(path).isFile(); });
    if (found.isEmpty() || found == image.path)
    {
        return found;
    }
    // The file moved with the project: the record follows it. The file is found whether or not that is written.
    ProjectDocument changed = *impl.document;
    changed.images[static_cast<std::size_t>(index)].path = found;
    if (impl.commit(std::move(changed)))
    {
        impl.tell(Change::Images);
    }
    return found;
}

void ProjectService::locateImages(const QObject& asker, const QStringList& imageIds, LocateDone done)
{
    if (!done)
    {
        return;
    }
    Impl& impl = *m_impl;
    // The records as they are now are what the worker reads; an id that is none is asked about as a record of no
    // place, which no file is found for.
    auto asked = std::make_shared<std::vector<ProjectImage>>();
    asked->reserve(static_cast<std::size_t>(imageIds.size()));
    for (const QString& imageId : imageIds)
    {
        const qsizetype index = impl.indexOfId(imageId);
        ProjectImage record;
        if (index >= 0)
        {
            record = impl.document->images[static_cast<std::size_t>(index)];
        }
        record.id = imageId;
        asked->push_back(std::move(record));
    }
    const QString folder = impl.folder;
    Impl* const self = m_impl.get();
    const std::weak_ptr<bool> stillThere = impl.alive;
    // The asker is looked at on the GUI thread alone, where it lives and dies: the worker only carries the pointer.
    const QPointer<const QObject> stillAsking(&asker);
    QThreadPool::globalInstance()->start([folder, asked, self, done = std::move(done), stillThere, stillAsking]() {
        // A folder that is not there holds no file. Each folder is asked about once, so a disk that does not answer
        // is waited for once for each of its folders and not once for each of its files.
        QHash<QString, bool> folders;
        const auto isFile = [&folders](const QString& path) {
            if (path.isEmpty())
            {
                return false;
            }
            const QFileInfo file(path);
            const QString parent = file.absolutePath();
            bool parentIsThere = false;
            if (const auto known = folders.constFind(parent); known != folders.constEnd())
            {
                parentIsThere = known.value();
            }
            else
            {
                parentIsThere = QFileInfo(parent).isDir();
                folders.insert(parent, parentIsThere);
            }
            return parentIsThere && file.isFile();
        };
        auto places = std::make_shared<std::vector<ProjectImagePlace>>();
        places->reserve(asked->size());
        for (const ProjectImage& image : *asked)
        {
            places->push_back(ProjectImagePlace{image.id, placeOf(folder, image, isFile)});
        }
        QCoreApplication* const application = QCoreApplication::instance();
        if (application == nullptr)
        {
            return;
        }
        QMetaObject::invokeMethod(
            application,
            [folder, asked, places, self, done, stillThere, stillAsking]() {
                // The service's own state is reached only while the service is there.
                if (stillThere.expired() || stillAsking.isNull())
                {
                    return;
                }
                self->follow(folder, *asked, *places);
                done(*places);
            },
            Qt::QueuedConnection);
    });
}

bool ProjectService::addIntegration(const QString& name, const QString& folder)
{
    Impl& impl = *m_impl;
    if (!impl.document.has_value() || name.trimmed().isEmpty())
    {
        return false;
    }
    const QString where = cleaned(folder);
    ProjectDocument changed = *impl.document;
    const auto known = std::find_if(changed.integrations.begin(), changed.integrations.end(),
                                    [&name](const ProjectIntegration& job) { return job.name == name; });
    if (known != changed.integrations.end())
    {
        if (samePath(known->folder, where))
        {
            return true;
        }
        known->folder = where;
    }
    else
    {
        changed.integrations.push_back(ProjectIntegration{newId(), name, where});
    }
    return impl.commit(std::move(changed));
}

bool ProjectService::setWorkspaces(std::vector<ProjectWorkspace> workspaces,
                                   std::vector<ProjectWorkspaceView> floatingViews)
{
    Impl& impl = *m_impl;
    if (!impl.document.has_value())
    {
        return false;
    }
    ProjectDocument changed = *impl.document;
    changed.workspaces = std::move(workspaces);
    changed.floatingViews = std::move(floatingViews);
    // What a document does not take is not written, and the record stays as it was.
    if (!impl.commit(std::move(changed)))
    {
        return false;
    }
    impl.tell(Change::Workspaces);
    return true;
}

QString ProjectService::historyDirectoryFor(const QString& imageId) const
{
    if (m_impl->indexOfId(imageId) < 0)
    {
        return {};
    }
    return QDir(m_impl->folder).filePath(QString::fromLatin1(kProjectHistoryFolder) + QLatin1Char('/') + imageId);
}

void ProjectService::storageReport(const QObject& asker, StorageDone done) const
{
    if (!done)
    {
        return;
    }
    const QString folder = m_impl->folder;
    std::vector<ProjectImage> images =
        m_impl->document.has_value() ? m_impl->document->images : std::vector<ProjectImage>();
    const ProjectOrigin origin = m_impl->document.has_value() ? m_impl->document->origin : ProjectOrigin::User;
    const std::weak_ptr<bool> stillThere = m_impl->alive;
    // The asker is looked at on the GUI thread alone, where it lives and dies: the worker only carries the pointer.
    const QPointer<const QObject> stillAsking(&asker);
    QThreadPool::globalInstance()->start(
        [folder, images = std::move(images), origin, done = std::move(done), stillThere, stillAsking]() {
            auto report = std::make_shared<ProjectStorageReport>(measureStorage(folder, images, origin));
            QCoreApplication* const application = QCoreApplication::instance();
            if (application == nullptr)
            {
                return;
            }
            QMetaObject::invokeMethod(
                application,
                [report, done, stillThere, stillAsking]() {
                    if (!stillThere.expired() && !stillAsking.isNull())
                    {
                        done(*report);
                    }
                },
                Qt::QueuedConnection);
        });
}

void ProjectService::cleanIntermediateFrames(const QObject& asker, CleanDone done) const
{
    const QString folder = m_impl->folder;
    const ProjectOrigin origin = m_impl->document.has_value() ? m_impl->document->origin : ProjectOrigin::User;
    const std::weak_ptr<bool> stillThere = m_impl->alive;
    // The asker is looked at on the GUI thread alone, where it lives and dies: the worker only carries the pointer.
    const QPointer<const QObject> stillAsking(&asker);
    QThreadPool::globalInstance()->start([folder, origin, done = std::move(done), stillThere, stillAsking]() {
        const std::uint64_t freed = folder.isEmpty() ? 0u : removeIntermediateFrames(folder, origin);
        QCoreApplication* const application = QCoreApplication::instance();
        if (application == nullptr || !done)
        {
            return;
        }
        QMetaObject::invokeMethod(
            application,
            [freed, done, stillThere, stillAsking]() {
                if (!stillThere.expired() && !stillAsking.isNull())
                {
                    done(freed);
                }
            },
            Qt::QueuedConnection);
    });
}

void ProjectService::removeUnlistedHistories(const QObject& asker, const QStringList& names, CleanDone done) const
{
    const QString folder = m_impl->folder;
    const ProjectOrigin origin = m_impl->document.has_value() ? m_impl->document->origin : ProjectOrigin::User;
    // Only a name that is a history's folder's - an id, which names nothing outside the history folder - and that no
    // image of the project has now: a history an image has taken since the report was measured is that image's.
    QStringList unlisted;
    if (m_impl->document.has_value())
    {
        for (const QString& name : names)
        {
            if (isProjectId(name) && m_impl->indexOfId(name) < 0 && !unlisted.contains(name))
            {
                unlisted.append(name);
            }
        }
    }
    const std::weak_ptr<bool> stillThere = m_impl->alive;
    const QPointer<const QObject> stillAsking(&asker);
    QThreadPool::globalInstance()->start([folder, origin, unlisted, done = std::move(done), stillThere, stillAsking]() {
        const std::uint64_t freed =
            folder.isEmpty() || unlisted.isEmpty() ? 0u : removeHistoryFolders(folder, unlisted, origin);
        QCoreApplication* const application = QCoreApplication::instance();
        if (application == nullptr || !done)
        {
            return;
        }
        QMetaObject::invokeMethod(
            application,
            [freed, done, stillThere, stillAsking]() {
                if (!stillThere.expired() && !stillAsking.isNull())
                {
                    done(freed);
                }
            },
            Qt::QueuedConnection);
    });
}

ProjectSummary readProjectSummary(const QString& folder)
{
    ProjectSummary summary;
    summary.folder = folder;
    if (folder.isEmpty() || !ProjectService::isProjectFolder(folder))
    {
        return summary;
    }
    const ProjectDocumentRead read = readProjectDocument(QDir(folder).filePath(QString::fromLatin1(kProjectFileName)));
    if (!read.isRead())
    {
        return summary;
    }
    const ProjectDocument& document = *read.document;
    summary.read = true;
    summary.name = document.name;
    summary.object = document.object;
    summary.origin = document.origin;
    summary.integrations = static_cast<int>(document.integrations.size());
    summary.workspaces = static_cast<int>(document.workspaces.size());
    summary.created = document.created;
    summary.lastOpened = document.lastOpened;
    const QDir histories(QDir(folder).filePath(QString::fromLatin1(kProjectHistoryFolder)));
    QDateTime latest;
    for (const ProjectImage& image : document.images)
    {
        (image.kind == ProjectImageKind::Sequence ? summary.sequences : summary.images) += 1;
        summary.steps += an::ui::history::measureStoredHistory(histories.filePath(image.id)).steps;
        if (image.lastOpened.isValid() && (!latest.isValid() || image.lastOpened >= latest))
        {
            latest = image.lastOpened;
            summary.lastImage = image.path;
        }
    }
    summary.bytes = bytesBelow(folder);
    return summary;
}

std::size_t ProjectService::subscribe(Observer observer)
{
    const std::size_t token = m_impl->nextToken++;
    m_impl->observers.emplace(token, std::move(observer));
    return token;
}

void ProjectService::unsubscribe(const std::size_t token)
{
    m_impl->observers.erase(token);
}

} // namespace an::ui::shell

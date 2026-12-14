// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The project the application has open, if any: made, opened, closed, locked while it is open, found again among the
/// projects used last, the images it holds, and what it takes on disk.

#include "AfterNightShellCoreExport.h"

#include "projects/ProjectDocument.h"

#include <QString>
#include <QStringList>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <QtGlobal>

class QObject;

namespace an::ui
{
class IGlobalSettingsProvider;
} // namespace an::ui

namespace an::ui::shell
{

/// The name of the file that is held while a project is open.
inline constexpr char kProjectLockFileName[] = ".lock";

/// What a project folder holds beside its document and its lock.
inline constexpr char kProjectHistoryFolder[] = "history";
inline constexpr char kProjectWorkspacesFolder[] = "workspaces";
inline constexpr char kProjectIntegrationFolder[] = "integration";
inline constexpr char kProjectThumbnailsFolder[] = "thumbnails";
inline constexpr char kProjectNotesFileName[] = "notes.md";

/// A project used lately: its folder, and the name it was last opened under.
struct RecentProject
{
    QString folder;
    QString name;

    [[nodiscard]] bool operator==(const RecentProject&) const = default;
};

/// Who holds a project's lock.
struct ProjectLockHolder
{
    QString machine;
    QString application;
    qint64 processId = 0;

    [[nodiscard]] bool operator==(const ProjectLockHolder&) const = default;
};

/// Why a project was not made or not opened.
enum class ProjectRefusal : std::uint8_t
{
    /// The name is not one a folder can take.
    InvalidName,

    /// The location is empty, is no folder's path, or the folder cannot be made there.
    InvalidLocation,

    /// The folder holds files and is no project.
    FolderNotEmpty,

    /// A project is asked to be made where one is already: it is offered to be opened.
    AlreadyAProject,

    /// The folder to open holds no project's document.
    NotAProject,

    /// The project's document was refused; the outcome says how.
    DocumentRefused,

    /// The project is open elsewhere; the outcome names who holds it, and `ProjectLockPolicy::TakeOver` opens it
    /// anyway.
    Locked,

    /// The folder, the lock or the document could not be written.
    WriteFailed,

    /// The project that is open was not left - what leaves it kept it open - so no other takes its place.
    OpenProjectKept,

    /// The start before this one did not finish opening the project by itself, so this one does not try it again:
    /// the person opens it.
    StartNotFinished
};

/// Where the file of one image of the project was found.
struct ProjectImagePlace
{
    QString imageId;

    /// Where the file is now; empty when no place holds one, or for an id the project does not hold.
    QString path;

    [[nodiscard]] bool operator==(const ProjectImagePlace&) const = default;
};

/// What making or opening a project came to.
struct ProjectOutcome
{
    /// Why it was refused; nothing when the project is open.
    std::optional<ProjectRefusal> refusal;

    /// How the document was refused, when it was.
    std::optional<ProjectDocumentRefusal> documentRefusal;

    /// What a person is told of a refusal; empty when the project is open.
    QString why;

    /// The project's folder: the one made or opened, or the one refused.
    QString folder;

    /// Who holds the lock, when the project is locked.
    ProjectLockHolder holder;

    [[nodiscard]] bool ok() const noexcept
    {
        return !refusal.has_value();
    }
};

/// What a lock held elsewhere does to an open.
enum class ProjectLockPolicy : std::uint8_t
{
    /// The open is refused, naming who holds the lock.
    Respect,

    /// The lock is removed and taken: the person said the other session is gone.
    TakeOver
};

/// What a new project starts as.
struct ProjectCreateRequest
{
    /// The project's name, which is its folder's.
    QString name;

    /// The folder the project's folder is made in.
    QString location;

    std::optional<ProjectObject> object;
    an::ui::history::StepCompression compression = an::ui::history::StepCompression::Lz4;
    ProjectOrigin origin = ProjectOrigin::User;
};

/// What the undo history of one image of a project takes on disk.
struct ProjectImageStorage
{
    QString imageId;

    /// The image's file, as the project records it.
    QString path;

    /// The steps its history keeps.
    std::size_t steps = 0;

    /// The bytes of its steps and their index.
    std::uint64_t historyBytes = 0;

    /// The bytes of the histories set aside because its file changed outside the application.
    std::uint64_t detachedBytes = 0;
};

/// What a project's folder takes on disk.
struct ProjectStorageReport
{
    /// The project's folder; empty when no project was open.
    QString folder;

    /// Each image's history, in the project's order.
    std::vector<ProjectImageStorage> images;

    /// The undo history of every image the project holds, the histories set aside included.
    std::uint64_t historyBytes = 0;

    /// The history folders no image of the project names: an image's record that was removed, or gave way.
    std::uint64_t unlistedHistoryBytes = 0;

    /// Those folders, by their names under the project's history folder: what `removeUnlistedHistories` is handed.
    QStringList unlistedHistories;

    /// The integration data a run keeps: masters, stacked images, reports - everything of the integration folder but
    /// the intermediate frames - and, in a project made of a job's output folder, what that job keeps in the project's
    /// own folder, its runs' archives among it.
    std::uint64_t integrationBytes = 0;

    /// The frames a run makes on its way - calibrated, corrected and registered lights - which a later run can make
    /// again from the lights: the folders `cleanIntermediateFrames` removes, and exactly them.
    std::uint64_t intermediateBytes = 0;

    /// Everything else: the document, the layouts, the thumbnails and the notes.
    std::uint64_t otherBytes = 0;

    /// The bytes free on the folder's drive; negative when it could not be told.
    qint64 freeBytes = -1;

    /// Whether the report was measured on the GUI thread, which it never is: what a suite holds the measurement to.
    bool measuredOnGuiThread = false;
};

/// What Home says of a project used last, read from its folder: its document, its undo history and its size.
struct ProjectSummary
{
    QString folder;

    /// Whether the folder holds a project whose document reads; the rest is known only then.
    bool read = false;

    QString name;
    std::optional<ProjectObject> object;
    ProjectOrigin origin = ProjectOrigin::User;
    int images = 0;
    int sequences = 0;
    int integrations = 0;
    int workspaces = 0;

    /// The steps its images' histories keep.
    std::size_t steps = 0;

    /// The bytes of its folder.
    std::uint64_t bytes = 0;

    QDateTime created;
    QDateTime lastOpened;

    /// The file of the image opened last; empty for a project with none.
    QString lastImage;
};

/// Reads what a project's folder holds for Home: its document's facts, the steps of its images' histories, its size.
/// It reads files: it is called off the GUI thread. A folder with no project, or whose document is refused, is not
/// read.
[[nodiscard]] AFTERNIGHTSHELLCORE_API ProjectSummary readProjectSummary(const QString& folder);

/// What a folder is to a project that would be made in it.
enum class ProjectFolderState : std::uint8_t
{
    /// Not there yet, or there and empty: a project can be made in it.
    Free,

    /// A project already.
    Project,

    /// It holds files and is no project, or is a file itself.
    Occupied
};

/// The project the application has open, and the ones it had.
///
/// **A project is a folder.** `create` makes it under a location - `project.anproj`, the folders `history`,
/// `workspaces`, `integration` and `thumbnails`, and `notes.md` - and opens it; a folder that holds files and is no
/// project is refused, and one that is a project already is answered as such, for the caller to offer opening it.
/// `open` reads a folder's document and opens it. One project is open at a time: making or opening another closes the
/// one that was, once the new one is open - a refusal leaves the open project as it was.
///
/// **Leaving a project.** What a shell does as the open project is left - keep its arrangement, close its images - is
/// asked through the leave guard: before `close()` closes the project, and before another takes its place, once that
/// one is read, locked and sure to open. A guard that answers false keeps the open project: `close()` answers false,
/// and the other project is refused as `ProjectRefusal::OpenProjectKept`, its lock released. The service's end asks
/// nothing.
///
/// **The lock.** While a project is open its `.lock` is held (`QLockFile`, with no stale time). The application runs
/// once on a machine, so a lock is met in two cases only. One left by a process that no longer runs on this machine -
/// a crash - is taken over without a question. Any other - a folder shared with another machine or another user - is
/// refused naming the machine and the application that hold it, and `ProjectLockPolicy::TakeOver` removes it and takes
/// it, because a crashed session on another machine cannot be told from a live one.
///
/// **Images.** A project holds the images opened in it, referenced where they are: `addImage` records a file, once,
/// with its path and its path from the project's folder, and stamps when it was opened; an image whose file moved with
/// the project is found again through that relative path, and its record follows it. `removeImage` forgets one, and
/// the views of it its workspaces listed.
///
/// **Workspaces.** A project records the workspaces it was left with - their names, their locks, the images each
/// showed and which was used last - and the images that floated (`setWorkspaces`): what a shell that keeps a project's
/// arrangement writes as the project is left and reads as it is opened.
///
/// **A project made of a job's folder.** `createInFolder` makes a project of a folder that is there already and
/// holds what a job wrote - an integration's output folder - beside which the document and the project's folders are
/// put: nothing of the job is moved or changed. Its origin says so, and what the job keeps there is counted as the
/// project's integration data. A project records its jobs (`addIntegration`), each by the name of its session and the
/// folder its runs write to.
///
/// **Storage.** What the open project takes on disk is measured on the thread pool (`storageReport`) and told on the
/// GUI thread: each image's undo history, the integration data, the frames a run can make again, the rest and what is
/// free on the drive. `cleanIntermediateFrames` removes those frames - the folders the report counts as them, and
/// nothing else - on the thread pool.
///
/// **The projects used last** are kept in the settings (`projects/recent`, the last ten, most recent first, each with
/// the name it was opened under; `projects/last`, the one used last), and the project used last is opened at the start
/// when the settings ask for it (`projects/openLastOnStartup`).
///
/// It owns no widget and shows no dialog: a refusal is an answer, which the shell says. The document is written whole
/// at each change, before the change is told; a write that fails leaves the project as it was. Used on the GUI thread
/// only.
class AFTERNIGHTSHELLCORE_API ProjectService final
{
public:
    /// How many projects used last are kept.
    static constexpr std::size_t kRecentLimit = 10;

    /// What observers are told.
    enum class Change : std::uint8_t
    {
        /// A project was opened; it is `current()`.
        Opened,

        /// The open project was closed.
        Closed,

        /// The open project's images changed.
        Images,

        /// The projects used last changed.
        Recents,

        /// The open project's record of its workspaces changed.
        Workspaces
    };

    using Observer = std::function<void(Change change)>;

    ProjectService();
    /// Closes the open project: its lock is released.
    ~ProjectService();

    ProjectService(const ProjectService&) = delete;
    ProjectService& operator=(const ProjectService&) = delete;
    ProjectService(ProjectService&&) = delete;
    ProjectService& operator=(ProjectService&&) = delete;

    /// Where the projects used last are kept and the start-up choice is read; null keeps them for the run only. The
    /// settings are the caller's and outlive the service, or are taken back first.
    void setSettings(an::ui::IGlobalSettingsProvider* settings) noexcept;

    // ---- Folders

    /// The folder of a project named `name` under `location`.
    [[nodiscard]] static QString projectFolder(const QString& location, const QString& name);

    /// What a folder is to a project that would be made in it.
    [[nodiscard]] static ProjectFolderState folderState(const QString& folder);

    /// Whether a folder holds a project's document.
    [[nodiscard]] static bool isProjectFolder(const QString& folder);

    // ---- Making, opening, closing

    /// Makes a project's folder under the request's location, and opens it.
    [[nodiscard]] ProjectOutcome create(const ProjectCreateRequest& request);

    /// Makes a project of a folder that is there already, whatever it holds - a job's output folder - and opens it:
    /// the document and the project's own folders are put beside what is there, and nothing of it is touched. A
    /// folder that is not there is made. The request's name is the project's, and its location is not read.
    ///
    /// @return a refusal for a folder that is a project already (`AlreadyAProject`, for the caller to open it), that
    ///         is no folder's path, or that cannot be written.
    [[nodiscard]] ProjectOutcome createInFolder(const QString& folder, const ProjectCreateRequest& request);

    /// Opens the project of a folder; the one already open is answered as open.
    [[nodiscard]] ProjectOutcome open(const QString& folder, ProjectLockPolicy policy = ProjectLockPolicy::Respect);

    /// Opens the project used last when the settings ask for it at the start and name one; nothing otherwise. The
    /// project is marked in the settings until `startOpeningEnded`. A start that finds the mark of the start before
    /// it refuses the project as `StartNotFinished` and leaves the mark, so that what ended the application while the
    /// project opened is not met again at every start.
    [[nodiscard]] std::optional<ProjectOutcome> openLastIfAsked();

    /// Says that a project's opening has ended - there was nothing to put back, or its images are back and arranged:
    /// the mark `openLastIfAsked` left or found is removed. It is said for every opening, so a project the person
    /// opened after a start that did not finish is opened by the next start again.
    void startOpeningEnded();

    /// Says that the application is ending as it should: the mark this start left is removed, because a start that
    /// was ended while its project opened did not die there; `close` says the same of a project that was left. A
    /// mark the start before left, which this start refused the project for, stays - nothing was opened that showed
    /// the project opens.
    void applicationEnding();

    /// Closes the open project and releases its lock; false with none open, or when the leave guard kept it open.
    bool close();

    /// Asked before the open project is left; false keeps it open.
    using LeaveGuard = std::function<bool()>;

    /// What is asked before the open project is left - closed, or given way to another; empty asks nothing. The guard
    /// is the caller's and outlives the service, or is taken back first.
    void setLeaveGuard(LeaveGuard guard);

    [[nodiscard]] bool isOpen() const noexcept;

    /// The open project's document; null with none open.
    [[nodiscard]] const ProjectDocument* current() const noexcept;

    /// The open project's folder; empty with none open.
    [[nodiscard]] const QString& currentFolder() const noexcept;

    // ---- The projects used last

    /// The projects used last, most recent first.
    [[nodiscard]] std::vector<RecentProject> recent() const;

    /// The folder of the project used last; empty for none.
    [[nodiscard]] QString lastProject() const;

    /// Forgets a project used last - one whose folder is gone, which the person drops from the list - its folder
    /// untouched; forgotten as the last, none is last. Tells of the change.
    ///
    /// @param folder the project's folder, under any spelling that reaches it.
    /// @return whether the project was listed.
    bool forgetRecent(const QString& folder);

    // ---- Images

    /// Records a file as an image of the open project - once: a file it holds already, by its path or by its path from
    /// the project's folder, is that image, whose record then states where the file is now - and stamps it as opened
    /// now.
    ///
    /// @return the image, a record held by the open project and valid until its images next change (another add, a
    ///         removal, a close); null with no project open, for an empty path, or when the document could not be
    ///         written.
    const ProjectImage* addImage(const QString& filePath, ProjectImageKind kind);

    /// Forgets an image of the open project, and the views of it its workspaces listed; the file is not touched.
    ///
    /// @return false with no project open, for an id it does not hold, or when the document could not be written.
    bool removeImage(const QString& imageId);

    /// The image of the open project a file is, by its path or by its path from the project's folder; null for none.
    /// The record is valid until the images next change, as `addImage`'s.
    [[nodiscard]] const ProjectImage* imageFor(const QString& filePath) const;

    /// The image of the open project an id names; null for none. The record is valid until the images next change.
    [[nodiscard]] const ProjectImage* image(const QString& imageId) const;

    /// Takes an image's record to another file: the image was saved under another name, and its history stays with
    /// it. An image of the project that already was that file gives way - its record goes, with the views of it the
    /// workspaces listed; its history's folder is not touched.
    ///
    /// @return false with no project open, for an id it does not hold, for an empty path, or when the document could
    ///         not be written.
    bool setImagePath(const QString& imageId, const QString& filePath);

    /// Takes the record of an image whose file was not found to where the file is now, as a person answers where it
    /// is. A file that is another image of the project is refused and nothing changes: the person chose the wrong
    /// file, and that image's record does not give way to it as it does to an image saved over it (`setImagePath`).
    ///
    /// @param takenBy told the id of the image the file already is, when it is refused for that; may be null.
    /// @return false with no project open, for an id it does not hold, for an empty path, for a file that is another
    ///         image of the project, or when the document could not be written.
    bool relocateImage(const QString& imageId, const QString& filePath, QString* takenBy = nullptr);

    /// Where an image's file is now. An image that lies in the project's folder is the project's own: its path from
    /// the folder comes first, so a project that was copied or renamed opens its own files and not the ones still at
    /// the recorded place. An image outside the folder is referenced where it is: its recorded path while a file is
    /// there, else its path from the folder when a file is there. The record follows the file it is found at; empty
    /// when no place holds a file. The file system is asked where this is called: what opens a project asks about
    /// its images with `locateImages`.
    [[nodiscard]] QString locateImage(const QString& imageId);

    /// Told where the files of the images asked about are now, in the order they were asked about.
    using LocateDone = std::function<void(const std::vector<ProjectImagePlace>&)>;

    /// Finds where the files of images are now, each as `locateImage` finds it, without asking the file system on the
    /// GUI thread: the files are looked for on the thread pool - a disk that does not answer is waited for there, once
    /// for each of its folders - and `done` is told on the GUI thread. The records of the files that moved follow
    /// them first, in one write of the document, when the project they were asked of is still the open one; a record
    /// that changed meanwhile is left as it is. `done` is not told once the service or the asker is gone.
    void locateImages(const QObject& asker, const QStringList& imageIds, LocateDone done);

    /// The folder the steps of an image's history are kept in: `history/<image id>` in the project's folder. Empty with
    /// no project open or for an id that is none.
    [[nodiscard]] QString historyDirectoryFor(const QString& imageId) const;

    // ---- Integration jobs

    /// Records a job as one of the open project's, by the name its session has and the folder its runs write to;
    /// a job of that name is recorded once, and its folder follows where it writes now.
    ///
    /// @return false with no project open, for an empty name, or when the document could not be written.
    bool addIntegration(const QString& name, const QString& folder);

    // ---- Workspaces

    /// Records the open project's workspaces - each with its name, its lock, the images it showed and whether it is the
    /// one used last - and the images that floated in windows of their own, in place of the ones it recorded. The
    /// document is written whole.
    ///
    /// @return false with no project open, when what is stated is not what a document takes - two workspaces of one
    ///         id, a view of an image the project does not hold - or when the document could not be written; the
    ///         record then stays as it was.
    bool setWorkspaces(std::vector<ProjectWorkspace> workspaces, std::vector<ProjectWorkspaceView> floatingViews);

    // ---- Storage

    /// Told on the GUI thread what the project takes on disk.
    using StorageDone = std::function<void(const ProjectStorageReport& report)>;

    /// Measures what the open project takes on disk, on the thread pool, and tells `done` on the GUI thread; with no
    /// project open the report names no folder. Never waits. `asker` is the object that asked, on the GUI thread: a
    /// report still on its way when the asker or the service goes is dropped, so `done` may reach into its asker.
    void storageReport(const QObject& asker, StorageDone done) const;

    /// Told on the GUI thread how many bytes were freed.
    using CleanDone = std::function<void(std::uint64_t freedBytes)>;

    /// Removes the frames the open project's jobs can make again - the folders of calibrated, corrected and
    /// registered lights the storage report counts as intermediate - on the thread pool, and tells `done` on the GUI
    /// thread what was freed: the bytes of the files it removed. Never waits. With no project open nothing is
    /// removed and nothing freed. `asker` is the object that asked, on the GUI thread: the frames are removed whether
    /// or not it lives to hear of it, and `done` is told only while the asker and the service both do, so it may
    /// reach into its asker.
    void cleanIntermediateFrames(const QObject& asker, CleanDone done) const;

    /// Removes undo histories no image of the open project lists - the folders a storage report names
    /// (`ProjectStorageReport::unlistedHistories`) - on the thread pool, and tells `done` on the GUI thread the bytes
    /// of the files it removed. Never waits. Only a name that is still no image's when this is called is removed -
    /// one an image has taken since is left - and never a folder that is not a history's own: a run's archive in a
    /// project made of a job's folder is the job's. `asker` and `done` are as `cleanIntermediateFrames`'s.
    void removeUnlistedHistories(const QObject& asker, const QStringList& names, CleanDone done) const;

    // ---- Observers

    /// Tells `observer` of every change from now on; the token `unsubscribe` takes.
    std::size_t subscribe(Observer observer);
    void unsubscribe(std::size_t token);

private:
    /// Makes the project of a folder that may be made one, and opens it.
    [[nodiscard]] ProjectOutcome makeIn(const QString& folder, const ProjectCreateRequest& request);

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace an::ui::shell

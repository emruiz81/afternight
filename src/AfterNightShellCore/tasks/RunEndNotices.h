// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// What a task's run says when it ends, and what images a run made say when they land: the words and where they go,
/// which a shell shows - in its notices, to assistive technology - as it shows anything.

#include "AfterNightShellCoreExport.h"
#include "tasks/TaskModel.h"

#include "controls/ProcessPresentation.h"

#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>

namespace an::ui::shell
{

/// What a task is, for what its run's end says.
struct RunEndSubject
{
    /// Its name, as its header shows it, and its image's, empty when it has none.
    QString displayName;
    QString targetName;

    /// Whether it runs work of its own - an integration's job, a tool's batch over files - and applies nothing to an
    /// image: a task that fills its page whole.
    bool ownWork = false;

    /// Where it is shown, and whether it has a page - in the centre, or floating in a window of its own.
    TaskPresentation presentation = TaskPresentation::Page;
    bool hasPage = true;

    /// Whether its page is the place shown now.
    bool shown = false;
};

/// The end of a run as it is said to assistive technology: applied - to its image when it has one - finished for
/// work of its own, failed with why, stopped. A failure is said at once, the others politely.
struct RunEndAnnouncement
{
    QString text;
    bool assertive = false;
};

/// The notice a run's end shows: its text, its detail, what its action is and does, and the window it is shown in.
struct RunEndNotice
{
    enum class Action : std::uint8_t
    {
        /// Shows the task.
        ShowTask,
        /// Undoes what the run applied to its image.
        Undo
    };

    enum class Where : std::uint8_t
    {
        /// The main window's notices.
        MainWindow,
        /// The notices of the window a floating task's page is in.
        TaskWindow
    };

    QString text;
    QString detail;
    QString actionText;
    Action action = Action::ShowTask;
    Where where = Where::MainWindow;
};

/// How a run's end is said to assistive technology; none when the change is not a run that ended.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::optional<RunEndAnnouncement>
runEndAnnouncement(const an::ui::ProcessRunState& before, const an::ui::ProcessRunState& now,
                   const RunEndSubject& subject);

/// The notice a run's end shows, when it shows one: work of its own that ended while another place is shown is said
/// where the person is - finished, failed or stopped, with its image as the detail and Show; a run that applied
/// something to an image, on a page, is said applied with the time it took and Undo, in the window its page is in.
///
/// @param seconds how long the run took.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::optional<RunEndNotice> runEndNotice(const an::ui::ProcessRunState& before,
                                                                               const an::ui::ProcessRunState& now,
                                                                               const RunEndSubject& subject,
                                                                               double seconds);

/// What images that landed say, said once for all of them: one names itself and the workspace it is in; several are
/// counted, in their workspace when they share one.
///
/// @param names the images' names, the first landed first; not empty.
/// @param workspace the name of the workspace they are in when they share one; empty when they do not.
[[nodiscard]] AFTERNIGHTSHELLCORE_API QString landedText(const QStringList& names, const QString& workspace);

} // namespace an::ui::shell

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "tasks/RunEndNotices.h"

#include <QCoreApplication>

namespace an::ui::shell
{

namespace
{

[[nodiscard]] QString said(const char* text)
{
    return QCoreApplication::translate("an::ui::shell::RunEndNotices", text);
}

using Phase = an::ui::ProcessRunState::Phase;

} // namespace

std::optional<RunEndAnnouncement> runEndAnnouncement(const an::ui::ProcessRunState& before,
                                                     const an::ui::ProcessRunState& now, const RunEndSubject& subject)
{
    if (!before.running() || !now.ended())
    {
        return std::nullopt;
    }
    RunEndAnnouncement announcement;
    if (now.phase == Phase::Succeeded)
    {
        announcement.text = subject.ownWork
                                ? said("%1 finished").arg(subject.displayName)
                                : (subject.targetName.isEmpty()
                                       ? said("%1 applied").arg(subject.displayName)
                                       : said("%1 applied to %2").arg(subject.displayName, subject.targetName));
    }
    else if (now.phase == Phase::Failed)
    {
        announcement.text = now.text.isEmpty() ? said("%1 failed").arg(subject.displayName)
                                               : said("%1 failed: %2").arg(subject.displayName, now.text);
        announcement.assertive = true;
    }
    else
    {
        announcement.text = said("%1 stopped").arg(subject.displayName);
    }
    return announcement;
}

std::optional<RunEndNotice> runEndNotice(const an::ui::ProcessRunState& before, const an::ui::ProcessRunState& now,
                                         const RunEndSubject& subject, const double seconds)
{
    if (!before.running() || !now.ended())
    {
        return std::nullopt;
    }
    if (subject.ownWork)
    {
        // Said where the person is when another place is shown; its own page says how it ended.
        if (subject.presentation != TaskPresentation::Page || subject.shown)
        {
            return std::nullopt;
        }
        RunEndNotice notice;
        notice.text = now.phase == Phase::Succeeded
                          ? said("%1 finished").arg(subject.displayName)
                          : (now.phase == Phase::Failed ? said("%1 failed").arg(subject.displayName)
                                                        : said("%1 stopped").arg(subject.displayName));
        notice.detail = subject.targetName;
        notice.actionText = said("Show");
        notice.action = RunEndNotice::Action::ShowTask;
        return notice;
    }
    // A page's run that succeeded is said where the person sees it: in the main window, or in a floating task's own
    // window.
    const bool floatingPage = subject.presentation == TaskPresentation::Window && subject.hasPage;
    if (now.phase != Phase::Succeeded || (subject.presentation != TaskPresentation::Page && !floatingPage))
    {
        return std::nullopt;
    }
    RunEndNotice notice;
    notice.text = said("%1 applied").arg(subject.displayName);
    notice.detail = QStringLiteral("%1 s").arg(seconds, 0, 'f', 1);
    notice.actionText = said("Undo");
    notice.action = RunEndNotice::Action::Undo;
    notice.where = floatingPage ? RunEndNotice::Where::TaskWindow : RunEndNotice::Where::MainWindow;
    return notice;
}

QString landedText(const QStringList& names, const QString& workspace)
{
    if (names.size() == 1)
    {
        return said("%1 opened in %2").arg(names.front(), workspace);
    }
    if (workspace.isEmpty())
    {
        return said("%1 images opened").arg(static_cast<qulonglong>(names.size()));
    }
    return said("%1 images opened in %2").arg(QString::number(static_cast<qulonglong>(names.size())), workspace);
}

} // namespace an::ui::shell

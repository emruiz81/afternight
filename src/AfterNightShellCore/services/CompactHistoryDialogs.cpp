// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "services/CompactHistoryDialogs.h"

#include "core/ApplicationCore.h"
#include "projects/ProjectHistoryBinder.h"
#include "projects/ProjectService.h"

#include <QFileInfo>
#include <QPointer>
#include <QWidget>

namespace an::ui::shell
{

std::vector<an::ui::CompactHistoryImage> compactableHistories(const ProjectStorageReport& report)
{
    std::vector<an::ui::CompactHistoryImage> images;
    for (const ProjectImageStorage& image : report.images)
    {
        if (image.steps > 0u || image.detachedBytes > 0u)
        {
            images.push_back(an::ui::CompactHistoryImage{image.imageId, QFileInfo(image.path).fileName(), image.steps,
                                                         image.historyBytes, image.detachedBytes});
        }
    }
    return images;
}

an::ui::CompactHistoryDialog* makeCompactHistoryDialog(ApplicationCore& core, const ProjectStorageReport& report,
                                                       QWidget* const parent)
{
    ProjectHistoryBinder& binder = core.projectHistory();
    // The histories no image lists - an image removed from the project, a record that gave way - are counted in the
    // storage and in the question a heavy history asks: the dialog offers them, or nothing would ever free them.
    an::ui::CompactHistoryUnlisted unlisted;
    unlisted.bytes = report.unlistedHistoryBytes;
    unlisted.remove = [&core, asker = QPointer<QWidget>(parent),
                       names = report.unlistedHistories](std::function<void(std::uint64_t)> done) {
        if (asker.isNull())
        {
            return;
        }
        core.projects().removeUnlistedHistories(*asker, names, std::move(done));
    };
    auto* const dialog = new an::ui::CompactHistoryDialog(
        compactableHistories(report),
        [&binder](const QString& imageId, const an::ui::history::HistoryCompaction& what,
                  an::ui::CompactHistoryDialog::Done done) { binder.planCompaction(imageId, what, std::move(done)); },
        [&binder](const QString& imageId, const an::ui::history::HistoryCompaction& what,
                  an::ui::CompactHistoryDialog::Done done) { binder.compact(imageId, what, std::move(done)); },
        std::move(unlisted), parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    return dialog;
}

} // namespace an::ui::shell

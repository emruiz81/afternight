// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "projects/ProjectStorage.h"

#include "core/ApplicationCore.h"
#include "projects/ProjectHistoryBinder.h"
#include "projects/ProjectService.h"

#include "controls/IAppContext.h"
#include "controls/settings/ProjectSettings.h"

#include <QFileInfo>
#include <QPointer>
#include <QWidget>

namespace an::ui::shell
{

std::optional<HeavyHistoryQuestion> heavyHistoryQuestion(const ProjectStorageReport& report,
                                                         an::ui::IGlobalSettingsProvider* const settings)
{
    const an::ui::ProjectSettings stored =
        an::ui::readProjectSettings([settings](const QString& key, const QString& fallback) {
            return settings != nullptr ? settings->select(key, fallback) : fallback;
        });
    const std::uint64_t history = report.historyBytes + report.unlistedHistoryBytes;
    const std::uint64_t threshold = static_cast<std::uint64_t>(stored.compactAskThresholdGb) * 1000u * 1000u * 1000u;
    if (history <= threshold)
    {
        return std::nullopt;
    }
    return HeavyHistoryQuestion{history, stored.compactAskThresholdGb};
}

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

bool intermediateFramesInUse(const std::vector<OpenIntegration>& open)
{
    return !integrationJobsUnderway(open).empty();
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

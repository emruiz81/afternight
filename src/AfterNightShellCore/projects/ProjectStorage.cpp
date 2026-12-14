// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "projects/ProjectStorage.h"

#include "projects/ProjectService.h"

#include "controls/IAppContext.h"
#include "controls/settings/ProjectSettings.h"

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

bool intermediateFramesInUse(const std::vector<OpenIntegration>& open)
{
    return !integrationJobsUnderway(open).empty();
}

bool intermediateFramesInUse(const OpenProcessRegistry& open)
{
    return intermediateFramesInUse(openIntegrations(open)) || integrationLiteRunning(open);
}

} // namespace an::ui::shell

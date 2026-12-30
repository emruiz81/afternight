// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The lights a group is normalized to, for the manifest and for the stages of a run.

#include "stdafx.hpp"
#include "NormalizationReferences.h"

#include "processes/ImageIntegration/core/NormalizationOptionParsing.h"
#include "processes/core/RegistrationMetricsStateLoader.h"

#include <AfterNightPlatform/Logging.h>

#include <QFileInfo>
#include <QStringList>

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace ImageIntegration
{

namespace
{

[[nodiscard]] bool normalizesLocally(const StackingSettings& settings)
{
    return settings.normalizationMode == NormalizationMode::Local && settings.localNormalization.enabled;
}

/// What the registration recorded of a group's lights, by their identity; empty when it recorded nothing readable.
[[nodiscard]] std::unordered_map<QString, FrameQualityMetrics>
metricsRecordedOf(const WorkflowManifest::IntegrationGroup& group, const RecordedRegistrationMetrics& recorded)
{
    std::unordered_map<QString, FrameQualityMetrics> metrics;
    const QString registrationKey = group.registrationGroupKey.toString();
    if (registrationKey.trimmed().isEmpty() || !recorded.settingsVersion.has_value() ||
        !QFileInfo::exists(recorded.databasePath))
    {
        return metrics;
    }
    an::ui::RegistrationMetricsStateLoader loader(recorded.databasePath,
                                                  QStringLiteral("NormalizationReferenceMetrics"), recorded.counters);
    std::vector<an::ui::RegistrationMetricRecord> records;
    QString error;
    if (!loader.open(&error) || !loader.loadMetricRecords(registrationKey, *recorded.settingsVersion, records, &error))
    {
        LOG_WARNING("Normalization reference selection: group='{}' the registration's metrics could not be read: {}",
                    group.groupKey.toString().toStdString(), error.toStdString());
        return metrics;
    }
    for (const auto& record : records)
    {
        metrics.insert_or_assign(record.frameId.identityKey(), record.metrics);
    }
    return metrics;
}

[[nodiscard]] QString fileNames(const std::vector<FrameId>& lights)
{
    QStringList names;
    for (const FrameId& light : lights)
    {
        names << QFileInfo(light.canonicalPath()).fileName();
    }
    return names.join(QStringLiteral(", "));
}

} // namespace

bool normalizationReferenceNamedByHand(const StackingSettings& settings)
{
    return settings.normalizationReferenceMode == NormalizationReferenceMode::Manual &&
           !settings.manualNormalizationReference.trimmed().isEmpty();
}

std::size_t automaticNormalizationReferenceCount(const StackingSettings& settings)
{
    if (!normalizesLocally(settings) ||
        !isIntegrateBestFramesLocalNormReferenceStrategy(settings.localNormalization.referenceStrategy.trimmed()))
    {
        return 1u;
    }
    return static_cast<std::size_t>((std::max)(1, settings.localNormalization.maxIntegratedFrames));
}

std::vector<FrameId>
rankNormalizationReferences(const std::vector<FrameId>& lights, const StackingSettings& settings,
                            const std::function<std::optional<FrameQualityMetrics>(const FrameId&)>& getMetrics,
                            const std::function<QString(const FrameId&)>& getFilter)
{
    std::vector<FrameId> byQuality = rankFramesByQualityScore(lights, getMetrics, getFilter);
    if (byQuality.empty() || !normalizesLocally(settings))
    {
        return byQuality;
    }
    const LocalNormEvaluationCriteria criteria =
        parseLocalNormEvaluationCriteria(settings.localNormalization.evaluationCriteria);
    if (criteria == LocalNormEvaluationCriteria::QualityScore ||
        criteria == LocalNormEvaluationCriteria::PsfSignalWeight)
    {
        return byQuality;
    }

    std::vector<std::pair<FrameId, double>> scored;
    scored.reserve(lights.size());
    for (const FrameId& light : lights)
    {
        const std::optional<FrameQualityMetrics> metrics = getMetrics(light);
        if (!metrics.has_value() || !metrics->succeeded)
        {
            continue;
        }
        // No metric states a light's median or its M star, so those two rank by the quality score too.
        double score = frameQualityScore(*metrics);
        if (criteria == LocalNormEvaluationCriteria::PsfSnr)
        {
            score = metrics->snr;
        }
        else if (criteria == LocalNormEvaluationCriteria::StarCount)
        {
            score = static_cast<double>(metrics->stars);
        }
        scored.emplace_back(light, score);
    }
    if (scored.empty())
    {
        return byQuality;
    }
    std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) {
        return a.second == b.second ? a.first < b.first : a.second > b.second;
    });
    std::vector<FrameId> ranked;
    ranked.reserve(scored.size());
    for (const auto& [light, score] : scored)
    {
        ranked.push_back(light);
    }
    return ranked;
}

GroupNormalizationReferences normalizationReferencesAmong(const WorkflowManifest::IntegrationGroup& group,
                                                          const std::vector<FrameId>& lights,
                                                          const RecordedRegistrationMetrics& recorded)
{
    std::unordered_set<QString> read;
    for (const FrameId& light : lights)
    {
        read.insert(light.identityKey());
    }

    GroupNormalizationReferences references;
    for (const FrameId& named : group.normalizationReferenceFrames)
    {
        (read.contains(named.identityKey()) ? references.used : references.notRead).push_back(named);
    }
    if (!references.used.empty() || lights.empty() ||
        (!references.notRead.empty() && normalizationReferenceNamedByHand(group.stacking)))
    {
        return references;
    }

    if (!references.notRead.empty())
    {
        // Ranked among all the group's lights, as the manifest ranks them once they are measured: a light's quality is
        // scored against the others', so leaving some out would score it differently. The lights of a group share its
        // filter, so none is stated.
        const std::unordered_map<QString, FrameQualityMetrics> metrics = metricsRecordedOf(group, recorded);
        const std::vector<FrameId> ranked = rankNormalizationReferences(
            group.lightFiles, group.stacking,
            [&metrics](const FrameId& light) {
                const auto found = metrics.find(light.identityKey());
                return found != metrics.end() ? std::optional<FrameQualityMetrics>(found->second) : std::nullopt;
            },
            [](const FrameId&) { return QString(); });
        const std::size_t count = automaticNormalizationReferenceCount(group.stacking);
        for (const FrameId& light : ranked)
        {
            if (references.used.size() < count && read.contains(light.identityKey()))
            {
                references.used.push_back(light);
            }
        }
    }
    if (references.used.empty())
    {
        references.used.push_back(*std::min_element(lights.begin(), lights.end()));
    }
    return references;
}

QString normalizationReferencesNotReadText(const GroupNormalizationReferences& references)
{
    return QStringLiteral("Normalization reference not in the stack: %1. The group is normalized to %2.")
        .arg(fileNames(references.notRead), fileNames(references.used));
}

} // namespace ImageIntegration

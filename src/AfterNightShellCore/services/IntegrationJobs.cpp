// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "services/IntegrationJobs.h"

#include "projects/ProjectDocument.h"
#include "projects/ProjectService.h"
#include "services/OpenProcessRegistry.h"

#include "controls/TopLevelProcessBaseControl.h"
#include "processes/ImageIntegration/ImageIntegrationProcess.h"
#include "processes/ImageIntegrationLiteProcess.h"
#include "processes/ImageIntegration/ui_models/IntegrationJobsModel.h"

#include <QDir>

namespace an::ui::shell
{

std::vector<OpenIntegration> openIntegrations(const OpenProcessRegistry& open)
{
    std::vector<OpenIntegration> found;
    for (TopLevelProcessBaseControl* const process : open.snapshot())
    {
        if (auto* const integration = dynamic_cast<ImageIntegrationProcess*>(process))
        {
            found.push_back(OpenIntegration{.process = process,
                                            .databasePath = integration->sessionDatabasePath(),
                                            .session = integration->sessionName(),
                                            .run = integration->runState(),
                                            .runProjectFolder = integration->runProject().has_value()
                                                                    ? integration->runProject()->folder
                                                                    : QString()});
        }
    }
    return found;
}

bool integrationLiteRunning(const OpenProcessRegistry& open)
{
    for (TopLevelProcessBaseControl* const process : open.snapshot())
    {
        if (dynamic_cast<ImageIntegrationLiteProcess*>(process) != nullptr && process->runState().running())
        {
            return true;
        }
    }
    return false;
}

bool isImageIntegration(const TopLevelProcessBaseControl* const process)
{
    return dynamic_cast<const ImageIntegrationProcess*>(process) != nullptr;
}

std::optional<std::size_t> integrationHolding(const std::vector<OpenIntegration>& open, const QString& databasePath,
                                              const QString& session)
{
    for (std::size_t index = 0; index < open.size(); ++index)
    {
        if (open[index].session == session &&
            ImageIntegration::sameSessionDatabase(open[index].databasePath, databasePath))
        {
            return index;
        }
    }
    return std::nullopt;
}

std::vector<IntegrationJobPlace> integrationJobPlaces(const QString& applicationDatabase,
                                                      const ProjectService& projects)
{
    std::vector<IntegrationJobPlace> places;
    places.push_back(IntegrationJobPlace{applicationDatabase, {}});
    if (const ProjectDocument* const project = projects.current())
    {
        const QString database = QDir(projects.currentFolder())
                                     .filePath(QString::fromLatin1(kProjectIntegrationFolder) + QLatin1Char('/') +
                                               QString::fromLatin1(ImageIntegration::kSessionDatabaseFileName));
        places.push_back(IntegrationJobPlace{database, project->name});
    }
    return places;
}

std::vector<IntegrationJobUnderway> integrationJobsUnderway(const std::vector<OpenIntegration>& open)
{
    std::vector<IntegrationJobUnderway> underway;
    for (const OpenIntegration& integration : open)
    {
        if (integration.run.running())
        {
            underway.push_back(IntegrationJobUnderway{integration.databasePath, integration.session,
                                                      integration.run.text, integration.run.progress});
        }
    }
    return underway;
}

bool openIntegrationJob(TopLevelProcessBaseControl& integration, const QString& databasePath, const QString& session)
{
    auto* const process = dynamic_cast<ImageIntegrationProcess*>(&integration);
    return process != nullptr && process->openSession(databasePath, session);
}

} // namespace an::ui::shell

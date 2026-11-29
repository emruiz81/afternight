// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "controls/settings/SettingsPages.h"

#include "controls/SettingsDialog.h"
#include "controls/settings/CatalogsDataSettingsPage.h"
#include "controls/settings/ExportSettingsPage.h"
#include "controls/settings/ExternalToolsSettingsPage.h"
#include "controls/settings/GeneralSettingsPage.h"
#include "controls/settings/InterfaceSettingsPage.h"
#include "controls/settings/LoggingSettingsPage.h"
#include "controls/settings/PlateSolvingSettingsPage.h"
#include "controls/settings/ProcessingSettingsPage.h"
#include "controls/settings/ProjectsSettingsPage.h"
#include "controls/settings/RawImageSettingsPage.h"

namespace an::ui
{

SettingsSearchScope settingsSearchScopeOf(const SettingsPagesOptions& options)
{
    return SettingsSearchScope{.shellChoice = options.shells.size() > 1,
                               .menuBarChoice = static_cast<bool>(options.keepMenuBarShown)};
}

void addSettingsPages(SettingsDialog& dialog, GlobalSettingsPersistence* settings, const SettingsPagesOptions& options)
{
    dialog.setSearchScope(settingsSearchScopeOf(options));
    auto* const interfacePage = new InterfaceSettingsPage(settings, &dialog);
    interfacePage->setAvailableShells(options.shells);
    if (options.keepMenuBarShown)
    {
        interfacePage->setMenuBarKeeper(options.keepMenuBarShown);
    }

    dialog.addPage(new GeneralSettingsPage(settings, &dialog));
    dialog.addPage(new ProjectsSettingsPage(settings, &dialog));
    dialog.addPage(interfacePage);
    dialog.addPage(new ProcessingSettingsPage(settings, &dialog));
    dialog.addPage(new RawImageSettingsPage(settings, &dialog));
    dialog.addPage(new PlateSolvingSettingsPage(settings, &dialog));
    dialog.addPage(new CatalogsDataSettingsPage(settings, &dialog));
    dialog.addPage(new ExportSettingsPage(settings, &dialog));
    dialog.addPage(new ExternalToolsSettingsPage(settings, &dialog));
    dialog.addPage(new LoggingSettingsPage(settings, &dialog));
}

} // namespace an::ui

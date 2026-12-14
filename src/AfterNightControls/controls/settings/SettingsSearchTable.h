// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The Settings dialog's pages as a search reads them, without making a page: each page's title and search words, as
/// the page answers them, and its rows - every labelled field and every check box it shows, with the section it sits
/// in. The command palette finds a setting through it; the shell core's suite holds it to the pages themselves.

#include "AfterNightControlsExport.h"

#include <QString>
#include <QStringList>

#include <vector>

namespace an::ui
{

/// A row of a settings page: a field's label without its colon, or a check box's text.
struct SettingsSearchRow
{
    QString label;
    QString section; ///< The title of the group the row sits in; empty for none.

    [[nodiscard]] bool operator==(const SettingsSearchRow&) const = default;
};

/// A settings page as a search reads it.
struct SettingsSearchPage
{
    QString title; ///< As `SettingsPage::pageTitle()` answers it, which the dialog opens a page by.
    QStringList keywords; ///< As `SettingsPage::searchKeywords()` answers them.
    std::vector<SettingsSearchRow> rows; ///< In the order the page makes them.

    [[nodiscard]] bool operator==(const SettingsSearchPage&) const = default;
};

/// What the pages show that the application decides: the Interface page's Shell row with two shells or more to choose
/// among, and its menu bar row where the shell shows its menu bar on Alt. A row and a search word a page does not show
/// are not in the table.
struct SettingsSearchScope
{
    bool shellChoice = false;
    bool menuBarChoice = false;

    [[nodiscard]] bool operator==(const SettingsSearchScope&) const = default;
};

/// The pages of the Settings dialog, in the order the dialog lists them, as they show in `scope`, for the command
/// palette. The dialog's search finds a page by its rows here too.
[[nodiscard]] AFTERNIGHTCONTROLS_API std::vector<SettingsSearchPage>
settingsSearchPages(const SettingsSearchScope& scope);

} // namespace an::ui

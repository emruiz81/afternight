// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The stars a persisted star profile holds, as the engine's detected-star records: the profile's fitted point-spread
/// functions as they are.
///
/// The profiled recombination paints its mask from a profile a person chose, not from a detection of its own, so the
/// profile's stars have to become what the engine's mask painter reads. A profile carries the fit the engine's detector
/// produced - centre, widths, angle, amplitude, background - and maps field for field.
#pragma once

#include "AfterNightProcessesExport.h"

#include "controls/StarFilter.h"

#include <AfterNightEngine/Core/Result.h>
#include <AfterNightEngine/Interop/StarProfileDocument.h>

#include <string_view>

namespace an
{
class ExecutionContext;
} // namespace an

namespace process_utils
{

/// The stars of a profile as detected-star records, in the profile's order.
///
/// @param profile the profile.
/// @return the list; empty for a profile holding no star.
[[nodiscard]] AFTERNIGHTPROCESSES_API an::ui::StarList starsOfProfile(const an::StarProfileDocument& profile);

/// Reads a star profile file and converts its stars.
///
/// @param execution the operation the read belongs to.
/// @param path the file's path.
/// @return the list; or what the read refused.
[[nodiscard]] AFTERNIGHTPROCESSES_API an::Result<an::ui::StarList>
readProfileStars(const an::ExecutionContext& execution, std::string_view path);

} // namespace process_utils

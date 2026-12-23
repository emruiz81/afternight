// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The largest image a process's size field offers: one limit for every width, height and position a dialog shows or
/// asks for in pixels - the resamplers', the crop's and the rotation's area, a new Pixel Math image's.

#pragma once

#include <limits>

namespace an::ui::processes
{

/// The largest width or height, in pixels, a size field of a process offers, and the largest position in one: the
/// largest a spin box holds. A readout then shows the size of any image the engine reads, and a step records the size
/// a run writes; a lower limit once cut both at 100,000. A size the engine cannot make, it refuses itself.
inline constexpr int kMaximumImageSide = std::numeric_limits<int>::max();

} // namespace an::ui::processes

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// AfterNightEngine - the formulas of the named blend modes that more than one operation evaluates.
//
// `BlendMode.cpp` evaluates every named mode; an operation that composes one of them inside a walk of its own - the
// star recombination's screen - calls the same function, so the two cannot come to disagree.

#pragma once

namespace an
{

/// The named blend modes' formulas shared by the operations that evaluate them.
namespace blend_detail
{

/// `BlendMode::Screen`: one less the product of the two complements.
[[nodiscard]] constexpr double screenSample(double base, double blend) noexcept
{
    return 1.0 - (1.0 - base) * (1.0 - blend);
}

} // namespace blend_detail

} // namespace an

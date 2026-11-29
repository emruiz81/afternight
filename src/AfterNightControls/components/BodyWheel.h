// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The wheel in a body that scrolls: over a field that does not have the focus it scrolls the body, so a field does not
/// change unseen as the body slides under the pointer.

#include "AfterNightControlsExport.h"

class QScrollArea;

namespace an::ui
{

/// Has the wheel scroll `body` over a combo box, a spin box or a slider of it that does not have the focus, rather than
/// change that field; a field with the focus takes the wheel as it always did, and a list or a table of the body
/// scrolls itself. Installed where a body is made to scroll - a window's body (`scrollWindowBody`), a process's column
/// and a full page's area - once for each; it goes with the body.
AFTERNIGHTCONTROLS_API void letTheWheelScroll(QScrollArea& body);

/// Whether the wheel scrolls `body` over its fields without the focus (`letTheWheelScroll`).
[[nodiscard]] AFTERNIGHTCONTROLS_API bool wheelScrollsTheBody(const QScrollArea& body);

} // namespace an::ui

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The image menu's non-interactive launches on the active view: a channel or conversion command's row, and the image
/// operations' non-interactive half, each of which says there is nothing to run on when no view is active.

#pragma once

#include "AfterNightProcessesExport.h"

#include "app/ImageOperationsCoordinator.h"

#include <functional>

#include <QString>

class ImageViewControl;

namespace process_utils
{
struct ChannelAction;
}

namespace an::ui
{

/// The non-interactive processes' half of the image menu's operations on the active view: duplicating it, converting a
/// sequence to SER or to an image list, the mirrors and the quarter and half turns, the negative, and converting to
/// grey or to colour. The image operations coordinator runs them once it has found the view; defined with the
/// non-interactive processes' other entry points.
///
/// @return the operations, every one set.
[[nodiscard]] AFTERNIGHTPROCESSES_API ImageOperationsCoordinator::NonInteractiveOperations
nonInteractiveImageOperations();

inline bool executeSingleImageNonInteractiveOperation(
    ImageViewControl* activeControl, const QString& errorTitle, const QString& missingSelectionMessage,
    const std::function<void(ImageViewControl*)>& operation,
    const std::function<void(const QString& title, const QString& message)>& notifyError)
{
    if (!activeControl)
    {
        if (notifyError)
        {
            notifyError(errorTitle, missingSelectionMessage);
        }
        return false;
    }

    if (operation)
    {
        operation(activeControl);
    }

    return true;
}

/// Runs a channel or conversion command - a row of `process_utils::channelActions()`, as the registry launches it -
/// over the active view's image, or over every frame of its sequence. With no active view it says there is nothing to
/// run on, titled "Convert format" for a conversion and "Extract channel" for an extraction - "the channels" of a row
/// that makes more than one image - and runs nothing.
///
/// @param action the command's row.
AFTERNIGHTPROCESSES_API void runChannelActionOnActiveView(const process_utils::ChannelAction& action);

} // namespace an::ui

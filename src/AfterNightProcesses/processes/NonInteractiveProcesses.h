// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The image menu's actions that run at once on the active view, with no window of their own: duplicating the view,
/// extracting a sequence's frame, the thirty-nine channel and conversion actions, converting a sequence's container,
/// the mirrors and turns, and converting to grey, to colour and to the negative.
///
/// Each runs its engine work on a worker and publishes on the GUI thread, and says why when it publishes nothing: a
/// failure reaches the user and the log, and only a stop the user asked for is quiet. An action over a still image
/// reads the view's image under a lease; one over a sequence takes the view for the run, shows a progress window whose
/// Cancel stops it, reads every frame through the sequence's frame reader and writes a new sequence that is published
/// whole or not at all. An extraction and a conversion open new views beside the view; an in-place action becomes a
/// step of the view's history before the view shows it.
#pragma once

#include "AfterNightProcessesExport.h"

class ImageViewControl;

namespace process_utils
{
struct ChannelAction;
}

class AFTERNIGHTPROCESSES_API NonInteractiveProcesses
{
public:
    /// Opens a copy of the view's image, or the view's sequence opened again from its file, in a new view.
    static void duplicateImage(ImageViewControl* control);

    /// Opens the frame a sequence view shows as a still image in a new view.
    static void extractFrame(ImageViewControl* control);

    /// Runs a channel or conversion action over the view's image, or over every frame of its sequence, and opens what
    /// it makes in new views beside it.
    ///
    /// @param control the view.
    /// @param action the action's row of `process_utils::channelActions()`.
    static void runChannelAction(ImageViewControl* control, const process_utils::ChannelAction& action);

    /// Writes a sequence view's frames into a SER file, or an image list, and shows that sequence in the view.
    static void convertToSERSequence(ImageViewControl* control);
    static void convertToImageListSequence(ImageViewControl* control);

    static void horizontalMirror(ImageViewControl* control);
    static void verticalMirror(ImageViewControl* control);

    static void rotate180Degree(ImageViewControl* control);
    static void rotate90DegreeRight(ImageViewControl* control);
    static void rotate90DegreeLeft(ImageViewControl* control);

    static void convertToGrayscale(ImageViewControl* control);
    static void convertToRGB(ImageViewControl* control);
    static void negativeTransformation(ImageViewControl* control);
};

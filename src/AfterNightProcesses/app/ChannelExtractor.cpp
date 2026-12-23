// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "app/ChannelExtractor.h"

#include "processes/ChannelActions.h"
#include "processes/NonInteractiveProcesses.h"
#include "processes/ProcessCommonUtils.h"

namespace an::ui
{

void runChannelActionOnActiveView(const process_utils::ChannelAction& action)
{
    const bool conversion = action.kind == process_utils::ChannelActionKind::Convert;
    const QString title = conversion ? QStringLiteral("Convert format") : QStringLiteral("Extract channel");
    const QString missing = conversion ? QStringLiteral("No selected image or sequence to convert")
                            : process_utils::channelActionImageCount(action) > 1u
                                ? QStringLiteral("No selected image or sequence to extract the channels from")
                                : QStringLiteral("No selected image or sequence to extract the channel from");
    executeSingleImageNonInteractiveOperation(
        process_utils::currentSubjectViewControl(), title, missing,
        [&action](ImageViewControl* control) { NonInteractiveProcesses::runChannelAction(control, action); },
        [](const QString& errorTitle, const QString& errorMessage) {
            process_utils::notifyErrorMessage(process_utils::currentMainWindow(), errorTitle, errorMessage);
        });
}

ImageOperationsCoordinator::NonInteractiveOperations nonInteractiveImageOperations()
{
    ImageOperationsCoordinator::NonInteractiveOperations operations;
    operations.duplicateImage = [](ImageViewControl* control) { NonInteractiveProcesses::duplicateImage(control); };
    operations.convertToSERSequence = [](ImageViewControl* control) {
        NonInteractiveProcesses::convertToSERSequence(control);
    };
    operations.convertToImageListSequence = [](ImageViewControl* control) {
        NonInteractiveProcesses::convertToImageListSequence(control);
    };
    operations.horizontalMirror = [](ImageViewControl* control) { NonInteractiveProcesses::horizontalMirror(control); };
    operations.verticalMirror = [](ImageViewControl* control) { NonInteractiveProcesses::verticalMirror(control); };
    operations.rotate180Degree = [](ImageViewControl* control) { NonInteractiveProcesses::rotate180Degree(control); };
    operations.rotate90DegreeRight = [](ImageViewControl* control) {
        NonInteractiveProcesses::rotate90DegreeRight(control);
    };
    operations.rotate90DegreeLeft = [](ImageViewControl* control) {
        NonInteractiveProcesses::rotate90DegreeLeft(control);
    };
    operations.negativeTransformation = [](ImageViewControl* control) {
        NonInteractiveProcesses::negativeTransformation(control);
    };
    operations.convertToGrayscale = [](ImageViewControl* control) {
        NonInteractiveProcesses::convertToGrayscale(control);
    };
    operations.convertToRGB = [](ImageViewControl* control) { NonInteractiveProcesses::convertToRGB(control); };
    return operations;
}

} // namespace an::ui

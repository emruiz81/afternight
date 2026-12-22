// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The launcher's entry point into each process: the member that opens a process's window on the active view, or
/// a top-level window, and the non-interactive extraction of a sequence frame.
///
/// Each needs its process's header, so this unit compiles only with every process - with the processes library
/// whole. The launcher's guards, which read the descriptor a launcher acts for, are `app/ProcessLauncher.cpp`.
#include "stdafx.hpp"

#include "app/ProcessLauncher.h"

#include "controls/IAppContext.h"
#include "controls/ImageViewControl.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "controls/ProcessPresentation.h"
#include "controls/ProcessLaunchScope.h"

#include "processes/ProcessCommonUtils.h"

#include "processes/AdjustBrightnessAndContrastProcess.h"
#include "processes/AdjustHSLProcess.h"
#include "processes/AdjustLChProcess.h"
#include "processes/ArcSinhStretchProcess.h"
#include "processes/AutoGradientRemovalProcess.h"
#include "processes/BandingReductionProcess.h"
#include "processes/BackgroundExtractionProcess.h"
#include "processes/BackgroundNeutralizationProcess.h"
#include "processes/BilateralFilterProcess.h"
#include "processes/BinarizeProcess.h"
#include "processes/CFAIntegerResampleProcess.h"
#include "processes/ChannelCompositionProcess.h"
#include "processes/CLAHEProcess.h"
#include "processes/ColorCalibrationProcess.h"
#include "processes/ColorizeProcess.h"
#include "processes/ColorSaturationProcess.h"
#include "processes/CosmeticCorrectionProcess.h"
#include "processes/CropProcess.h"
#include "processes/CurvesTransformationProcess.h"
#include "processes/DarkStructureEnhanceProcess.h"
#include "processes/DeepSNRProcess.h"
#include "processes/DebayerProcess.h"
#include "processes/ExposureCorrectionProcess.h"
#include "processes/ExtractSequenceProcess.h"
#include "processes/GammaCorrectionProcess.h"
#include "processes/GaussianBlurProcess.h"
#include "processes/GHTransformationProcess.h"
#include "processes/HighPassFilterProcess.h"
#include "processes/HistogramTransformationProcess.h"
#include "processes/ImageBlendProcess.h"
#include "processes/ImageCalibrationProcess.h"
#include "processes/ImageCompareProcess.h"
#include "processes/ImageIntegration/ImageIntegrationProcess.h"
#include "processes/ImageIntegration/model/IntegrationDataModel.h"
#include "processes/ImageIntegrationLiteProcess.h"
#include "processes/ImageListAnalyzerProcess.h"
#include "processes/ImageRegistrationProcess.h"
#include "processes/ImageStackingProcess.h"
#include "processes/IntegerResampleProcess.h"
#include "processes/LinearMatchProcess.h"
#include "processes/LocalContrastEnhancementProcess.h"
#include "processes/LRGBCombinationProcess.h"
#include "processes/MaskDrawingProcess.h"
#include "processes/MedianFilterProcess.h"
#include "processes/MergeCFAProcess.h"
#include "processes/MorphologicalTransformationProcess.h"
#include "processes/MultiscaleLinearProcess.h"
#include "processes/NLBayesProcess.h"
#include "processes/NBColorMapperProcess.h"
#include "processes/NBRGBCombinationProcess.h"
#include "processes/NoiseGeneratorProcess.h"
#include "processes/NonInteractiveProcesses.h"
#include "processes/NarrowbandPaletteComposerProcess.h"
#include "processes/PixelMathProcess.h"
#include "processes/PhotometricColorCalibration/PhotometricColorCalibrationProcess.h"
#include "processes/RangeSelectionProcess.h"
#include "processes/ResizeProcess.h"
#include "processes/RotateProcess.h"
#include "processes/SCNRProcess.h"
#include "processes/SplitCFAProcess.h"
#include "processes/StarReductionProcess.h"
#include "processes/StarMaskProcess.h"
#include "processes/StarProfilerProcess.h"
#include "processes/SpectrophotometricColorCalibration/SpectrophotometricColorCalibrationProcess.h"
#include "processes/StarnetProcess.h"
#include "processes/StarmaskRecombinationProcess.h"
#include "processes/StatisticalStretch.h"
#include "processes/TotalVariationDenoiseProcess.h"
#include "processes/UnsharpMaskProcess.h"

namespace an::ui
{

/// The descriptors of the processes another process opens: Star Reduction opens StarNet, Image Integration Lite opens
/// Image Integration, Image List Analyzer hands files to the three standalone tools.
constexpr char kStarnetDescriptor[] = "star_object.actionStarnet";
constexpr char kImageIntegrationDescriptor[] = "multi_image_stacking.actionImage_Integration";

/// The descriptors of the standalone tools Image List Analyzer hands files to.
constexpr char kImageRegistrationDescriptor[] = "multi_image_stacking.actionImage_Registration";
constexpr char kImageStackingDescriptor[] = "multi_image_stacking.actionImage_Stacking";
constexpr char kImageCalibrationDescriptor[] = "sensor_calibration.actionImage_Calibration";

#define LAUNCH_SINGLE_IMAGE_PROCESS(PROCESS_TYPE)            \
    launchSingleImageProcess([](ImageViewControl* control) { \
        auto* process = new PROCESS_TYPE(control);           \
        process->show();                                     \
    })

#define LAUNCH_TOP_LEVEL_WITH_APP(PROCESS_TYPE)                               \
    launchTopLevelProcess([]() {                                              \
        auto* process = new PROCESS_TYPE(process_utils::currentMainWindow()); \
        process->show();                                                      \
    })

void ProcessLauncher::extractSequence() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ExtractSequenceProcess);
}

void ProcessLauncher::executeExtractFrame() const
{
    auto* control = process_utils::currentSubjectViewControl();
    if (!control)
    {
        if (auto* dialogService = process_utils::currentDialogService())
        {
            dialogService->notifyErrorMessage(process_utils::currentMainWindow(), QStringLiteral("Extract frame error"),
                                              QStringLiteral("No selected sequence"));
        }
        return;
    }

    NonInteractiveProcesses::extractFrame(control);
}

void ProcessLauncher::adjustBrightnessAndContrast() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(AdjustBrightnessAndContrastProcess);
}

void ProcessLauncher::gammaCorrection() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(GammaCorrectionProcess);
}

void ProcessLauncher::exposureCorrection() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ExposureCorrectionProcess);
}

void ProcessLauncher::adjustHSL() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(AdjustHSLProcess);
}

void ProcessLauncher::adjustLCh() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(AdjustLChProcess);
}

void ProcessLauncher::arcSinhStretch() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ArcSinhStretchProcess);
}

void ProcessLauncher::histogramTransformation() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(HistogramTransformationProcess);
}

void ProcessLauncher::generalizedHyperbolicTransformation() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(GHTransformationProcess);
}

void ProcessLauncher::curvesTransformation() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(CurvesTransformationProcess);
}

void ProcessLauncher::starnet() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(StarnetProcess);
}

void ProcessLauncher::openIntegratedStarlessGeneration(ImageViewControl* target,
                                                       std::function<void(ImageViewControl*)> onStarless)
{
    if (target == nullptr)
    {
        return;
    }
    // Made inside StarNet's launch, so it is StarNet's task as its menu entry opens it: a page, with its guide page.
    const process_registry::ProcessDescriptor* const descriptor =
        process_registry::ProcessRegistry::instance().find(kStarnetDescriptor);
    std::optional<ProcessLaunchScope> scope;
    if (descriptor != nullptr)
    {
        scope.emplace(*descriptor);
    }
    auto* process = new StarnetProcess(target);
    process->configureIntegratedStarlessGeneration(std::move(onStarless));
    process->show();
}

bool ProcessLauncher::openImageIntegrationWith(const QJsonObject& setup, const QString& projectName)
{
    const process_registry::ProcessDescriptor* const descriptor =
        process_registry::ProcessRegistry::instance().find(kImageIntegrationDescriptor);
    IAppContext* const context = appContext();
    if (descriptor != nullptr && descriptor->single_instance && context != nullptr &&
        context->getProcessRegistry() != nullptr)
    {
        // Kept at one at a time: the one open is shown as a launch shows it, and keeps the setup it holds.
        if (TopLevelProcessBaseControl* const open =
                context->getProcessRegistry()->openInstanceOf(kImageIntegrationDescriptor))
        {
            IProcessPresenter* const presenter = context->getProcessPresenter();
            if (presenter == nullptr || !presenter->present(*open))
            {
                open->show();
                open->raise();
                open->activateWindow();
            }
            return false;
        }
    }
    // Made inside Image Integration's launch, so it is its task as its menu entry opens it.
    std::optional<ProcessLaunchScope> scope;
    if (descriptor != nullptr)
    {
        scope.emplace(*descriptor);
    }
    auto* process = new ImageIntegrationProcess(process_utils::currentMainWindow());
    if (IntegrationDataModel* const model = process->model())
    {
        model->fromJson(setup);
    }
    process->setProjectName(projectName);
    process->show();
    return true;
}

void ProcessLauncher::starmaskRecombination() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(StarmaskRecombinationProcess);
}

void ProcessLauncher::executeStarReduction() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(StarReductionProcess);
}

void ProcessLauncher::executeStarMask() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(StarMaskProcess);
}

void ProcessLauncher::executeSCNR() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(SCNRProcess);
}

void ProcessLauncher::executeMedianFilter() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(MedianFilterProcess);
}

void ProcessLauncher::executeDeepSNR() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(DeepSNRProcess);
}

void ProcessLauncher::executeNLBayesFilter() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(NLBayesProcess);
}

void ProcessLauncher::executeStatisticalStretch() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(StatisticalStretch);
}

void ProcessLauncher::executeLocalContrastEnhancementFilter() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(LocalContrastEnhancementProcess);
}

void ProcessLauncher::executeDarkStructureEnhance() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(DarkStructureEnhanceProcess);
}

void ProcessLauncher::executeGaussianBlurFilter() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(GaussianBlurProcess);
}

void ProcessLauncher::executeHighPassFilter() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(HighPassFilterProcess);
}

void ProcessLauncher::executeChannelComposition() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ChannelCompositionProcess);
}

void ProcessLauncher::executeImageDebayer() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(DebayerProcess);
}

void ProcessLauncher::executeMergeCFA() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(MergeCFAProcess);
}

void ProcessLauncher::executeSplitCFA() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(SplitCFAProcess);
}

void ProcessLauncher::executeResize() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ResizeProcess);
}

void ProcessLauncher::executeIntegerResample() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(IntegerResampleProcess);
}

void ProcessLauncher::executeCFAIntegerResample() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(CFAIntegerResampleProcess);
}

void ProcessLauncher::executeCrop() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(CropProcess);
}

void ProcessLauncher::executeRotate() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(RotateProcess);
}

void ProcessLauncher::executePixelMath() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(PixelMathProcess);
}

void ProcessLauncher::executeBinarize() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(BinarizeProcess);
}

void ProcessLauncher::executeMaskDrawing() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(MaskDrawingProcess);
}

void ProcessLauncher::executeRangeSelection() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(RangeSelectionProcess);
}

void ProcessLauncher::executeCLAHE() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(CLAHEProcess);
}

void ProcessLauncher::executeColorSaturation() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ColorSaturationProcess);
}

void ProcessLauncher::executeColorCalibration() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ColorCalibrationProcess);
}

void ProcessLauncher::executePhotometricColorCalibration() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(PhotometricColorCalibrationProcess);
}

void ProcessLauncher::executeSpectrophotometricColorCalibration() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(SpectrophotometricColorCalibrationProcess);
}

void ProcessLauncher::executeBackgroundNeutralization() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(BackgroundNeutralizationProcess);
}

void ProcessLauncher::executeLinearMatch() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(LinearMatchProcess);
}

void ProcessLauncher::executeBackgroundExtraction() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(BackgroundExtractionProcess);
}

void ProcessLauncher::executeAutoGradientRemoval() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(AutoGradientRemovalProcess);
}

void ProcessLauncher::executeMultiscaleTransform() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(MultiscaleLinearProcess);
}

void ProcessLauncher::executeMorphologicalTransformation() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(MorphologicalTransformationProcess);
}

void ProcessLauncher::executeCosmeticCorrection() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(CosmeticCorrectionProcess);
}

void ProcessLauncher::executeBandingReduction() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(BandingReductionProcess);
}

void ProcessLauncher::executeBilateralFilter() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(BilateralFilterProcess);
}

void ProcessLauncher::executeStarProfiler() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(StarProfilerProcess);
}

void ProcessLauncher::executeUnsharpMask() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(UnsharpMaskProcess);
}

void ProcessLauncher::executeNoiseGenerator() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(NoiseGeneratorProcess);
}

void ProcessLauncher::executeTotalVariation() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(TotalVariationDenoiseProcess);
}

void ProcessLauncher::executeImageCompare() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ImageCompareProcess);
}

void ProcessLauncher::executeImageBlend() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ImageBlendProcess);
}

void ProcessLauncher::executeImageListAnalyzer() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ImageListAnalyzerProcess);
}

void ProcessLauncher::executeLRGBCombination() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(LRGBCombinationProcess);
}

void ProcessLauncher::executeNBRGBCombination() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(NBRGBCombinationProcess);
}

void ProcessLauncher::executeNBColorMapper() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(NBColorMapperProcess);
}

void ProcessLauncher::executeNarrowbandPaletteComposer() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(NarrowbandPaletteComposerProcess);
}

void ProcessLauncher::executeColorize() const
{
    LAUNCH_SINGLE_IMAGE_PROCESS(ColorizeProcess);
}

void ProcessLauncher::executeImageCalibration() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ImageCalibrationProcess);
}

void ProcessLauncher::executeImageStacking() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ImageStackingProcess);
}

void ProcessLauncher::executeImageRegistration() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ImageRegistrationProcess);
}

namespace
{

/// Shows a tool's window open, or opens one as its launch does, and lists the files in it.
template <typename ToolT> void handFilesTo(const char* descriptorId, const QStringList& files)
{
    IAppContext* const context = appContext();
    if (context != nullptr && context->getProcessRegistry() != nullptr)
    {
        if (auto* const open = dynamic_cast<ToolT*>(context->getProcessRegistry()->openInstanceOf(descriptorId)))
        {
            IProcessPresenter* const presenter = context->getProcessPresenter();
            if (presenter == nullptr || !presenter->present(*open))
            {
                open->show();
                open->raise();
                open->activateWindow();
            }
            open->addItemsNonBlocking(files);
            return;
        }
    }
    // Made inside the tool's launch, so it is its task as its menu entry opens it.
    std::optional<ProcessLaunchScope> scope;
    if (const process_registry::ProcessDescriptor* const descriptor =
            process_registry::ProcessRegistry::instance().find(descriptorId))
    {
        scope.emplace(*descriptor);
    }
    auto* const process = new ToolT(process_utils::currentMainWindow());
    process->show();
    process->addItemsNonBlocking(files);
}

} // namespace

void ProcessLauncher::sendFilesTo(const WorkflowTool tool, const QStringList& files)
{
    if (files.isEmpty())
    {
        return;
    }
    switch (tool)
    {
    case WorkflowTool::Registration:
        handFilesTo<ImageRegistrationProcess>(kImageRegistrationDescriptor, files);
        return;
    case WorkflowTool::Stacking:
        handFilesTo<ImageStackingProcess>(kImageStackingDescriptor, files);
        return;
    case WorkflowTool::Calibration:
        handFilesTo<ImageCalibrationProcess>(kImageCalibrationDescriptor, files);
        return;
    }
}

void ProcessLauncher::executeImageIntegration() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ImageIntegrationProcess);
}

void ProcessLauncher::executeImageIntegrationLite() const
{
    LAUNCH_TOP_LEVEL_WITH_APP(ImageIntegrationLiteProcess);
}

#undef LAUNCH_TOP_LEVEL_WITH_APP
#undef LAUNCH_SINGLE_IMAGE_PROCESS

} // namespace an::ui

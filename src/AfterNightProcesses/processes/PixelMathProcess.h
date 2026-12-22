// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightProcessesExport.h"

#include "processes/PixelMathProcessUiBuilder.h"
#include "processes/GeometryProcessSupport.h"
#include "processes/PixelMathProcessSupport.h"
#include "controls/TypedProcessControl.h"

#include <AfterNightConsumerRuntime/ImageAsset.h>

#include <QRect>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class ImageViewControl;

/// The whole result a preview area of Pixel Math is cut from, kept while the expressions, the settings, the seed and
/// the images they read stay what they were.
struct PixelMathKeptResult;

/// What a Pixel Math run reads, snapshotted on the GUI thread when it is issued.
struct PixelMathParams
{
    /// The dialog.
    an::ui::processes::PixelMathSettings settings;

    /// The images the expressions may name.
    an::ui::processes::PixelMathImageSet images;

    /// The seed `random()` draws from: held by every preview and the Apply after them, drawn again once an Apply ends.
    std::uint64_t seed = 0u;

    /// The target's image when the run was issued: a preview area is the area of the whole image's result.
    std::shared_ptr<const an::consumer::ImageAsset> target;

    /// The preview area shown when the run was issued; empty for the whole image.
    QRect area;

    /// Why the expressions cannot be evaluated, as reading them tells; empty when they read.
    std::string refusal;

    /// The whole result a preview area is cut from, shared by the window's runs.
    std::shared_ptr<PixelMathKeptResult> kept;
};

/// The PixelMath window: evaluates its expressions over its view's image, or every frame of its sequence, replacing it
/// - previewed first, and weighed by the view's mask as every previewed process's result - or opening the result beside
/// it, which has no preview. The dialog and the images every view holds are read on the GUI thread when a run is
/// issued; the run parses, binds and evaluates on a worker through `processes/PixelMathProcessSupport.h`.
class AFTERNIGHTPROCESSES_API PixelMathProcess : public an::ui::TypedProcessControl<PixelMathParams>,
                                                 public TableWidgetListener
{
public:
    PixelMathProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    /// What the dialog asks for now. GUI thread.
    [[nodiscard]] an::ui::processes::PixelMathSettings settings() const;

    /// Shows settings in the dialog, as an import does. GUI thread.
    void applySettings(const an::ui::processes::PixelMathSettings& settings);

    /// The images a run started now may name: the target view's name, every other view's image, the active view's and
    /// the target's mask. GUI thread.
    [[nodiscard]] an::ui::processes::PixelMathImageSet imageSet() const;

    void onImageUpdated(ImageViewControl* ctrl) override;

    void onViewControlCreated(const ImageViewControl* ctrl) override;

    void onViewControlDestroyed(const ImageViewControl* ctrl) override;

    void onViewControlRenamed(const std::string& newName, const std::string& oldName,
                              const ImageViewControl* ctrl) override;

    void onViewControlChanged(ImageViewControl* oldCtrl, ImageViewControl* newCtrl) override;

    void onRowDoubleClicked(TableWidget* sender, int row) override;

    ~PixelMathProcess();

protected:
    /// Called with a new image's run's operation once it is admitted; nothing in the product.
    [[nodiscard]] virtual an::ui::processes::AdmissionHook admissionHook() const
    {
        return {};
    }

    /// The seed a run's `random()` draws from: a new one for every Apply, so every run draws new numbers, recorded in
    /// the result's lineage so the run can be told apart.
    [[nodiscard]] virtual std::uint64_t drawRandomSeed() const;

    /// On a preview page Pixel Math is arranged its own way before the page is made of it: its expression editor takes
    /// the height the body leaves and keeps at least a third of it, its function, operator and symbol tables are one
    /// group - a section of the column, under the expressions - serving whichever expression is shown, and the Settings
    /// group's row of sizes and formats wraps in two.
    [[nodiscard]] std::unique_ptr<an::ui::ProcessPageLayout> makePageLayout() override;

    void pageLayoutMade() override;

    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const PixelMathParams& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessStep describeTypedProcessStep(const PixelMathParams& params) const override;
    [[nodiscard]] std::vector<std::shared_ptr<const an::consumer::ImageAsset>>
    typedImagesRead(const PixelMathParams& params) const override;
    [[nodiscard]] bool isTypedIdentity(const PixelMathParams& params) const override;

    /// A new image is made outside the framework: its size and channels are the dialog's, which no mask weighs.
    [[nodiscard]] bool runOwnApply() override;

    void executeProcessCompletedImpl(const RTPreviewMode previewMode, const bool sequenceMode) override;

private:
    void on_useSingleRGBKExpression_clicked(Qt::CheckState state);
    void on_rescaleResult_clicked(Qt::CheckState state);

    void on_outputModeSelector_currentTextChanged(const QString& str);

    void on_targetColorSpace_currentTextChanged(const QString& str);

    void currentTabChanged(int index);

    void on_importButtonPushed();

    void on_exportButtonPushed();

    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;
    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;
    [[nodiscard]] PixelMathParams getParams() const override;

    /// Offers the preview for a result that replaces the target, and none for a new image.
    void updatePreviewAvailability();

    /// The seed the next run draws from, drawn when first asked for.
    [[nodiscard]] std::uint64_t currentSeed() const;

private:
    /// Arranges the window's widgets for a page, as `makePageLayout` says.
    void arrangeForPage();

    void initialize();

    void initializeFunctionTable(TableWidget* functionTable, const QStringList& functions);

    void initializeOperatorTable(TableWidget* operatorTable, const QStringList& operators);

    void initializeSymbolTable(TableWidget* symbolTable);

    void initializeTables();

    void updateImageListInEditors(bool rehighlight = true);

    void updateImageSymbolsInEditors(bool rehighlight = true);

    void updateTargetImageInEditors();

    void updateSummaryTab();

    bool useSeparateRGBScripts() const;

    void updateUseSeparateRGBScriptsCheckbox();

    [[nodiscard]] std::uint32_t targetChannelCount() const;

    [[nodiscard]] std::map<std::string, double> symbolMap(const QString& text) const;

    /// Opens the result as a new image or sequence beside the target.
    void executeNewImage();
    void finishRun(const an::ui::processes::GeometryRunOutcome& outcome);

    an::ui::processes::PixelMathProcessUiElements m_ui;

    /// The seed the previews and the next Apply draw from; drawn when first asked for, again once an Apply ends.
    mutable std::optional<std::uint64_t> m_seed;

    /// The whole result a preview area is cut from.
    std::shared_ptr<PixelMathKeptResult> m_kept;

    /// The refusal the page says, so that a refusal that goes is taken off the page.
    QString m_refusalShown;
};

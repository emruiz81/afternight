// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightProcessesExport.h"

#include "processes/ColorToolsSupport.h"
#include "processes/LinearMatchProcessUiBuilder.h"
#include "controls/QSliderSpinBox.h"
#include "controls/TypedProcessControl.h"

#include <AfterNightConsumerRuntime/ImageAsset.h>

#include <QRect>
#include <QString>

#include <memory>
#include <string>
#include <vector>

class ImageViewControl;

/// What a Linear Match run asks for.
struct LinearMatchSettings
{
    /// The reference view's name, or the no-image text.
    QString referenceName;

    /// The fractions a measured sample lies within.
    an::ui::processes::FractionRange range;

    /// The reference's image when the run was issued; null for none.
    std::shared_ptr<const an::consumer::ImageAsset> reference;

    /// The target's image when the run was issued: a run over a view of it - the preview area, or what an interactive
    /// frame runs over - is matched by the match of the whole of it.
    std::shared_ptr<const an::consumer::ImageAsset> target;

    /// The preview area shown when the run was issued; empty for the whole image.
    QRect area;
};

/// The Linear Match window: matches its view's image, or every frame of its sequence, to a reference image of the same
/// channel count by the normalization domain's scaling match, measured over the samples within the dialog's limits,
/// and previews the result. The dialog and the reference's image are read on the GUI thread when a run is issued; the
/// match runs on a worker, the framework weighs it by the view's mask, and the window stays open for another run.
class AFTERNIGHTPROCESSES_API LinearMatchProcess : public an::ui::TypedProcessControl<LinearMatchSettings>
{
public:
    LinearMatchProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    /// What the dialog asks for.
    using Settings = LinearMatchSettings;

    /// What the dialog asks for now. GUI thread.
    [[nodiscard]] Settings settings() const;

    /// The history step a run over a target of these settings records.
    [[nodiscard]] static std::string stepDescription(const Settings& settings, const std::string& targetName,
                                                     bool sequence);

    void onImageUpdated(ImageViewControl* ctrl) override;

    void onViewControlUpdated(const ImageViewControl* ctrl) override;

    void onViewControlCreated(const ImageViewControl* ctrl) override;

    void onViewControlDestroyed(const ImageViewControl* ctrl) override;

    void onViewControlRenamed(const std::string& newName, const std::string& oldName,
                              const ImageViewControl* ctrl) override;

    void onViewControlChanged(ImageViewControl* oldCtrl, ImageViewControl* newCtrl) override;

    ~LinearMatchProcess();

protected:
    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const LinearMatchSettings& params,
                                       an::ui::ExecutionScope& scope) override;
    [[nodiscard]] an::ui::ProcessStep describeTypedProcessStep(const LinearMatchSettings& params) const override;
    [[nodiscard]] std::vector<std::shared_ptr<const an::consumer::ImageAsset>>
    typedImagesRead(const LinearMatchSettings& params) const override;
    [[nodiscard]] bool isTypedIdentity(const LinearMatchSettings& params) const override;

private:
    void on_referenceImageSelector_currentTextChanged(const QString& text);
    void on_rejectLowChanged(double value);
    void on_rejectHighChanged(double value);

    bool isPreviewEnabled() const override;
    void enablePreview(bool enabled) override;
    void resetSettings() override;
    void settingsUpdatedImpl() override;
    void enableProcessControlsImpl(bool enabled) override;
    void refreshTheme() override;
    [[nodiscard]] LinearMatchSettings getParams() const override;

    /// Enables Apply while a reference is chosen and no run is on its way.
    void updateApplyButton();

    void rebuildReferenceImageSelector(const QString& preferredSelection = QString());

    [[nodiscard]] ImageViewControl* referenceViewNamed(const QString& name) const;

    [[nodiscard]] bool imageIsCompatible(const ImageViewControl* candidate) const;

    QSliderDoubleSpinBoxUPtr rejectLowControl;
    QSliderDoubleSpinBoxUPtr rejectHighControl;

    an::ui::processes::LinearMatchProcessUiElements m_ui;
};

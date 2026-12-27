// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// Image Compare: two open views of one size shown through the preview - toggled with the preview's switch, split
/// across it, as their absolute difference times a gain, or blinked at an interval - each with its own histogram, and
/// the difference of the two measured channel by channel. What the window shows of the second image and of the
/// difference is made by the engine on a worker: the second presented under the preview's own stretch, the difference
/// and its measurement by the comparison's difference unit, which the Blink Comparator shares.
#pragma once

#include "AfterNightProcessesExport.h"

#include "controls/ComparisonImageGenerator.h"
#include "controls/TypedProcessControl.h"
#include "processes/ImageCompareProcessUiBuilder.h"

#include <AfterNightConsumerRuntime/ImageAsset.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <variant>

class HistogramWidget;
class ImageViewControl;
class QAbstractButton;
class QLabel;
class QTimer;
class QWidget;

namespace an::ui
{
class HistogramCountScheduler;
class PresentedImage;
class SplitComparisonDisplayModule;
} // namespace an::ui

/// Image Compare: the target and a second view of its size, compared through the preview. Toggle shows one or the other
/// with the preview's switch; a horizontal or vertical split shows the second past a splitter dragged across the
/// preview, swapped with a right click and centred again with a double click. The second image is presented for the
/// split on a worker, through the engine, as the preview's own stretch presents the first; the lens over the second's
/// side magnifies that presentation. Difference shows the absolute difference of the two times the gain, made on a
/// worker, as the preview's alternate image, so the preview's display presents it; Blink turns the preview from one
/// image to the other at its interval, showing the two documents themselves. Whenever both images are chosen their
/// difference is measured on a worker, channel by channel, for the readout. Each image has a histogram of its own under
/// the preview's histogram buttons. The window changes nothing: its run copies the target.
class AFTERNIGHTPROCESSES_API ImageCompareProcess : public an::ui::TypedProcessControl<std::monostate>
{
public:
    explicit ImageCompareProcess(ImageViewControl* control);

    static std::string getProcessNameStatic();
    static bool requiresExclusiveAccessStatic();

    void refreshTheme() override;

    void onViewControlCreated(const ImageViewControl* ctrl) override;
    void onViewControlDestroyed(const ImageViewControl* ctrl) override;
    void onViewControlRenamed(const std::string& newName, const std::string& oldName,
                              const ImageViewControl* ctrl) override;
    void onViewControlUpdated(const ImageViewControl* ctrl) override;
    void onImageUpdated(ImageViewControl* ctrl) override;
    void onImageDisplayChannelChanged(ImageViewControl* ctrl, int mode) override;
    void onAlternateImageEnabled(ImageViewControl* ctrl) override;
    void onAlternateImageDisabled(ImageViewControl* ctrl) override;

    /// How the two images are compared now.
    [[nodiscard]] an::ui::processes::ImageCompareMode compareMode() const noexcept;

    /// Sets how the two images are compared, as the mode buttons do.
    void setCompareMode(an::ui::processes::ImageCompareMode mode);

    /// Whether a presentation of the second image for the split is on its way.
    [[nodiscard]] bool isOverlayPending() const noexcept;

    /// How many presentations of the second image the split has shown.
    [[nodiscard]] std::uint64_t overlaysShown() const noexcept;

    /// What the split's presentation shares with the worker that makes it, which the worker holds while it runs: a
    /// case checks that the window's going frees nothing under a worker on its way.
    [[nodiscard]] std::weak_ptr<const void> overlayWorkHandle() const noexcept;

    /// Whether the lens magnifies the second image's presentation rather than the view's image: the cursor is on
    /// the second image's side of the split and the presentation has landed.
    [[nodiscard]] bool lensShowsTheSecondImage() const noexcept;

    /// The split module the preview draws through.
    [[nodiscard]] an::ui::SplitComparisonDisplayModule* splitModule() const noexcept;

    /// The histogram of the first image and of the second.
    [[nodiscard]] HistogramWidget* primaryHistogram() const noexcept;
    [[nodiscard]] HistogramWidget* secondaryHistogram() const noexcept;

    /// Whether both histograms' counts have landed.
    [[nodiscard]] bool histogramsIdle() const;

    /// Whether a measurement of the two images' difference is on its way.
    [[nodiscard]] bool isMeasurementPending() const noexcept;

    /// The difference of the two images as last measured: nothing while no second image is chosen, or when the two
    /// cannot be compared sample by sample.
    [[nodiscard]] const std::optional<an::ui::DifferenceMeasurement>& differenceMeasurement() const noexcept;

    /// Whether a difference image for the Difference mode is on its way.
    [[nodiscard]] bool isDifferencePending() const noexcept;

    /// How many difference images the Difference mode has shown.
    [[nodiscard]] std::uint64_t differencesShown() const noexcept;

    /// How many times the Blink mode has turned the preview from one image to the other.
    [[nodiscard]] std::uint64_t blinksShown() const noexcept;

    ~ImageCompareProcess() override;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void onDisplayModeChanged(ImageViewMode mode) override;

    an::Status executeTypedProcessImpl(const an::ui::ProcessSource& source, an::ui::ProcessDestination& destination,
                                       const an::ui::ProcessRun& run, const std::monostate& params,
                                       an::ui::ExecutionScope& scope) override;

    [[nodiscard]] std::monostate getParams() const override
    {
        return {};
    }

    [[nodiscard]] std::shared_ptr<const an::consumer::ImageAsset> getAlternateAsset() const override;

    /// The page of a comparison: its preview's alternate is the second image, so the toggles row's Compare names the
    /// two images rather than a result and the image before it.
    [[nodiscard]] std::unique_ptr<an::ui::ProcessPageLayout> makePageLayout() override;

private:
    /// The two images a measurement or a difference was made of, as each was then: the latest asked for lands.
    struct ComparedPair
    {
        an::consumer::AssetRevision first;
        an::consumer::AssetRevision second;

        [[nodiscard]] bool operator==(const ComparedPair&) const = default;
    };

    void on_secondImageSelector_currentTextChanged(const QString& str);
    void on_compareModeChanged(int modeId);

    [[nodiscard]] bool isPreviewEnabled() const override;
    [[nodiscard]] bool requiresExclusivePreviewAccess() const override;
    void enablePreview(bool enabled) override;
    void on_targetImageSelector_currentTextChangedInternal(const QString& str) override;
    void resetSettings() override;
    void settingsUpdatedImpl() override;
    void executeProcessEndedImpl(const RTPreviewMode previewMode, const bool sequenceMode) override;
    void previewControlStarted() override;
    void previewControlClosed() override;

    [[nodiscard]] bool isViewControlSupportedCustom(const ImageViewControl* ctrl) const;
    [[nodiscard]] ImageViewControl* secondView() const;
    [[nodiscard]] std::shared_ptr<const an::consumer::ImageAsset> secondAsset() const;

    void setupCompareHistogramPanel();
    void setupCompareHistogramConnections();
    void refreshCompareHistogramLabelStyles();
    void updateCompareHistogramPreview();
    void updateCompareHistogramLabels();
    void updateCompareHistogramVisibility();
    void updateCompareHistogramDisplayChannels(int mode);
    [[nodiscard]] std::shared_ptr<const an::consumer::ImageAsset> primaryHistogramAsset() const;
    [[nodiscard]] std::shared_ptr<const an::consumer::ImageAsset> secondaryHistogramAsset() const;

    void cleanupPreviewBindings();
    /// Fills the second selector with the views of the target's size, leaving one out.
    void loadImage2List(const ImageViewControl* except = nullptr);
    void applyCompareMode();
    void updateSplitOverlayImage();
    void landOverlay(std::uint64_t generation, std::shared_ptr<const an::ui::PresentedImage> presented);

    /// The first image the comparison measures: the target's own.
    [[nodiscard]] std::shared_ptr<const an::consumer::ImageAsset> firstAsset() const;
    /// The pair as the two images are now, or nothing while either is missing.
    [[nodiscard]] std::optional<ComparedPair> currentPair() const;

    /// Measures the two images' difference again when either has changed since it was last asked for.
    void refreshMeasurement();
    void landMeasurement(std::uint64_t generation, an::Result<an::ui::DifferenceMeasurement> measured);
    void showMeasurement();

    /// Makes the Difference mode's image again when the pair or the gain has changed since it was last asked for.
    void refreshDifferenceImage();
    void landDifference(std::uint64_t generation, an::Result<an::consumer::ImageAsset> difference);
    /// Stops whatever difference is on its way and forgets the one shown.
    void dropDifference();

    void startBlink();
    void stopBlink();
    void blinkOnce();

    /// Turns the preview's alternate rendering on or off without the window hearing of it as the preview's switch.
    void renderAlternate(bool enabled);
    /// The alternate the toggle and blink modes show: the second image, or the first again when none is chosen.
    void showSecondAsAlternate();
    void updateModeSettings();
    /// Names on the page's Compare what the alternate is in the mode: the second image, or the difference. The page
    /// hears of the preview's switch alone, so the names are given again whenever the window turns the alternate.
    void updateCompareNames();
    void swapSplitImages();
    void updateQuickZoomOverrideForPos(const QPoint& widgetPos);
    void setSplitHoverTrackingEnabled(bool enabled);
    [[nodiscard]] QWidget* splitInteractionViewport() const;
    [[nodiscard]] bool isSplitInteractionTarget(QObject* watched) const;
    [[nodiscard]] QPoint mapSplitEventPosToWidget(QObject* watched, const QPoint& pos) const;
    void applySplitCursor() const;
    void restoreSplitCursor() const;

    an::ui::processes::ImageCompareProcessUiElements m_ui;
    std::unique_ptr<an::ui::SplitComparisonDisplayModule> m_splitModule;
    an::ui::processes::ImageCompareMode m_compareMode = an::ui::processes::ImageCompareMode::Toggle;

    QWidget* m_compareHistogramPanel = nullptr;
    QLabel* m_primaryHistogramLabel = nullptr;
    QLabel* m_secondaryHistogramLabel = nullptr;
    HistogramWidget* m_primaryHistogramWidget = nullptr;
    HistogramWidget* m_secondaryHistogramWidget = nullptr;
    std::unique_ptr<an::ui::HistogramCountScheduler> m_primaryHistogramCounts;
    std::unique_ptr<an::ui::HistogramCountScheduler> m_secondaryHistogramCounts;

    /// The second image as last presented for the split, which the lens magnifies over its side.
    std::shared_ptr<const an::ui::PresentedImage> m_overlayPresented;

    /// Whether the lens was last given that presentation.
    bool m_lensOnSecond = false;

    struct OverlayWork;
    std::shared_ptr<OverlayWork> m_overlay;

    /// The measurement on its way, the pair it was asked for and the last it landed.
    std::shared_ptr<OverlayWork> m_measure;
    std::optional<ComparedPair> m_measuredPair;
    std::optional<an::ui::DifferenceMeasurement> m_measurement;
    /// Why the pair could not be measured, when it could not.
    QString m_measurementRefusal;

    /// The difference on its way, the pair and gain it was asked for, and the image the Difference mode shows.
    std::shared_ptr<OverlayWork> m_difference;
    std::optional<ComparedPair> m_differencePair;
    double m_differenceGain = 0.0;
    std::shared_ptr<const an::consumer::ImageAsset> m_differenceImage;

    QTimer* m_blinkTimer = nullptr;
    std::uint64_t m_blinks = 0u;

    bool m_IgnoreLastImage2SelectorTextChangedEvent = false;
    bool m_suppressAlternateCallbacks = false;
    bool m_splitHoverTrackingEnabled = false;
    bool m_previewMouseTrackingWasEnabled = false;
    bool m_previewViewportMouseTrackingWasEnabled = false;
};

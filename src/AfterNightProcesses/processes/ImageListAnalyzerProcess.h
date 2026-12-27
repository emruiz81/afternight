// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// Image List Analyzer: a list of image files shown one after another as a sequence - each file's header in the table,
/// its summary and histogram beside the preview - with an Optimize For Fast Play that writes a stretched eight-bit
/// proxy of every file, so the sequence plays without decoding or stretching a frame, and an Export Sequence over the
/// original files.
///
/// **Nothing waits on the GUI thread.** A file's header is probed on the thread pool (`WorkflowFileList`), the preview
/// sequence - an image-list manifest naming the files, or their proxies - is written and opened on the thread pool and
/// shown only while it is the one last asked for, the proxies are made on the thread pool under admitted operations,
/// and a window that is closed stops what it started and waits for none of it.
///
/// **A proxy is the file as the autostretch display shows it.** Each file is read as the view reads it - a mosaic
/// demosaiced by the one demosaic setting - stretched by the view's automatic stretch into fractions of full scale and
/// written as eight-bit FITS, since linear samples narrowed to eight bits unstretched would be nearly black. A proxy
/// keeps the stretch settings it was written through.
///
/// **The display mode keeps its meaning.** The preview plays the proxies only while it shows the autostretch display
/// with the settings they hold, and presents them as they are, since they are that display. The linear display, or
/// other settings, shows the original files, so the picture is always the one the mode selector names; the proxies
/// come back, unwritten, with the display they hold. Optimizing under other settings replaces every proxy. No display
/// needs a proxy to play: without one, the files themselves play, the autostretch display stretching each frame as it
/// is shown; the proxies make it faster.
///
/// **A file is measured once.** The statistics the preview's overlay shows and the histogram's counts are each file's,
/// measured from the file - never from its proxy - and kept while it is listed: by the optimization, which reads every
/// file anyway, or one file at a time as frames are shown, so a frame shown again, or played, is measured by nothing.
///
/// **Measure Frames says which frames to keep.** Each frame is read as a registration reads it and its stars found by
/// the registration's own detector at its default settings, on the thread pool, one admitted operation per frame: the
/// stars, their median full width, eccentricity and signal to noise, and the sky's level and noise of the channel they
/// were found in - the figures a registration records of the frame. A frame with no stars - a planet, the Moon, a
/// daytime picture - is measured all the same, its star figures absent and its sky's figures given; a frame that cannot
/// be read says why in its row. A stop keeps every frame measured before it. The figures fill columns of the list,
/// which order the frames by them; the selection, several rows at once, can be removed, and the list kept is exported
/// as its paths or handed to Image Registration, Image Stacking or Image Calibration.
#pragma once

#include "AfterNightProcessesExport.h"

#include "app/ProcessLauncher.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "processes/ImageListAnalyzerProcessUiBuilder.h"
#include "processes/core/StarFieldFigures.h"
#include "widgets/HistogramDisplayData.h"

#include <AfterNightEngine/Core/Status.h>

#include <QString>
#include <QStringList>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

class AutostretchParams;
class ImageViewControl;
class QAbstractButton;

namespace an::ui::processes
{
class WorkflowFileList;

/// What measuring a frame found: its figures, or why it could not be measured.
struct ImageListFrameMeasurement
{
    /// The frame's figures: its stars' - absent for a frame without stars - and its sky's.
    std::optional<StarFieldFigures> figures;

    /// Why the frame could not be measured; empty when it was.
    QString failure;
};
} // namespace an::ui::processes

/// The Image List Analyzer window.
class AFTERNIGHTPROCESSES_API ImageListAnalyzerProcess : public TopLevelProcessBaseControl
{
public:
    explicit ImageListAnalyzerProcess(QWidget* parent = nullptr);

    static std::string getProcessNameStatic();

    void refreshTheme() override;

    /// The window's options and files, as the settings database keeps them.
    std::string serialize_json_settings() override;

    /// Restores the options and files a window kept.
    void deserialize_json_settings(const std::string& json_settings) override;

    /// Probes files on the thread pool and lists those not listed yet.
    void addItemsNonBlocking(const QStringList& items);

    /// Removes files from the list, and their proxies.
    void removeItems(const std::vector<QString>& items);

    /// Writes a proxy of every file that has none holding the preview's automatic stretch settings, as Optimize For
    /// Fast Play does.
    void optimize();

    /// Opens Export Sequence over the original files, as the button does.
    void exportSequence();

    /// Measures every listed frame not measured yet, as Measure Frames does: on the thread pool, one frame after
    /// another, each landing in its row as it is measured; nothing is measured before this returns.
    void measureFrames();

    /// What measuring a file found, or null for a file not measured.
    [[nodiscard]] const an::ui::processes::ImageListFrameMeasurement* measurementOf(const QString& path) const;

    /// Writes the listed files' paths, one per line, in the list's order, as Export List does.
    ///
    /// @param path the text file.
    /// @return success; or why the file could not be written.
    an::Status exportList(const QString& path) const;

    /// The files selected in the list, in its order.
    [[nodiscard]] QStringList selectedPaths() const;

    /// Hands the selected files to a standalone tool, as Send To does: its window opens, or the one open is shown, and
    /// lists the files it does not list yet.
    void sendSelectionTo(an::ui::ProcessLauncher::WorkflowTool tool);

    /// A page's primary action: the Optimize For Fast Play button, pressed when it is offered and no run is on its
    /// way.
    bool triggerPrimaryAction() override;

    /// Stops the optimization or the measurement on its way, as its progress window's Cancel does: what a page's
    /// Cancel asks.
    bool cancelRun() override;

    /// The file list.
    [[nodiscard]] const an::ui::processes::WorkflowFileList& fileList() const;

    /// The preview view.
    [[nodiscard]] ImageViewControl* previewView() const;

    /// Whether nothing the window started is on its way: no probe, no proxy, no preview sequence, no change of the
    /// preview's display still to be followed.
    [[nodiscard]] bool isIdle() const;

    /// Whether every listed file has a proxy holding the preview's automatic stretch settings.
    [[nodiscard]] bool imagesOptimized() const;

    /// How many times a file was read and measured for its statistics, by the optimization or on its own.
    [[nodiscard]] std::uint64_t filesMeasured() const;

    /// The proxy of a file, or empty.
    [[nodiscard]] QString proxyPathOf(const QString& path) const;

    /// The image-list manifest the preview plays, or empty.
    [[nodiscard]] QString previewSequencePath() const;

    /// The text the optimization status shows.
    [[nodiscard]] QString optimizationStatusText() const;

    /// The window's controls.
    [[nodiscard]] an::ui::processes::ImageListAnalyzerProcessUiElements& ui();

    ~ImageListAnalyzerProcess() override;

protected:
    void closeEvent(QCloseEvent* evt) override;

    /// As a page it reads across two columns, which the centre of the floor display holds whole: the images at the left
    /// with what adds and removes them, and at the right the image chosen - its preview, its summary and histogram, and
    /// what makes a sequence of them. In a window of its own it is the preview over the list, as it was.
    [[nodiscard]] std::unique_ptr<an::ui::ProcessPageLayout> makePageLayout() override;

private:
    void on_dialog_box_button_clicked(QAbstractButton* button);
    void on_addFilesButtonPushed();
    void on_addFolderButtonPushed();
    void on_exportListButtonPushed();

    /// The text, tool tip and figure of a measured column's cell for a file.
    [[nodiscard]] QString measuredText(const QString& path, std::size_t column) const;
    [[nodiscard]] QString measuredToolTip(const QString& path) const;
    [[nodiscard]] std::optional<double> measuredFigure(const QString& path, std::size_t column) const;
    /// Enables what reads the list or its selection.
    void updateListActions();

    void listChanged();
    void rowSelected(int row);
    void previewFrameShown();
    /// Takes the rate the preview's player shows as the window's, when a player shows one.
    void keepPlayerRate();
    /// Shows the rate the window keeps in the page's playback rate box, telling no one.
    void showPlaybackRate();
    /// The preview's display mode or automatic stretch settings changed: heard from the view while it changes them,
    /// followed from the event loop, once for every change heard until then.
    void previewDisplayChanged();
    /// Shows what the preview's display is now: the proxies in the autostretch display they hold, the original files
    /// in any other.
    void followPreviewDisplay();
    /// Whether proxies written through these stretch settings are the display the preview is in.
    [[nodiscard]] bool proxiesHoldTheDisplay(const AutostretchParams& stretch) const;
    /// Whether the preview plays the proxies: every file has one, holding the display the preview is in.
    [[nodiscard]] bool previewPlaysProxies() const;
    /// Clears the preview at once when it shows proxies that no longer hold its display.
    void dropProxiesOfAnotherDisplay();
    /// Shows the statistics of the frame shown from the event loop, once the sequence states which frame it is.
    void queueFrameStatistics();
    /// The listed file whose frame the preview shows, or empty.
    [[nodiscard]] QString shownFile() const;
    /// Shows the kept statistics of the frame shown, or nothing while its file is measured.
    void showFrameStatistics();
    /// Measures a file's statistics on the thread pool, unless another file is being measured.
    void measureStatistics(const QString& file, an::ui::HistogramResolution resolution);
    void rebuildPreviewSequence();
    void updateOptimizationControls();
    void updateSummaryAndHistogram();
    void setBusy(bool busy);
    [[nodiscard]] bool busy() const;

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

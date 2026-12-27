// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// Image List Analyzer: the files listed play as an image-list sequence, fitted to the preview when it first shows
/// them; Optimize For Fast Play writes each file's proxy as it is shown - stretched, in eight bits - and the preview
/// then plays the proxies in the autostretch display they hold, and the original files in any other, every display
/// playing them without any optimization; each file's statistics and histogram are measured once, from the file, and
/// shown whenever its frame is; a copy of the summary gives the file's name and path whole; a removed file's proxy goes
/// with it, Export Sequence opens over the original files, the playback rate is what the window keeps, and a window
/// closed while it works waits for nothing.

#include "Test_ProcessesWorkflowTools/WorkflowToolsTestSupport.h"

#include "controls/ExportSequenceControl.h"
#include "controls/ImageViewControl.h"
#include "controls/ImageViewFiles.h"
#include "controls/SequencePlayerControl.h"
#include "app/ProcessLauncher.h"
#include "processes/ImageListAnalyzerProcess.h"
#include "processes/ImageRegistrationProcess.h"
#include "processes/WorkflowToolFiles.h"
#include "widgets/HistogramCompanions.h"
#include "widgets/ImageViewWidget.h"
#include "widgets/PresentationBridge.h"

#include <AfterNightConsumerRuntime/EngineSession.h>
#include <AfterNightConsumerRuntime/OperationScope.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMimeData>
#include <QPushButton>
#include <QTableWidget>
#include <QTextEdit>
#include <QThread>
#include <QThreadPool>

#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace an::tests::processes::workflow
{
namespace
{

using an::tests::processes::stars::makeStarField;

struct AnalyzerWindow
{
    AnalyzerWindow() : window(new ImageListAnalyzerProcess())
    {
        window->setAttribute(Qt::WA_DeleteOnClose, false);
    }
    ~AnalyzerWindow()
    {
        (void)pumpUntil([this]() { return window->isIdle(); });
        delete window;
        QCoreApplication::processEvents();
    }
    AnalyzerWindow(const AnalyzerWindow&) = delete;
    AnalyzerWindow& operator=(const AnalyzerWindow&) = delete;

    ImageListAnalyzerProcess* window;
};

/// The preview's display mode selector, or null.
[[nodiscard]] QComboBox* displayModeOf(const AnalyzerWindow& window)
{
    for (QComboBox* combo : window.window->previewView()->findChildren<QComboBox*>())
    {
        if (combo->accessibleName() == QStringLiteral("Display Mode"))
        {
            return combo;
        }
    }
    return nullptr;
}

/// The preview player's Play action, or null.
[[nodiscard]] QAction* playActionOf(const AnalyzerWindow& window)
{
    auto* player = dynamic_cast<SequencePlayerControl*>(window.window->previewView()->sequencePlayer());
    if (player == nullptr)
    {
        return nullptr;
    }
    for (QAction* action : player->actions())
    {
        if (action->text() == QStringLiteral("Play sequence"))
        {
            return action;
        }
    }
    return nullptr;
}

/// Whether the image list the preview plays names every one of these files.
[[nodiscard]] bool previewPlays(const AnalyzerWindow& window, const QStringList& paths)
{
    QFile manifest(window.window->previewSequencePath());
    if (paths.isEmpty() || !manifest.open(QIODevice::ReadOnly))
    {
        return false;
    }
    const QString text = QString::fromUtf8(manifest.readAll());
    return std::all_of(paths.cbegin(), paths.cend(),
                       [&text](const QString& path) { return text.contains(QFileInfo(path).fileName()); });
}

/// Whether nothing the window or its preview started is on its way: no file, sequence, frame or presentation.
[[nodiscard]] bool settled(const AnalyzerWindow& window)
{
    return window.window->isIdle() && window.window->previewView()->isWorkIdle();
}

/// The representation of the frame the preview shows, or nothing.
[[nodiscard]] std::optional<an::SampleType> shownRepresentation(const AnalyzerWindow& window)
{
    const std::optional<an::ImageDescriptor> shown = window.window->previewView()->imageDescriptor();
    return shown.has_value() ? std::optional<an::SampleType>(shown->sampleType()) : std::nullopt;
}

/// The median of the bytes the preview paints, over its first colour, or nothing before a presentation is painted.
[[nodiscard]] std::optional<int> paintedMedian(const AnalyzerWindow& window)
{
    const std::shared_ptr<const an::ui::PresentedImage> painted =
        window.window->previewView()->getViewWidget()->presentedImage();
    if (painted == nullptr || painted->width() == 0u || painted->height() == 0u)
    {
        return std::nullopt;
    }
    std::vector<int> bytes;
    bytes.reserve(static_cast<std::size_t>(painted->width()) * painted->height());
    for (std::uint32_t y = 0u; y < painted->height(); ++y)
    {
        for (std::uint32_t x = 0u; x < painted->width(); ++x)
        {
            bytes.push_back(painted->pixel(x, y)[0]);
        }
    }
    const auto middle = bytes.begin() + static_cast<std::ptrdiff_t>(bytes.size() / 2u);
    std::nth_element(bytes.begin(), middle, bytes.end());
    return *middle;
}

/// The median of a file's samples, as fractions of full scale, or nothing when it cannot be read.
[[nodiscard]] std::optional<double> fileMedian(const an::consumer::EngineSession& session, const QString& path)
{
    const std::optional<ReadBack> read = readBack(session, path);
    if (!read.has_value() || read->fractions.empty())
    {
        return std::nullopt;
    }
    std::vector<double> sorted = read->fractions;
    const auto middle = sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2u);
    std::nth_element(sorted.begin(), middle, sorted.end());
    return *middle;
}

/// When each file was last written.
[[nodiscard]] std::vector<QDateTime> writtenAt(const QStringList& paths)
{
    std::vector<QDateTime> times;
    for (const QString& path : paths)
    {
        times.push_back(QFileInfo(path).lastModified());
    }
    return times;
}

class AnalyzerTest : public WorkflowCase
{
protected:
    /// Three star fields of a faint linear sky, as a camera writes them.
    [[nodiscard]] QStringList writeFields()
    {
        const StarField field = makeStarField(160u, 120u);
        QStringList paths;
        for (int index = 0; index < 3; ++index)
        {
            const QString path = temporaryPath(QStringLiteral("field_%1.fits").arg(index));
            EXPECT_TRUE(writeShiftedField(session(), path, field, index * 2.0, index * 1.0, false));
            paths << path;
        }
        return paths;
    }

    static void listed(AnalyzerWindow& window, const QStringList& paths)
    {
        window.window->addItemsNonBlocking(paths);
        ASSERT_TRUE(pumpUntil([&window, &paths]() {
            return window.window->isIdle() && window.window->fileList().paths().size() == paths.size();
        }));
    }

    /// Optimizes the listed files and waits until the preview plays their proxies, which it returns.
    static QStringList optimized(AnalyzerWindow& window, const QStringList& paths)
    {
        window.window->optimize();
        EXPECT_TRUE(pumpUntil([&window]() { return window.window->isIdle() && window.window->imagesOptimized(); }));
        QStringList proxies;
        for (const QString& path : paths)
        {
            proxies << window.window->proxyPathOf(path);
        }
        EXPECT_TRUE(pumpUntil([&window, &proxies]() { return settled(window) && previewPlays(window, proxies); }));
        return proxies;
    }
};

TEST_F(AnalyzerTest, TheListedFilesPlayAsAnImageListSequence)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    ASSERT_TRUE(pumpUntil([&window]() { return !window.window->previewSequencePath().isEmpty(); }));
    QFile manifest(window.window->previewSequencePath());
    ASSERT_TRUE(manifest.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(manifest.readAll());
    for (const QString& field : fields)
    {
        EXPECT_TRUE(text.contains(QFileInfo(field).fileName())) << field.toStdString();
    }
    EXPECT_FALSE(window.window->imagesOptimized());
}

TEST_F(AnalyzerTest, APreviewAskedForBeforeTheLastIsDroppedWhenItLands)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    ASSERT_TRUE(
        pumpUntil([&window]() { return window.window->isIdle() && !window.window->previewSequencePath().isEmpty(); }));
    const QString shown = window.window->previewSequencePath();
    const QDir directory = QFileInfo(shown).dir();

    // The older request is made and finished, its answer left waiting for the event loop.
    window.window->removeItems({fields[2]});
    const auto olderFile = [&directory, &shown]() {
        for (const QFileInfo& file : directory.entryInfoList(QDir::Files))
        {
            if (file.absoluteFilePath() != QFileInfo(shown).absoluteFilePath())
            {
                return file.absoluteFilePath();
            }
        }
        return QString();
    };
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline &&
           (olderFile().isEmpty() || QThreadPool::globalInstance()->activeThreadCount() != 0))
    {
        QThread::msleep(2);
    }
    const QString older = olderFile();
    ASSERT_FALSE(older.isEmpty());
    ASSERT_EQ(QThreadPool::globalInstance()->activeThreadCount(), 0);

    // The newer request waits for the session, which the case holds, so the older answer lands first.
    std::optional<an::Result<an::consumer::OperationScope>> held;
    held.emplace(session().admit(an::consumer::OperationRequest{.purpose = an::consumer::OperationPurpose::Batch}));
    ASSERT_TRUE(held->hasValue());
    window.window->removeItems({fields[1]});
    QThread::msleep(100);
    const QStringList before = directory.entryList(QDir::Files);
    EXPECT_EQ(before.size(), 2) << "the newer request was not held";

    const auto landed = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < landed && QFileInfo::exists(older))
    {
        QCoreApplication::processEvents();
        QThread::msleep(2);
    }
    // The older answer was dropped, and what is shown is still what was shown before.
    EXPECT_FALSE(QFileInfo::exists(older));
    EXPECT_EQ(window.window->previewSequencePath(), shown);
    held.reset();

    ASSERT_TRUE(pumpUntil(
        [&window, &shown]() { return window.window->isIdle() && window.window->previewSequencePath() != shown; }));
    QFile manifest(window.window->previewSequencePath());
    ASSERT_TRUE(manifest.open(QIODevice::ReadOnly));
    const QString text = QString::fromUtf8(manifest.readAll());
    EXPECT_TRUE(text.contains(QFileInfo(fields[0]).fileName()));
    EXPECT_FALSE(text.contains(QFileInfo(fields[1]).fileName()));
    EXPECT_FALSE(text.contains(QFileInfo(fields[2]).fileName()));
}

TEST_F(AnalyzerTest, AProxyIsTheFileStretchedAsItIsShownInEightBits)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    window.window->optimize();
    ASSERT_TRUE(pumpUntil([&window]() { return window.window->isIdle() && window.window->imagesOptimized(); }));
    EXPECT_TRUE(context().errorTexts.isEmpty()) << context().errorTexts.join(QStringLiteral("; ")).toStdString();
    for (const QString& field : fields)
    {
        const QString proxy = window.window->proxyPathOf(field);
        ASSERT_FALSE(proxy.isEmpty()) << field.toStdString();
        const std::optional<ReadBack> written = readBack(session(), proxy);
        ASSERT_TRUE(written.has_value());
        EXPECT_EQ(written->type, an::SampleType::UInt8);
        EXPECT_EQ(written->width, 160u);
        // The sky at five per cent of full scale is stretched toward the display background; converted unstretched it
        // would sit at thirteen of two hundred and fifty-five.
        std::vector<double> sorted = written->fractions;
        std::nth_element(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2u),
                         sorted.end());
        EXPECT_GT(sorted[sorted.size() / 2u], 0.15) << proxy.toStdString();
    }
    // The preview now plays the proxies.
    ASSERT_TRUE(pumpUntil([&window, &fields]() {
        QFile manifest(window.window->previewSequencePath());
        return manifest.open(QIODevice::ReadOnly) &&
               QString::fromUtf8(manifest.readAll())
                   .contains(QFileInfo(window.window->proxyPathOf(fields[0])).fileName());
    }));
}

// On a page Image List Analyzer optimizes as its window does: started by the page's primary action, which is its
// optimize button, it writes the proxies the window writes, sample for sample. No progress window opens: the run is
// shown at the page's head, with Cancel.
TEST_F(AnalyzerTest, AppliesAsInAWindow)
{
    const QStringList fields = writeFields();
    std::vector<std::vector<double>> fromWindow;
    {
        AnalyzerWindow window;
        listed(window, fields);
        window.window->optimize();
        ASSERT_TRUE(pumpUntil([&window]() { return window.window->isIdle() && window.window->imagesOptimized(); }));
        for (const QString& field : fields)
        {
            const std::optional<ReadBack> proxy = readBack(session(), window.window->proxyPathOf(field));
            ASSERT_TRUE(proxy.has_value()) << field.toStdString();
            fromWindow.push_back(proxy->fractions);
        }
    }
    {
        const ProgressWindowsShown windows;
        PagedTool<ImageListAnalyzerProcess> paged(context(), kImageListAnalyzerTool);
        ASSERT_NE(paged.tool, nullptr);
        ASSERT_TRUE(paged.tool->isPresentedAsPage()) << "Image List Analyzer is a page";
        paged.tool->addItemsNonBlocking(fields);
        ASSERT_TRUE(pumpUntil([&paged, &fields]() {
            return paged.tool->isIdle() && paged.tool->fileList().paths().size() == fields.size();
        }));
        an::ui::ProcessPageLayout* const page = paged.tool->pageLayout();
        ASSERT_NE(page, nullptr);
        ASSERT_NE(page->cancelButton(), nullptr);
        ASSERT_TRUE(paged.tool->ui().optimizeButton->isEnabled());

        ASSERT_TRUE(paged.tool->triggerPrimaryAction()) << "the page's primary action is the optimize button";
        EXPECT_TRUE(paged.tool->runState().running());
        EXPECT_EQ(page->runBars(), 1) << "the run is shown at the page's head";
        EXPECT_TRUE(page->cancelButton()->isVisibleTo(paged.tool));
        ASSERT_TRUE(pumpUntil([&paged]() { return paged.tool->isIdle() && paged.tool->imagesOptimized(); }));
        EXPECT_EQ(windows.count(), 0) << "no progress window on a page";
        EXPECT_EQ(paged.tool->runState().phase, an::ui::ProcessRunState::Phase::Succeeded);
        EXPECT_TRUE(context().errorTexts.isEmpty()) << context().errorTexts.join(QStringLiteral("; ")).toStdString();
        for (qsizetype index = 0; index < fields.size(); ++index)
        {
            const std::optional<ReadBack> proxy = readBack(session(), paged.tool->proxyPathOf(fields[index]));
            ASSERT_TRUE(proxy.has_value()) << fields[index].toStdString();
            EXPECT_EQ(proxy->fractions, fromWindow[static_cast<std::size_t>(index)])
                << "the page wrote the proxy the window writes";
        }
    }
}

TEST_F(AnalyzerTest, ARemovedFilesProxyGoesWithIt)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    window.window->optimize();
    ASSERT_TRUE(pumpUntil([&window]() { return window.window->isIdle() && window.window->imagesOptimized(); }));
    const QString proxy = window.window->proxyPathOf(fields[1]);
    ASSERT_TRUE(QFileInfo::exists(proxy));
    window.window->removeItems({fields[1]});
    EXPECT_TRUE(window.window->proxyPathOf(fields[1]).isEmpty());
    ASSERT_TRUE(pumpUntil([&proxy]() { return !QFileInfo::exists(proxy); }));
    EXPECT_TRUE(window.window->imagesOptimized());
}

TEST_F(AnalyzerTest, AFileAddedAfterOptimizingHasNoProxyUntilAsked)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields.mid(0, 2));
    window.window->optimize();
    ASSERT_TRUE(pumpUntil([&window]() { return window.window->isIdle() && window.window->imagesOptimized(); }));
    listed(window, fields);
    EXPECT_FALSE(window.window->imagesOptimized());
    EXPECT_TRUE(window.window->proxyPathOf(fields[2]).isEmpty());
}

TEST_F(AnalyzerTest, TheLinearDisplayPlaysTheOriginalFilesAndAutostretchPlaysTheProxiesAgain)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    window.window->show();
    listed(window, fields);
    QComboBox* mode = displayModeOf(window);
    ASSERT_NE(mode, nullptr);
    const QStringList proxies = optimized(window, fields);
    ImageViewWidget* view = window.window->previewView()->getViewWidget();

    // The proxies hold the autostretch display, which the selector names, and are shown as they are.
    EXPECT_EQ(mode->currentText().toStdString(), "Autostretch");
    EXPECT_EQ(shownRepresentation(window), an::SampleType::UInt8);
    EXPECT_EQ(view->presentationRequest().stretch, an::PresentationStretch::Linear) << "a proxy is not stretched twice";
    QAction* play = playActionOf(window);
    ASSERT_NE(play, nullptr);
    EXPECT_TRUE(play->isEnabled());
    const std::vector<QDateTime> written = writtenAt(proxies);

    // The linear display shows the original files' own samples, and plays them.
    mode->setCurrentText(QStringLiteral("Linear"));
    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    EXPECT_EQ(mode->currentText().toStdString(), "Linear");
    EXPECT_EQ(shownRepresentation(window), an::SampleType::Float32);
    const std::optional<int> linear = paintedMedian(window);
    ASSERT_TRUE(linear.has_value());
    EXPECT_LT(*linear, 26) << "the sky at five per cent of full scale, unstretched, sits at thirteen";
    EXPECT_EQ(window.window->optimizationStatusText().toStdString(), "No Optimization Needed");
    EXPECT_FALSE(window.window->ui().optimizeButton->isEnabled()) << "every file has its proxy";
    play = playActionOf(window);
    ASSERT_NE(play, nullptr);
    EXPECT_TRUE(play->isEnabled()) << "the linear display plays the files themselves";

    // Back in the autostretch display the proxies play again, as they were written.
    mode->setCurrentText(QStringLiteral("Autostretch"));
    ASSERT_TRUE(pumpUntil([&window, &proxies]() { return settled(window) && previewPlays(window, proxies); }));
    EXPECT_EQ(writtenAt(proxies), written) << "no proxy was written again";
    EXPECT_EQ(mode->currentText().toStdString(), "Autostretch");
    EXPECT_EQ(shownRepresentation(window), an::SampleType::UInt8);
    EXPECT_EQ(view->presentationRequest().stretch, an::PresentationStretch::Linear);
    const std::optional<int> stretched = paintedMedian(window);
    ASSERT_TRUE(stretched.has_value());
    EXPECT_GT(*stretched, 38) << "the proxy's stretched sky";
    play = playActionOf(window);
    ASSERT_NE(play, nullptr);
    EXPECT_TRUE(play->isEnabled());
}

TEST_F(AnalyzerTest, EveryDisplayPlaysTheFilesWithoutAnyOptimization)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    window.window->show();
    listed(window, fields);
    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    QComboBox* mode = displayModeOf(window);
    ASSERT_NE(mode, nullptr);

    // Plays the list through, from its first frame, and says whether it reached the last.
    const auto playedThrough = [&window, &fields]() {
        auto* player = dynamic_cast<SequencePlayerControl*>(window.window->previewView()->sequencePlayer());
        QAction* play = playActionOf(window);
        if (player == nullptr || play == nullptr || !play->isEnabled())
        {
            return false;
        }
        player->setCurrentFrame(0u, {});
        if (!pumpUntil(
                [&window, player]() { return settled(window) && player->isIdle() && player->currentFrame() == 0u; }))
        {
            return false;
        }
        const std::uint64_t shownBefore = player->framesShown();
        play->trigger();
        return pumpUntil([player]() { return !player->isPlaying(); }) &&
               pumpUntil([&window]() { return settled(window); }) &&
               player->currentFrame() + 1u == static_cast<std::uint64_t>(fields.size()) &&
               player->framesShown() - shownBefore >= static_cast<std::uint64_t>(fields.size() - 1);
    };

    // Unoptimized, the autostretch display plays the files, stretching each frame as it is shown.
    EXPECT_EQ(mode->currentText().toStdString(), "Autostretch");
    EXPECT_EQ(window.window->optimizationStatusText().toStdString(), "Images Not Optimized");
    EXPECT_TRUE(playedThrough()) << "the autostretch display plays the files";
    EXPECT_TRUE(previewPlays(window, fields));
    EXPECT_EQ(shownRepresentation(window), an::SampleType::Float32);
    EXPECT_EQ(window.window->previewView()->getViewWidget()->presentationRequest().stretch,
              an::PresentationStretch::Automatic);

    // And so does the linear display.
    mode->setCurrentText(QStringLiteral("Linear"));
    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    EXPECT_EQ(window.window->optimizationStatusText().toStdString(), "No Optimization Needed");
    EXPECT_TRUE(playedThrough()) << "the linear display plays the files";
    EXPECT_FALSE(window.window->imagesOptimized());
    for (const QString& field : fields)
    {
        EXPECT_TRUE(window.window->proxyPathOf(field).isEmpty()) << "no proxy was written";
    }
}

TEST_F(AnalyzerTest, EachFileIsMeasuredOnceAndItsStatisticsShownWhenItsFrameIs)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    window.window->show();
    listed(window, fields);
    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    auto* player = dynamic_cast<SequencePlayerControl*>(window.window->previewView()->sequencePlayer());
    ASSERT_NE(player, nullptr);
    // The frames play in the list's order.
    const QStringList order = window.window->fileList().paths();
    ASSERT_EQ(order.size(), fields.size());

    // What the overlay and the histogram show of a file is what the file holds, measured as the view reads it.
    const auto shownAreTheFiles = [this, &window](const QString& field) {
        const std::optional<an::ui::ViewImageStatistics> shown = window.window->previewView()->previewStatistics();
        const std::shared_ptr<const an::ui::HistogramDisplayData> counted =
            window.window->ui().histogramWidget->getHistogram();
        an::Result<an::ui::ViewReadResult> read =
            an::ui::readViewImage(session(), an::ui::ViewReadRequest{.path = field}, {}, nullptr);
        if (!shown.has_value() || counted == nullptr || !counted->isValid() || !read.hasValue())
        {
            return false;
        }
        const an::Result<an::ui::ViewImageStatistics> measured = an::ui::measureViewImage(session(), read->asset, {});
        const an::Result<an::ui::HistogramDisplayData> counts = an::ui::countHistogram(
            session(), read->asset, window.window->ui().histogramWidget->getHistogramResolution());
        return measured.hasValue() && counts.hasValue() && shown->channels == measured->channels &&
               shown->channel[0].median == measured->channel[0].median &&
               shown->channel[0].mean == measured->channel[0].mean &&
               counted->channels.front().bins == counts->channels.front().bins;
    };
    const auto stepTo = [&window, player](const std::uint64_t frame) {
        player->setCurrentFrame(frame, {});
        return pumpUntil([&window, player, frame]() {
            return settled(window) && player->isIdle() && player->currentFrame() == frame &&
                   window.window->previewView()->previewStatistics().has_value();
        });
    };
    EXPECT_TRUE(shownAreTheFiles(order[0]));
    EXPECT_EQ(window.window->filesMeasured(), 1u);

    ASSERT_TRUE(stepTo(1u));
    EXPECT_TRUE(shownAreTheFiles(order[1]));
    EXPECT_EQ(window.window->filesMeasured(), 2u);

    // A frame shown again shows its file's statistics, measured by nothing.
    ASSERT_TRUE(stepTo(0u));
    EXPECT_TRUE(shownAreTheFiles(order[0]));
    EXPECT_EQ(window.window->filesMeasured(), 2u);

    // The optimization measures the file it has not, as it reads it, and the proxies show their files' statistics.
    const QStringList proxies = optimized(window, fields);
    EXPECT_EQ(window.window->filesMeasured(), 3u);
    for (std::uint64_t frame = 0u; frame < static_cast<std::uint64_t>(fields.size()); ++frame)
    {
        ASSERT_TRUE(stepTo(frame));
        EXPECT_EQ(shownRepresentation(window), an::SampleType::UInt8) << "a proxy is shown";
        EXPECT_TRUE(shownAreTheFiles(order[static_cast<qsizetype>(frame)])) << "frame " << frame;
    }
    EXPECT_EQ(window.window->filesMeasured(), 3u);
}

// A copy of the summary of the image chosen gives its text as it reads, the file's name and path whole: the marks that
// let them break between their parts on screen are the layout's alone, so a path copied from the summary pastes into a
// file dialog or a file manager as it is.
TEST_F(AnalyzerTest, ACopyOfTheSummaryGivesTheFilesNameAndPathWhole)
{
    // A name as a capture program writes it, which the summary breaks between its parts on screen.
    const QString path = temporaryPath(QStringLiteral("2023-10-10_00-19-34__21.00_180.00s_0000.fits"));
    ASSERT_TRUE(writeShiftedField(session(), path, makeStarField(160u, 120u), 0.0, 0.0, false));
    AnalyzerWindow window;
    listed(window, {path});
    QTextEdit* const summary = window.window->ui().imageSummary;
    ASSERT_NE(summary, nullptr);
    const QString name = QFileInfo(path).fileName();
    const QChar mark(0x200B);
    ASSERT_TRUE(pumpUntil([&]() {
        const QString shown = summary->toPlainText();
        return settled(window) && shown.contains(mark) && QString(shown).remove(mark).contains(name);
    })) << "the summary says the file's name, free to break between its parts";

    summary->selectAll();
    summary->copy();
    const QMimeData* const copied = QApplication::clipboard()->mimeData();
    ASSERT_NE(copied, nullptr);
    const QString text = copied->text();
    EXPECT_FALSE(text.contains(mark)) << "the copy carries the layout's break marks";
    EXPECT_TRUE(text.contains(name)) << text.toStdString();
    EXPECT_TRUE(text.contains(path) || text.contains(QDir::toNativeSeparators(path)))
        << "the path pastes as it is: " << text.toStdString();
    EXPECT_FALSE(copied->html().contains(mark)) << "the formatted copy carries the break marks";
    EXPECT_TRUE(summary->toPlainText().contains(mark)) << "the summary keeps its break points on screen";
}

TEST_F(AnalyzerTest, AListIsFittedToThePreviewWhenItIsFirstShown)
{
    QStringList large;
    QStringList small;
    for (int index = 0; index < 2; ++index)
    {
        large << temporaryPath(QStringLiteral("large_%1.fits").arg(index));
        small << temporaryPath(QStringLiteral("small_%1.fits").arg(index));
        ASSERT_TRUE(writeFlatFrame(session(), large.back(), 3000u, 2000u, 1u, 0.1, an::SampleType::UInt16));
        ASSERT_TRUE(writeFlatFrame(session(), small.back(), 600u, 900u, 1u, 0.1, an::SampleType::UInt16));
    }
    AnalyzerWindow window;
    window.window->resize(1400, 1000);
    window.window->show();
    ImageViewControl* preview = window.window->previewView();
    ImageViewWidget* view = preview->getViewWidget();
    const auto fitted = [preview, view]() {
        const QSize viewport = preview->getScrollArea()->viewport()->size();
        const QSize image = view->imageSize();
        const double scale = view->getCurrentScaleFactor();
        const double expected = (std::min)(static_cast<double>(viewport.width()) / image.width(),
                                           static_cast<double>(viewport.height()) / image.height());
        return std::abs(scale - expected) <= expected * 0.02 + 1e-3;
    };
    listed(window, large);
    ASSERT_TRUE(pumpUntil([&window, &large]() { return settled(window) && previewPlays(window, large); }));
    EXPECT_EQ(view->imageSize(), QSize(3000, 2000));
    EXPECT_TRUE(pumpUntil(fitted)) << "scale " << view->getCurrentScaleFactor();
    EXPECT_LT(view->getCurrentScaleFactor(), 1.0);

    // The person's zoom is kept while the frames keep their size.
    preview->zoomIn();
    const double zoomed = view->getCurrentScaleFactor();
    window.window->removeItems({large[1]});
    ASSERT_TRUE(pumpUntil([&window, &large]() {
        return settled(window) && previewPlays(window, {large[0]}) && !previewPlays(window, {large[1]});
    }));
    EXPECT_DOUBLE_EQ(view->getCurrentScaleFactor(), zoomed);

    // A new list is fitted again.
    window.window->ui().clearAll->click();
    ASSERT_TRUE(pumpUntil([&window]() { return settled(window) && window.window->fileList().paths().isEmpty(); }));
    listed(window, small);
    ASSERT_TRUE(pumpUntil([&window, &small]() { return settled(window) && previewPlays(window, small); }));
    EXPECT_EQ(view->imageSize(), QSize(600, 900));
    EXPECT_TRUE(pumpUntil(fitted)) << "scale " << view->getCurrentScaleFactor();
}

TEST_F(AnalyzerTest, TheProxiesLeaveThePreviewAtOnceWhenTheLinearDisplayIsChosen)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    window.window->show();
    listed(window, fields);
    const QStringList proxies = optimized(window, fields);
    QComboBox* mode = displayModeOf(window);
    ASSERT_NE(mode, nullptr);
    ASSERT_TRUE(window.window->previewView()->hasImage());

    // The files' sequence waits for the session, which the case holds, so what the preview shows until it lands is
    // seen.
    std::optional<an::Result<an::consumer::OperationScope>> held;
    held.emplace(session().admit(an::consumer::OperationRequest{.purpose = an::consumer::OperationPurpose::Batch}));
    ASSERT_TRUE(held->hasValue());
    mode->setCurrentText(QStringLiteral("Linear"));
    EXPECT_TRUE(pumpUntil([&window]() { return !window.window->previewView()->hasImage(); }))
        << "a proxy shown in the linear display would show what that display is not";
    EXPECT_TRUE(previewPlays(window, proxies)) << "the files are still on their way";
    held.reset();

    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    EXPECT_TRUE(window.window->previewView()->hasImage());
    EXPECT_EQ(shownRepresentation(window), an::SampleType::Float32);
}

TEST_F(AnalyzerTest, TheProxiesPlayOnlyThroughTheStretchTheyHold)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    window.window->show();
    listed(window, fields);
    const QStringList held = optimized(window, fields);
    ImageViewWidget* view = window.window->previewView()->getViewWidget();
    const AutostretchParams heldStretch = view->getAutostretchSettings();
    AutostretchParams brighter = heldStretch;
    brighter.targetBackground = heldStretch.targetBackground + 0.2;

    // Other settings, set as the Autostretch Settings window sets them, show the original files stretched through them.
    view->setAutostretchSettings(brighter);
    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    EXPECT_EQ(shownRepresentation(window), an::SampleType::Float32);
    EXPECT_EQ(view->presentationRequest().stretch, an::PresentationStretch::Automatic);
    EXPECT_FALSE(window.window->imagesOptimized());
    EXPECT_EQ(window.window->optimizationStatusText().toStdString(), "Images Not Optimized");
    EXPECT_TRUE(window.window->ui().optimizeButton->isEnabled());

    // The settings the proxies hold bring them back, as they were written.
    const std::vector<QDateTime> written = writtenAt(held);
    view->setAutostretchSettings(heldStretch);
    ASSERT_TRUE(pumpUntil([&window, &held]() { return settled(window) && previewPlays(window, held); }));
    EXPECT_EQ(writtenAt(held), written) << "no proxy was written again";
    EXPECT_TRUE(window.window->imagesOptimized());

    // Optimizing under the other settings writes proxies that hold them, in place of the others.
    const std::optional<double> heldMedian = fileMedian(session(), held[0]);
    ASSERT_TRUE(heldMedian.has_value());
    view->setAutostretchSettings(brighter);
    ASSERT_TRUE(pumpUntil([&window, &fields]() { return settled(window) && previewPlays(window, fields); }));
    const QStringList rewritten = optimized(window, fields);
    ASSERT_EQ(rewritten.size(), held.size());
    for (qsizetype index = 0; index < held.size(); ++index)
    {
        EXPECT_NE(rewritten[index], held[index]);
        EXPECT_FALSE(QFileInfo::exists(held[index])) << "a proxy of the other stretch goes";
    }
    const std::optional<double> brighterMedian = fileMedian(session(), rewritten[0]);
    ASSERT_TRUE(brighterMedian.has_value());
    EXPECT_GT(*brighterMedian, *heldMedian + 0.1) << "the new proxy holds the brighter background";
}

TEST_F(AnalyzerTest, ExportSequenceOpensOverTheOriginalFiles)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    window.window->exportSequence();
    ExportSequenceControl* opened = nullptr;
    ASSERT_TRUE(pumpUntil([&opened]() {
        for (QWidget* widget : QApplication::topLevelWidgets())
        {
            if (auto* control = dynamic_cast<ExportSequenceControl*>(widget);
                control != nullptr && control->isVisible())
            {
                opened = control;
                return true;
            }
        }
        return false;
    }));
    EXPECT_TRUE(context().errorTexts.isEmpty());
    opened->close();
    QCoreApplication::processEvents();
}

TEST_F(AnalyzerTest, ThePlaybackRateIsWhatTheWindowKeeps)
{
    AnalyzerWindow window;
    window.window->deserialize_json_settings(R"({"version":1,"params":{"fps":12.0}})");
    nlohmann::json stored = nlohmann::json::parse(window.window->serialize_json_settings());
    EXPECT_DOUBLE_EQ(stored["params"].value("fps", 0.0), 12.0);
    window.window->deserialize_json_settings(R"({"version":1,"params":{"fps":500.0}})");
    stored = nlohmann::json::parse(window.window->serialize_json_settings());
    EXPECT_DOUBLE_EQ(stored["params"].value("fps", 0.0), 60.0);
    window.window->deserialize_json_settings("not json");
    stored = nlohmann::json::parse(window.window->serialize_json_settings());
    EXPECT_DOUBLE_EQ(stored["params"].value("fps", 0.0), 60.0);
}

TEST_F(AnalyzerTest, ThePlayersRateSurvivesTheListChanging)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    ASSERT_TRUE(
        pumpUntil([&window]() { return window.window->isIdle() && !window.window->previewSequencePath().isEmpty(); }));
    const auto player = [&window]() {
        return dynamic_cast<SequencePlayerControl*>(window.window->previewView()->sequencePlayer());
    };
    ASSERT_NE(player(), nullptr);
    player()->setFramesPerSecond(7.0);
    ASSERT_DOUBLE_EQ(player()->framesPerSecond(), 7.0);

    // The preview is made again over the list that is left, at the rate the person chose.
    const QString shown = window.window->previewSequencePath();
    window.window->removeItems({fields[2]});
    ASSERT_TRUE(pumpUntil(
        [&window, &shown]() { return window.window->isIdle() && window.window->previewSequencePath() != shown; }));
    ASSERT_NE(player(), nullptr);
    EXPECT_DOUBLE_EQ(player()->framesPerSecond(), 7.0);
    const nlohmann::json stored = nlohmann::json::parse(window.window->serialize_json_settings());
    EXPECT_DOUBLE_EQ(stored["params"].value("fps", 0.0), 7.0);
}

// ---- What the analyzer measures of each frame, and what it does with the list.

/// The columns the measurement fills, by their header.
[[nodiscard]] int columnTitled(const AnalyzerWindow& window, const QString& title)
{
    QTableWidget* const table = window.window->ui().tableWidget;
    for (int column = 0; column < table->columnCount(); ++column)
    {
        const QTableWidgetItem* const header = table->horizontalHeaderItem(column);
        if (header != nullptr && header->text().startsWith(title))
        {
            return column;
        }
    }
    return -1;
}

/// The text of a file's cell in a column, or nothing when the file or the column is not there.
[[nodiscard]] std::optional<QString> cellOf(const AnalyzerWindow& window, const QString& path, const QString& title)
{
    const int row = window.window->fileList().rowOf(path);
    const int column = columnTitled(window, title);
    QTableWidget* const table = window.window->ui().tableWidget;
    if (row < 0 || column < 0 || table->item(row, column) == nullptr)
    {
        return std::nullopt;
    }
    return table->item(row, column)->text();
}

/// Measures the listed frames and waits until the window is idle again.
void measured(AnalyzerWindow& window)
{
    window.window->measureFrames();
    ASSERT_TRUE(pumpUntil([&window]() { return settled(window); }));
}

// Each frame is measured on the thread pool: its stars, their median full width, eccentricity and signal to noise,
// and its sky's level and noise; a column of figures orders the frames by them, either way round.
TEST_F(AnalyzerTest, MeasuringFillsEachFramesFiguresAndAColumnOrdersThem)
{
    QStringList paths;
    for (const double sigma : {1.0, 2.2, 1.6})
    {
        const StarField field = an::tests::processes::stars::makeShapedStarField(sigma, sigma, 200u, 160u);
        const QString path = temporaryPath(QStringLiteral("width_%1.fits").arg(sigma));
        ASSERT_TRUE(writeShiftedField(session(), path, field, 0.0, 0.0, false));
        paths << path;
    }
    AnalyzerWindow window;
    listed(window, paths);
    measured(window);
    for (const QString& path : paths)
    {
        const an::ui::processes::ImageListFrameMeasurement* measurement = window.window->measurementOf(path);
        ASSERT_NE(measurement, nullptr) << path.toStdString();
        ASSERT_TRUE(measurement->figures.has_value()) << measurement->failure.toStdString();
        EXPECT_GT(measurement->figures->stars, 5u);
        ASSERT_TRUE(measurement->figures->fullWidth.has_value());
        EXPECT_TRUE(measurement->figures->eccentricity.has_value());
        EXPECT_TRUE(measurement->figures->signalToNoise.has_value());
        for (const char* title : {"Stars", "FWHM", "Eccentricity", "Background", "Noise", "SNR"})
        {
            const std::optional<QString> cell = cellOf(window, path, QString::fromLatin1(title));
            ASSERT_TRUE(cell.has_value()) << title;
            EXPECT_FALSE(cell->isEmpty()) << title;
            EXPECT_NE(*cell, QStringLiteral("-")) << title;
        }
    }
    // The narrowest stars first, then the widest first.
    QHeaderView* const header = window.window->ui().tableWidget->horizontalHeader();
    const int fwhm = columnTitled(window, QStringLiteral("FWHM"));
    ASSERT_GE(fwhm, 0);
    const QStringList narrowestFirst{paths[0], paths[2], paths[1]};
    Q_EMIT header->sectionClicked(fwhm);
    const QStringList first = window.window->fileList().paths();
    Q_EMIT header->sectionClicked(fwhm);
    const QStringList second = window.window->fileList().paths();
    const QStringList widestFirst{paths[1], paths[2], paths[0]};
    EXPECT_TRUE((first == widestFirst && second == narrowestFirst) ||
                (first == narrowestFirst && second == widestFirst))
        << first.join(QStringLiteral(", ")).toStdString();
}

// Measuring returns at once and measures nothing on the GUI thread; a stop keeps every frame measured before it, and a
// frame not measured shows nothing.
TEST_F(AnalyzerTest, MeasuringRunsOnTheThreadPoolAndAStopKeepsWhatWasMeasured)
{
    const StarField field = makeStarField(480u, 360u);
    QStringList paths;
    for (int index = 0; index < 8; ++index)
    {
        const QString path = temporaryPath(QStringLiteral("stop_%1.fits").arg(index));
        ASSERT_TRUE(writeShiftedField(session(), path, field, index * 1.0, 0.0, false));
        paths << path;
    }
    AnalyzerWindow window;
    listed(window, paths);
    const auto measuredCount = [&window, &paths]() {
        return std::count_if(paths.cbegin(), paths.cend(),
                             [&window](const QString& path) { return window.window->measurementOf(path) != nullptr; });
    };
    window.window->measureFrames();
    EXPECT_EQ(measuredCount(), 0) << "measuring returns before a frame is measured";
    EXPECT_FALSE(window.window->isIdle());
    ASSERT_TRUE(pumpUntil([&measuredCount]() { return measuredCount() >= 1; }));
    EXPECT_TRUE(window.window->cancelRun());
    ASSERT_TRUE(pumpUntil([&window]() { return settled(window); }));
    const auto kept = measuredCount();
    EXPECT_GE(kept, 1);
    EXPECT_LT(kept, paths.size()) << "the stop left frames unmeasured";
    for (const QString& path : paths)
    {
        const std::optional<QString> stars = cellOf(window, path, QStringLiteral("Stars"));
        ASSERT_TRUE(stars.has_value());
        EXPECT_EQ(stars->isEmpty(), window.window->measurementOf(path) == nullptr) << path.toStdString();
    }
}

// A run refuses another one and what reads the list it works on, so none of it is offered while one works: a press of
// Measure Frames during an optimization did nothing, though the button was lit.
TEST_F(AnalyzerTest, WhatARunRefusesIsNotOfferedWhileItWorks)
{
    const QStringList fields = writeFields();
    AnalyzerWindow window;
    listed(window, fields);
    const an::ui::processes::ImageListAnalyzerProcessUiElements& ui = window.window->ui();
    const auto expectOffered = [&ui](const QList<const QPushButton*>& offered, const char* when) {
        for (const QPushButton* const button :
             {ui.optimizeButton, ui.measureButton, ui.exportListButton, ui.sendToButton})
        {
            EXPECT_EQ(button->isEnabled(), offered.contains(button))
                << button->objectName().toStdString() << " " << when;
        }
    };
    expectOffered({ui.optimizeButton, ui.measureButton, ui.exportListButton, ui.sendToButton}, "before a run");

    window.window->optimize();
    ASSERT_TRUE(window.window->runState().running());
    expectOffered({}, "while the optimization works");
    ASSERT_TRUE(pumpUntil([&window]() { return window.window->isIdle() && window.window->imagesOptimized(); }));
    expectOffered({ui.measureButton, ui.exportListButton, ui.sendToButton}, "once every file has its proxy");

    window.window->ui().clearAll->click();
    listed(window, fields);
    window.window->measureFrames();
    ASSERT_TRUE(window.window->runState().running());
    expectOffered({}, "while the measurement works");
    ASSERT_TRUE(pumpUntil([&window]() { return settled(window); }));
    expectOffered({ui.optimizeButton, ui.exportListButton, ui.sendToButton}, "once every file is measured");
}

// Frames without stars - a planet's disk, a daytime picture of eight-bit colour, a smooth gradient - are measured
// like any other: no error, no star figure, the sky's level and noise; the summary says that no star was found.
TEST_F(AnalyzerTest, AFrameWithoutStarsIsMeasuredWithoutStarFigures)
{
    const QString disk = temporaryPath(QStringLiteral("planet.fits"));
    ASSERT_TRUE(writeFrame(session(), disk, 240u, 180u, 1u, an::SampleType::Float32,
                           [](std::uint32_t x, std::uint32_t y, std::uint32_t) {
                               const double dx = static_cast<double>(x) - 120.0;
                               const double dy = static_cast<double>(y) - 90.0;
                               const double r = std::sqrt(dx * dx + dy * dy) / 60.0;
                               const double bands = 0.05 * std::sin(static_cast<double>(y) / 6.0);
                               return 0.01 + (r < 1.0 ? 0.55 * (1.0 - 0.4 * r * r) + bands : 0.0);
                           }));
    const QString daytime = temporaryPath(QStringLiteral("daytime.tiff"));
    ASSERT_TRUE(writeFrame(session(), daytime, 200u, 150u, 3u, an::SampleType::UInt8,
                           [](std::uint32_t x, std::uint32_t y, std::uint32_t c) {
                               return 0.2 + 0.5 * static_cast<double>(x) / 200.0 + 0.1 * static_cast<double>(c) +
                                      0.1 * static_cast<double>(y) / 150.0;
                           }));
    const QString gradient = temporaryPath(QStringLiteral("gradient.fits"));
    ASSERT_TRUE(writeFrame(session(), gradient, 160u, 120u, 1u, an::SampleType::UInt16,
                           [](std::uint32_t x, std::uint32_t y, std::uint32_t) {
                               return 0.1 + 0.3 * static_cast<double>(x + y) / 280.0;
                           }));
    const QStringList paths{disk, daytime, gradient};
    AnalyzerWindow window;
    listed(window, paths);
    measured(window);
    EXPECT_TRUE(context().errorTexts.isEmpty()) << context().errorTexts.join(QStringLiteral("; ")).toStdString();
    for (const QString& path : {daytime, gradient})
    {
        SCOPED_TRACE(path.toStdString());
        const an::ui::processes::ImageListFrameMeasurement* measurement = window.window->measurementOf(path);
        ASSERT_NE(measurement, nullptr);
        ASSERT_TRUE(measurement->figures.has_value()) << measurement->failure.toStdString();
        EXPECT_EQ(measurement->figures->stars, 0u);
        EXPECT_EQ(cellOf(window, path, QStringLiteral("Stars")), QStringLiteral("0"));
        for (const char* title : {"FWHM", "Eccentricity", "SNR"})
        {
            EXPECT_EQ(cellOf(window, path, QString::fromLatin1(title)), QStringLiteral("-")) << title;
        }
        for (const char* title : {"Background", "Noise"})
        {
            const std::optional<QString> cell = cellOf(window, path, QString::fromLatin1(title));
            ASSERT_TRUE(cell.has_value()) << title;
            EXPECT_FALSE(cell->isEmpty() || *cell == QStringLiteral("-")) << title;
        }
    }
    const an::ui::processes::ImageListFrameMeasurement* planet = window.window->measurementOf(disk);
    ASSERT_NE(planet, nullptr);
    ASSERT_TRUE(planet->figures.has_value()) << planet->failure.toStdString();
    // The summary of a frame without stars says so.
    const int row = window.window->fileList().rowOf(gradient);
    ASSERT_GE(row, 0);
    window.window->ui().tableWidget->selectRow(row);
    ASSERT_TRUE(pumpUntil([&window]() { return settled(window); }));
    EXPECT_TRUE(window.window->ui().imageSummary->toPlainText().contains(QStringLiteral("No star was found"),
                                                                         Qt::CaseInsensitive))
        << window.window->ui().imageSummary->toPlainText().toStdString();
}

// A frame that cannot be measured says why in its row, and the others are measured all the same.
TEST_F(AnalyzerTest, AFrameThatCannotBeMeasuredSaysWhyInItsRow)
{
    const QStringList paths = writeFields();
    AnalyzerWindow window;
    listed(window, paths);
    ASSERT_TRUE(QFile::remove(paths[1]));
    measured(window);
    const an::ui::processes::ImageListFrameMeasurement* gone = window.window->measurementOf(paths[1]);
    ASSERT_NE(gone, nullptr);
    EXPECT_FALSE(gone->figures.has_value());
    EXPECT_FALSE(gone->failure.isEmpty());
    EXPECT_EQ(cellOf(window, paths[1], QStringLiteral("Stars")), QStringLiteral("Failed"));
    const int row = window.window->fileList().rowOf(paths[1]);
    const int column = columnTitled(window, QStringLiteral("Stars"));
    ASSERT_GE(row, 0);
    ASSERT_GE(column, 0);
    EXPECT_EQ(window.window->ui().tableWidget->item(row, column)->toolTip(), gone->failure);
    for (const QString& path : {paths[0], paths[2]})
    {
        const an::ui::processes::ImageListFrameMeasurement* measurement = window.window->measurementOf(path);
        ASSERT_NE(measurement, nullptr);
        EXPECT_TRUE(measurement->figures.has_value()) << measurement->failure.toStdString();
    }
}

// Several rows can be selected; Remove Selected removes them all and Export List writes the paths kept, one per line,
// in the list's order.
TEST_F(AnalyzerTest, SeveralRowsAreRemovedAndTheListKeptIsExported)
{
    QStringList paths = writeFields();
    const QString fourth = temporaryPath(QStringLiteral("field_3.fits"));
    ASSERT_TRUE(writeShiftedField(session(), fourth, makeStarField(160u, 120u), 6.0, 3.0, false));
    paths << fourth;
    AnalyzerWindow window;
    listed(window, paths);
    QTableWidget* const table = window.window->ui().tableWidget;
    table->clearSelection();
    const QStringList listedOrder = window.window->fileList().paths();
    for (const int row : {0, 2})
    {
        table->selectionModel()->select(table->model()->index(row, 0),
                                        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
    const QStringList chosen = window.window->selectedPaths();
    ASSERT_EQ(chosen, (QStringList{listedOrder[0], listedOrder[2]}));
    QPushButton* const remove = window.window->findChild<QPushButton*>(QStringLiteral("removeSelected"));
    ASSERT_NE(remove, nullptr);
    remove->click();
    ASSERT_TRUE(pumpUntil([&window]() { return settled(window); }));
    const QStringList kept{listedOrder[1], listedOrder[3]};
    EXPECT_EQ(window.window->fileList().paths(), kept);

    const QString exported = temporaryPath(QStringLiteral("kept.txt"));
    const an::Status written = window.window->exportList(exported);
    ASSERT_TRUE(written.ok()) << written.message();
    QFile file(exported);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    EXPECT_EQ(lines, kept);
}

// Send To hands the selection to a standalone tool: its window opens, or the one open is shown, and lists each file
// once, however often it is sent.
TEST_F(AnalyzerTest, SendToAddsTheSelectionToTheToolsListOnce)
{
    const QStringList paths = writeFields();
    AnalyzerWindow window;
    listed(window, paths);
    QTableWidget* const table = window.window->ui().tableWidget;
    table->clearSelection();
    for (const int row : {0, 2})
    {
        table->selectionModel()->select(table->model()->index(row, 0),
                                        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
    const QStringList chosen = window.window->selectedPaths();
    ASSERT_EQ(chosen.size(), 2);
    const auto registrations = [this]() {
        std::vector<ImageRegistrationProcess*> open;
        for (TopLevelProcessBaseControl* process : context().openProcesses)
        {
            if (auto* registration = dynamic_cast<ImageRegistrationProcess*>(process))
            {
                open.push_back(registration);
            }
        }
        return open;
    };
    for (int send = 0; send < 2; ++send)
    {
        SCOPED_TRACE(send);
        window.window->sendSelectionTo(an::ui::ProcessLauncher::WorkflowTool::Registration);
        ASSERT_EQ(registrations().size(), 1u) << "one window, opened once and shown after";
        ImageRegistrationProcess* const registration = registrations().front();
        ASSERT_TRUE(pumpUntil(
            [registration]() { return registration->isIdle() && registration->fileList().paths().size() == 2; }));
        QStringList listedThere = registration->fileList().paths();
        QStringList sent = chosen;
        listedThere.sort();
        sent.sort();
        EXPECT_EQ(listedThere, sent);
    }
    ImageRegistrationProcess* const registration = registrations().front();
    registration->setAttribute(Qt::WA_DeleteOnClose, true);
    registration->close();
    ASSERT_TRUE(pumpUntil([&registrations]() { return registrations().empty(); }));
}

TEST_F(AnalyzerTest, ClosingTheWindowWhileItOptimizesWaitsForNothing)
{
    const QStringList fields = writeFields();
    auto* window = new ImageListAnalyzerProcess();
    window->setAttribute(Qt::WA_DeleteOnClose, true);
    window->addItemsNonBlocking(fields);
    ASSERT_TRUE(pumpUntil(
        [window, &fields]() { return window->isIdle() && window->fileList().paths().size() == fields.size(); }));
    window->optimize();
    window->close();
    for (int round = 0; round < 50; ++round)
    {
        QCoreApplication::processEvents();
    }
    QThreadPool::globalInstance()->waitForDone();
    QCoreApplication::processEvents();
    SUCCEED();
}

} // namespace
} // namespace an::tests::processes::workflow

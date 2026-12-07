// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// A benchmark of every registered process that runs over one image: each is launched through its own descriptor over a
/// frame made for it, as the launcher launches it on the active view, run once with the values it opens with, and timed
/// from the run's start until its result has landed and every view and window is idle again.
///
/// How a run starts depends on what the descriptor launches. A window with a real-time preview is applied as its Apply
/// button applies it (`applyProcess`), and its run telemetry says how the run came back. Any other window is applied
/// with the Ok or Apply button of its button box; it has landed when the target's image was replaced, a new view was
/// made or an error was reported. An action that runs without a window (a channel extraction, a conversion) is timed
/// from its launch the same way. A row is one run, and its status says how it came back - `ok`, `failed`, `discarded`,
/// `cancelled`, a timeout, or why it could not be run - so a process that needs more than one image reports that
/// rather than a time.
///
/// It runs when AN_BENCH_PROCESSES names the processes, and is skipped otherwise. The knobs:
///
/// - `AN_BENCH_PROCESSES`: `all`, or descriptor ids separated by commas. Unset: the case is skipped.
/// - `AN_BENCH_SKIP`: descriptor ids separated by commas that are not run.
/// - `AN_BENCH_IMAGE`: `synthetic:<uint16 or float32>:<width>x<height>`, a starry sky the case makes;
///   `synthetic:float32:4000x3000` by default.
/// - `AN_BENCH_WIDTH`: the session's width; the host's by default.
/// - `AN_BENCH_REPEATS`: the runs of each process, each over a frame made for it; 1 by default.
/// - `AN_BENCH_PATIENCE`: the seconds a window may take to open, or a run to land; 600 by default.
/// - `AN_BENCH_TRACE`: a file the case appends one tab-separated row per run to, the header first.
///
/// The frame is colour unless the descriptor admits grey images only. Each process runs under a process context of its
/// own, so the views its runs made go before the next process starts. Times are wall times read between turns of the
/// GUI thread's event loop and carry a few milliseconds of resolution: compare processes that take tens of
/// milliseconds or more, and compare builds by alternating runs of each on one quiet host.

#include "Test_ProcessesShared/ProcessesSharedTestSupport.h"

#include "app/ProcessRegistry.h"
#include "controls/ImageRTPreviewControl.h"

#include <QAbstractButton>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace
{

using an::tests::processes::Channels;
using an::tests::processes::InstalledContext;
using an::tests::processes::makeTargetView;
using an::tests::processes::openProcessContext;
using an::tests::processes::ProcessTestContext;
using an::tests::processes::ViewHandle;
using an::tests::processes::shared::openedProcessWindows;
using an::tests::processes::shared::RegistrySnapshot;
using an::ui::process_registry::ProcessDescriptor;
using an::ui::process_registry::ProcessLaunchMode;
using Clock = std::chrono::steady_clock;

/// The knobs a run is given.
struct BenchKnobs
{
    QStringList processes;
    QStringList skipped;
    bool everyProcess = false;
    bool floatingFrame = true;
    std::uint32_t width = 4000u;
    std::uint32_t height = 3000u;
    std::uint32_t sessionWidth = 0u;
    int repeats = 1;
    std::chrono::seconds patience{600};
    QString trace;
};

/// A whole number a knob states, or the default when it states none or no number.
[[nodiscard]] int knobNumber(const char* name, int fallback)
{
    bool parsed = false;
    const int value = qEnvironmentVariable(name).toInt(&parsed);
    return parsed && value > 0 ? value : fallback;
}

/// Reads the knobs; fails the case on a frame it cannot make.
[[nodiscard]] std::optional<BenchKnobs> readKnobs()
{
    BenchKnobs knobs;
    const QString named = qEnvironmentVariable("AN_BENCH_PROCESSES").trimmed();
    knobs.everyProcess = named.compare(QStringLiteral("all"), Qt::CaseInsensitive) == 0;
    knobs.processes = named.split(QLatin1Char(','), Qt::SkipEmptyParts);
    knobs.skipped = qEnvironmentVariable("AN_BENCH_SKIP").split(QLatin1Char(','), Qt::SkipEmptyParts);
    const QString image = qEnvironmentVariable("AN_BENCH_IMAGE", QStringLiteral("synthetic:float32:4000x3000"));
    const QStringList parts = image.split(QLatin1Char(':'));
    if (parts.empty() || parts[0] != QStringLiteral("synthetic"))
    {
        ADD_FAILURE() << "AN_BENCH_IMAGE names no synthetic frame: " << image.toStdString();
        return std::nullopt;
    }
    if (parts.size() > 1)
    {
        if (parts[1] != QStringLiteral("float32") && parts[1] != QStringLiteral("uint16"))
        {
            ADD_FAILURE() << "no synthetic representation " << parts[1].toStdString();
            return std::nullopt;
        }
        knobs.floatingFrame = parts[1] == QStringLiteral("float32");
    }
    if (parts.size() > 2)
    {
        const QStringList size = parts[2].split(QLatin1Char('x'));
        bool wide = false;
        bool high = false;
        knobs.width = size.size() == 2 ? size[0].toUInt(&wide) : 0u;
        knobs.height = size.size() == 2 ? size[1].toUInt(&high) : 0u;
        if (!wide || !high || knobs.width == 0u || knobs.height == 0u)
        {
            ADD_FAILURE() << "not a size: " << parts[2].toStdString();
            return std::nullopt;
        }
    }
    const unsigned host = std::thread::hardware_concurrency();
    knobs.sessionWidth =
        static_cast<std::uint32_t>(knobNumber("AN_BENCH_WIDTH", host == 0u ? 4 : static_cast<int>(host)));
    knobs.repeats = knobNumber("AN_BENCH_REPEATS", 1);
    knobs.patience = std::chrono::seconds(knobNumber("AN_BENCH_PATIENCE", 600));
    knobs.trace = qEnvironmentVariable("AN_BENCH_TRACE");
    return knobs;
}

/// Whether the run is asked to run a process.
[[nodiscard]] bool isSelected(const BenchKnobs& knobs, const ProcessDescriptor& descriptor)
{
    const QString id = QString::fromStdString(descriptor.id);
    if (knobs.skipped.contains(id))
    {
        return false;
    }
    return knobs.everyProcess || knobs.processes.contains(id);
}

// ---- The frame: the starry sky the real-time preview's benchmark makes, so the two read alike.

/// A 64-bit mix of three coordinates, for the frame's noise and stars.
[[nodiscard]] std::uint64_t mixed(std::uint64_t a, std::uint64_t b, std::uint64_t c)
{
    std::uint64_t value = a * 0x9E3779B97F4A7C15ull ^ (b + 0x632BE59BD9B4E019ull) * 0xBF58476D1CE4E5B9ull ^
                          (c + 0x85EBCA77C2B2AE63ull) * 0x94D049BB133111EBull;
    value ^= value >> 31u;
    value *= 0xBF58476D1CE4E5B9ull;
    value ^= value >> 29u;
    return value;
}

/// One sample in sixteen-bit codes, before any rounding: a sky of about 2,000 codes on a gentle gradient, noise of
/// about 120 codes, and a star in most cells of a 160-pixel grid, each channel at a gain of its own.
[[nodiscard]] double skyCodes(std::uint32_t x, std::uint32_t y, std::uint32_t channel)
{
    constexpr double kGains[3] = {1.0, 1.08, 0.93};
    constexpr std::uint32_t kCell = 160u;
    double value = 2000.0 + 0.05 * static_cast<double>(x) + 0.03 * static_cast<double>(y);
    const std::uint64_t noise = mixed(x, y, channel);
    const double first = static_cast<double>(noise & 0xFFFFFFFFull) / 4294967296.0;
    const double second = static_cast<double>(noise >> 32u) / 4294967296.0;
    value += 294.0 * (first + second - 1.0);
    const std::uint32_t cellX = x / kCell;
    const std::uint32_t cellY = y / kCell;
    const std::uint64_t star = mixed(cellX, cellY, 7u);
    if ((star & 3u) != 0u)
    {
        const double centreX =
            static_cast<double>(cellX * kCell + 20u + static_cast<std::uint32_t>((star >> 8u) % 120u));
        const double centreY =
            static_cast<double>(cellY * kCell + 20u + static_cast<std::uint32_t>((star >> 20u) % 120u));
        const double width = 1.2 + static_cast<double>((star >> 32u) % 100u) / 50.0;
        const double peak = 3000.0 + static_cast<double>((star >> 40u) % 40000u);
        const double dx = static_cast<double>(x) - centreX;
        const double dy = static_cast<double>(y) - centreY;
        const double spread = 1.0 + (dx * dx + dy * dy) / (width * width);
        value += peak / (spread * spread);
    }
    return value * kGains[channel % 3u];
}

/// A view of a new frame, made the context's active view.
[[nodiscard]] ViewHandle frameView(ProcessTestContext& context, const BenchKnobs& knobs, Channels channels)
{
    std::optional<an::ui::ImageDocument> document;
    if (knobs.floatingFrame)
    {
        document =
            an::tests::processes::makeDocument<float>(context.engineSession(), knobs.width, knobs.height, channels,
                                                      [](std::uint32_t x, std::uint32_t y, std::uint32_t c) {
                                                          return static_cast<float>(skyCodes(x, y, c) / 65535.0);
                                                      });
    }
    else
    {
        document = an::tests::processes::makeDocument<std::uint16_t>(
            context.engineSession(), knobs.width, knobs.height, channels,
            [](std::uint32_t x, std::uint32_t y, std::uint32_t c) {
                return static_cast<std::uint16_t>(std::clamp(std::lround(skyCodes(x, y, c)), 0L, 65535L));
            });
    }
    if (!document.has_value())
    {
        return ViewHandle();
    }
    ViewHandle view = makeTargetView("bench-frame", std::move(*document));
    context.addViewControl(view.get());
    context.setActiveImageViewControl(view.get());
    return view;
}

/// Turns the event loop until a condition holds or the patience has passed; whether it held.
[[nodiscard]] bool pumpFor(const std::function<bool()>& holds, std::chrono::seconds patience)
{
    const auto until = Clock::now() + patience;
    while (Clock::now() < until)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        if (holds())
        {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents);
    return holds();
}

/// How many runs of a window came back, however they came back.
[[nodiscard]] std::uint64_t runsBack(const ProcessRunTelemetry& telemetry)
{
    return telemetry.runsCommitted + telemetry.runsDiscarded + telemetry.runsCancelled + telemetry.runsFailed;
}

/// Milliseconds between two moments, spelled with three decimals whatever the locale.
[[nodiscard]] std::string millisecondsOf(Clock::time_point from, Clock::time_point to)
{
    const double milliseconds = std::chrono::duration<double, std::milli>(to - from).count();
    char text[32];
    const auto written = std::to_chars(text, text + sizeof(text), milliseconds, std::chars_format::fixed, 3);
    return std::string(text, written.ptr);
}

/// Whether every view of the context is idle.
[[nodiscard]] bool viewsIdle(ProcessTestContext& context)
{
    for (ImageViewControl* view : context.getListOfViewControls())
    {
        if (!view->isWorkIdle())
        {
            return false;
        }
    }
    for (ImageViewControl* view : context.madeViews)
    {
        if (!view->isWorkIdle())
        {
            return false;
        }
    }
    return true;
}

/// What a run without telemetry may change: the target's image, the views made and the messages shown.
struct Observed
{
    std::shared_ptr<const an::consumer::ImageAsset> asset;
    std::size_t madeViews = 0u;
    qsizetype messages = 0;

    [[nodiscard]] static Observed of(ProcessTestContext& context, const ImageViewControl& view)
    {
        return Observed{view.document().asset(), context.madeViews.size(), context.messages.size()};
    }

    [[nodiscard]] bool differsFrom(const Observed& before) const
    {
        return asset != before.asset || madeViews != before.madeViews || messages != before.messages;
    }
};

/// One run's row.
struct BenchRow
{
    std::string id;
    std::string kind;
    std::string className;
    std::string channels;
    int repeat = 0;
    std::string status;
    std::string openMs = "-";
    std::string applyMs = "-";
    std::string messages;
};

/// The button that applies a window without a real-time preview: its button box's Ok, or else its Apply.
[[nodiscard]] QAbstractButton* applyButtonOf(QWidget& window)
{
    for (QDialogButtonBox* box : window.findChildren<QDialogButtonBox*>())
    {
        for (const QDialogButtonBox::StandardButton which : {QDialogButtonBox::Ok, QDialogButtonBox::Apply})
        {
            QAbstractButton* button = box->button(which);
            if (button != nullptr && button->isVisible() && button->isEnabled())
            {
                return button;
            }
        }
    }
    return nullptr;
}

/// Starts a run with `start` and waits for what it changed; records the time and how it came back.
void timeUntilChanged(ProcessTestContext& context, const ImageViewControl& view, const BenchKnobs& knobs,
                      const std::function<void()>& start, BenchRow& row)
{
    const Observed before = Observed::of(context, view);
    const Clock::time_point starting = Clock::now();
    start();
    const bool changed = pumpFor(
        [&]() { return Observed::of(context, view).differsFrom(before) && viewsIdle(context); }, knobs.patience);
    const Clock::time_point landed = Clock::now();
    const Observed after = Observed::of(context, view);
    if (!changed)
    {
        row.status = "no-change";
    }
    else if (after.asset != before.asset || after.madeViews != before.madeViews)
    {
        row.status = "ok";
        row.applyMs = millisecondsOf(starting, landed);
    }
    else
    {
        row.status = "failed";
    }
}

/// Launches a process over a new frame, runs it once and times it.
[[nodiscard]] BenchRow runOnce(ProcessTestContext& context, const BenchKnobs& knobs,
                               const ProcessDescriptor& descriptor, Channels channels, int repeat)
{
    BenchRow row;
    row.id = descriptor.id;
    row.channels = channels == Channels::Grey ? "grey" : "rgb";
    row.repeat = repeat;
    ViewHandle view = frameView(context, knobs, channels);
    if (view == nullptr)
    {
        row.status = "no-frame";
        return row;
    }
    (void)pumpFor([&context]() { return viewsIdle(context); }, knobs.patience);
    {
        // Declared after the view, so the window closes, and has gone, before the view does.
        const an::tests::processes::shared::ClosesOpenedWindows closesWindows;
        context.messages.clear();

        if (descriptor.launch_mode == ProcessLaunchMode::NonInteractive)
        {
            row.kind = "action";
            timeUntilChanged(context, *view, knobs, [&descriptor]() { descriptor.launch_non_interactive(); }, row);
        }
        else
        {
            const Clock::time_point opening = Clock::now();
            std::string refused;
            bool launched = true;
            if (descriptor.launch_single_image_checked)
            {
                launched = descriptor.launch_single_image_checked(view.get(), &refused);
            }
            else
            {
                descriptor.launch_single_image(view.get());
            }
            QWidget* opened = nullptr;
            for (const an::tests::processes::shared::OpenedProcessWindow& window : openedProcessWindows())
            {
                if (window.view == view.get())
                {
                    row.className = window.className;
                    opened = window.window;
                }
            }
            auto* previewing = dynamic_cast<ImageRTPreviewControl*>(opened);
            row.kind = previewing != nullptr ? "preview-window" : "window";
            const auto idle = [&context, previewing]() {
                return (previewing == nullptr || previewing->isProcessIdle()) && viewsIdle(context);
            };
            if (!launched)
            {
                row.status = "launch-refused";
                row.messages = refused;
            }
            else if (opened == nullptr)
            {
                row.status = "no-window";
            }
            else if (!pumpFor(idle, knobs.patience))
            {
                row.status = "open-timeout";
            }
            else if (previewing != nullptr)
            {
                row.openMs = millisecondsOf(opening, Clock::now());
                const ProcessRunTelemetry before = previewing->runTelemetry();
                const Clock::time_point applying = Clock::now();
                previewing->applyProcess();
                const bool back =
                    pumpFor([&]() { return runsBack(previewing->runTelemetry()) > runsBack(before) && idle(); },
                            knobs.patience);
                const Clock::time_point landed = Clock::now();
                const ProcessRunTelemetry after = previewing->runTelemetry();
                if (!back)
                {
                    row.status = "apply-timeout";
                }
                else if (after.runsCommitted > before.runsCommitted)
                {
                    row.status = "ok";
                    row.applyMs = millisecondsOf(applying, landed);
                }
                else if (after.runsFailed > before.runsFailed)
                {
                    row.status = "failed";
                }
                else if (after.runsCancelled > before.runsCancelled)
                {
                    row.status = "cancelled";
                }
                else
                {
                    row.status = "discarded";
                }
            }
            else
            {
                row.openMs = millisecondsOf(opening, Clock::now());
                QAbstractButton* button = applyButtonOf(*opened);
                if (button == nullptr)
                {
                    row.status = "no-apply-button";
                }
                else
                {
                    timeUntilChanged(context, *view, knobs, [button]() { button->click(); }, row);
                }
            }
        }
        (void)pumpFor([&context]() { return viewsIdle(context); }, knobs.patience);
        for (const QString& message : context.messages)
        {
            row.messages += (row.messages.empty() ? "" : " | ") + message.toStdString();
        }
    }
    context.removeViewControl(view.get(), false);
    view.reset();
    QCoreApplication::processEvents();
    return row;
}

/// A row as the trace and the console spell it.
[[nodiscard]] std::string spelled(const BenchRow& row)
{
    std::string messages = row.messages;
    std::replace(messages.begin(), messages.end(), '\t', ' ');
    std::replace(messages.begin(), messages.end(), '\n', ' ');
    const auto orDash = [](const std::string& text) { return text.empty() ? std::string("-") : text; };
    return row.id + '\t' + orDash(row.kind) + '\t' + orDash(row.className) + '\t' + orDash(row.channels) + '\t' +
           std::to_string(row.repeat) + '\t' + row.status + '\t' + row.openMs + '\t' + row.applyMs + '\t' +
           orDash(messages);
}

} // namespace

// Runs every registered process over one image that the knobs name, once a repetition, each over a frame made for it,
// and reports each run's time and how it came back.
TEST(ProcessApplyBenchmark, EveryRegisteredProcess)
{
    if (qEnvironmentVariable("AN_BENCH_PROCESSES").trimmed().isEmpty())
    {
        GTEST_SKIP() << "set AN_BENCH_PROCESSES to all, or to descriptor ids, to run the process benchmark";
    }
    const std::optional<BenchKnobs> knobs = readKnobs();
    ASSERT_TRUE(knobs.has_value());
    const RegistrySnapshot snapshot;

    std::vector<ProcessDescriptor> descriptors = an::ui::process_registry::ProcessRegistry::instance().all();
    std::sort(descriptors.begin(), descriptors.end(),
              [](const ProcessDescriptor& left, const ProcessDescriptor& right) { return left.id < right.id; });

    std::ofstream trace;
    if (!knobs->trace.isEmpty())
    {
        trace.open(knobs->trace.toStdString(), std::ios::app);
        trace << "process\tkind\tclass\tchannels\trepeat\tstatus\topen_ms\tapply_ms\tmessages\n";
    }
    const auto report = [&trace](const BenchRow& row) {
        std::cout << "[process-bench] " << spelled(row) << std::endl;
        if (trace.is_open())
        {
            trace << spelled(row) << '\n';
            trace.flush();
        }
    };
    int ran = 0;
    for (const ProcessDescriptor& descriptor : descriptors)
    {
        if (!isSelected(*knobs, descriptor))
        {
            continue;
        }
        BenchRow row;
        row.id = descriptor.id;
        const bool singleImage = descriptor.launch_mode == ProcessLaunchMode::SingleImage &&
                                 (descriptor.launch_single_image || descriptor.launch_single_image_checked);
        const bool action =
            descriptor.launch_mode == ProcessLaunchMode::NonInteractive && descriptor.launch_non_interactive;
        if (!singleImage && !action)
        {
            row.status = "not-over-one-image";
        }
        else if (!descriptor.is_available() || descriptor.is_extension_process)
        {
            row.status = "unavailable";
        }
        if (!row.status.empty())
        {
            report(row);
            continue;
        }
        const std::vector<int>& filter = descriptor.source_channel_filter;
        const bool greyOnly = !filter.empty() && std::find(filter.begin(), filter.end(), 3) == filter.end();
        // A context of the process's own: the views its runs made go with it, before the next process starts.
        std::unique_ptr<ProcessTestContext> context = openProcessContext(knobs->sessionWidth);
        ASSERT_NE(context, nullptr);
        const InstalledContext installed(*context);
        for (int repeat = 0; repeat < knobs->repeats; ++repeat)
        {
            const BenchRow measured =
                runOnce(*context, *knobs, descriptor, greyOnly ? Channels::Grey : Channels::Rgb, repeat);
            report(measured);
            ran += measured.status == "ok" ? 1 : 0;
        }
    }
    RecordProperty("ran", ran);
}

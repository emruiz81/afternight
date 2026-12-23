// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// A process with no preview shown as a mirror page, on a test process of the framework: what its window laid out is
/// the page's body and a view of its target is the canvas - the view the person works on, `interactionView`; that view
/// shows the target's own image, shared, follows each edit of it and a change of target, never writes it, and lets it
/// go when the task closes; a process whose descriptor states no mirror page stays the window it was.

#include "Test_ControlsProcessFramework/ProcessFrameworkTestSupport.h"

#include "app/ProcessRegistry.h"
#include "components/AnCollapsibleSection.h"
#include "controls/ImageProcessControl.h"
#include "controls/ProcessLaunchScope.h"
#include "controls/ProcessPageLayout.h"
#include "controls/ViewChrome.h"
#include "controls/ViewControlMode.h"

#include <QComboBox>
#include <QPointer>
#include <QThreadPool>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{

using namespace an::tests::processes;
using an::ui::ProcessPageLayout;

/// A process of no preview, built as the processes of that kind are: a form naming its target, two groups and its
/// buttons in its window's own layout. It keeps every change of the view it is told to work on.
class MirrorTestProcess final : public ImageProcessControl
{
public:
    explicit MirrorTestProcess(ImageViewControl* target) : ImageProcessControl(target, "Test Mirror")
    {
        auto* root = new QVBoxLayout(this);
        auto* form = new QFormLayout();
        targetSelector = new QComboBox(this);
        targetSelector->setObjectName(QStringLiteral("targetImageSelector"));
        form->addRow(new QLabel(QStringLiteral("Target image"), this), targetSelector);
        root->addLayout(form);
        for (int group = 1; group <= 2; ++group)
        {
            auto* box = new QGroupBox(QStringLiteral("Group %1").arg(group), this);
            box->setObjectName(QStringLiteral("group%1").arg(group));
            auto* inside = new QVBoxLayout(box);
            inside->addWidget(new QSpinBox(box));
            root->addWidget(box);
        }
        buttons = new QDialogButtonBox(QDialogButtonBox::Close | QDialogButtonBox::Reset, this);
        root->addWidget(buttons);
        QObject::connect(buttons->button(QDialogButtonBox::Close), &QAbstractButton::clicked, this,
                         [this]() { close(); });
        m_SupportTargetViewControlSelection = true;
        initializeTargetViewControlComboBox(targetSelector);
        setAttribute(Qt::WA_DeleteOnClose, false);
        resize(400, 300);
    }

    /// Every change of the view the process works on it was told of: the view before, the view now.
    std::vector<std::pair<ImageViewControl*, ImageViewControl*>> interactionChanges;

    /// What a run of the process came to, written by its worker.
    struct PageRun
    {
        std::atomic<bool> started{false};
        std::atomic<bool> stoppedOnRequest{false};
        std::atomic<bool> ended{false};
    };

    /// Starts a run as a process of no preview runs on its page: it shows no progress window, takes the process's own
    /// stop and is a run in flight until its worker has ended. The worker lasts until the stop is requested, and gives
    /// up at `bound` so a case that fails ends.
    ///
    /// @param ownStop false for a run that takes the window's stop alone, which no Cancel reaches.
    [[nodiscard]] std::shared_ptr<PageRun> startPageRun(const std::chrono::milliseconds bound = std::chrono::seconds(4),
                                                        const bool ownStop = true)
    {
        auto run = std::make_shared<PageRun>();
        setRunState(an::ui::runningState());
        QThreadPool::globalInstance()->start(
            [run, stop = ownStop ? beginRunStop() : windowStopToken(), inFlight = beginRunInFlight(), bound]() {
                run->started = true;
                const auto until = std::chrono::steady_clock::now() + bound;
                while (!stop.stop_requested() && std::chrono::steady_clock::now() < until)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
                run->stoppedOnRequest = stop.stop_requested();
                run->ended = true;
            });
        return run;
    }

    QComboBox* targetSelector = nullptr;
    QDialogButtonBox* buttons = nullptr;

protected:
    void interactionViewChanged(ImageViewControl* previous, ImageViewControl* now) override
    {
        interactionChanges.emplace_back(previous, now);
    }
};

/// A mirror test process, deleted with the case.
struct MirrorDeleter
{
    void operator()(MirrorTestProcess* process) const
    {
        delete process;
        QCoreApplication::processEvents();
    }
};
using MirrorHandle = std::unique_ptr<MirrorTestProcess, MirrorDeleter>;

/// A context with a page presenter lent, installed for the case; the presenter goes after what the case opens.
struct MirrorContext
{
    MirrorContext() : context(openProcessContext())
    {
        if (context != nullptr)
        {
            context->presenter = &presenter;
            installed = std::make_unique<InstalledContext>(*context);
        }
    }
    ~MirrorContext()
    {
        installed.reset();
        if (context != nullptr)
        {
            context->presenter = nullptr;
        }
    }

    PagePresenter presenter;
    std::unique_ptr<ProcessTestContext> context;
    std::unique_ptr<InstalledContext> installed;
};

/// A grey 64 by 48 target whose samples are `value`, registered with the context as a view of the application is.
[[nodiscard]] ViewHandle registeredTarget(ProcessTestContext& context, float value, const std::string& name)
{
    std::optional<an::ui::ImageDocument> document =
        greyDocument(context.engineSession(), 64u, 48u, [value](std::uint32_t, std::uint32_t) { return value; });
    EXPECT_TRUE(document.has_value());
    if (!document.has_value())
    {
        return ViewHandle();
    }
    ViewHandle view = makeTargetView(name, std::move(*document));
    context.addViewControl(view.get());
    context.setActiveImageViewControl(view.get());
    return view;
}

/// The mirror test process over a target, made inside a launch whose descriptor states a mirror page - or a window -
/// and shown, which takes it into a page when the presenter adopts it.
[[nodiscard]] MirrorHandle showMirror(ImageViewControl& target,
                                      const an::ui::ProcessSurface surface = an::ui::ProcessSurface::MirrorPage)
{
    an::ui::process_registry::ProcessDescriptor descriptor;
    descriptor.id = "test.actionTest_Mirror";
    descriptor.surface = surface;
    MirrorHandle process;
    {
        const an::ui::ProcessLaunchScope launched(descriptor);
        process.reset(new MirrorTestProcess(&target));
    }
    process->show();
    pumpQuietly();
    return process;
}

/// A grey asset of the target's size whose samples are `value`.
[[nodiscard]] std::optional<an::consumer::ImageAsset> greyAsset(const an::consumer::EngineSession& session,
                                                                const float value)
{
    return makeAsset<float>(session, 64u, 48u, Channels::Grey,
                            [value](std::uint32_t, std::uint32_t, std::uint32_t) { return value; });
}

} // namespace

// The window's controls are the page's body - its groups as sections, its target at the body's head, its buttons the
// footer's - and the canvas is a view of the target in a static preview's mode, its toolbar outside it: the view the
// person works on, which the process is told of once. A mirror page has no toggles row.
TEST(MirrorPage, TheWindowsControlsAreTheBodyAndTheCanvasIsAViewOfTheTarget)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror target");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ProcessPageLayout* const page = process->pageLayout();
    ASSERT_NE(page, nullptr) << "a process whose descriptor states a mirror page is arranged as one";
    EXPECT_TRUE(process->isPresentedAsPage());

    ImageViewControl* const mirror = page->previewView();
    ASSERT_NE(mirror, nullptr) << "the canvas shows a view";
    EXPECT_NE(mirror, target.get());
    EXPECT_EQ(process->interactionView(), mirror) << "the person works on the page's view";
    EXPECT_TRUE(page->canvas()->isAncestorOf(mirror));
    EXPECT_EQ(mirror->getViewControlMode(), ViewControlMode::st_preview);
    EXPECT_EQ(mirror->chromeMode(), an::ui::ViewChromeMode::External);
    ASSERT_EQ(process->interactionChanges.size(), 1u);
    EXPECT_EQ(process->interactionChanges.front(), std::make_pair(target.get(), mirror));

    EXPECT_FALSE(page->toggles()->isVisibleTo(process.get())) << "no preview, no toggles";
    EXPECT_TRUE(page->bodyContent()->isAncestorOf(process->targetSelector));
    ASSERT_EQ(page->sections().size(), 2u);
    EXPECT_EQ(page->sections()[0]->title(), QStringLiteral("Group 1"));
    EXPECT_EQ(page->sections()[1]->title(), QStringLiteral("Group 2"));
    EXPECT_LT(process->targetSelector->mapTo(page->bodyContent(), QPoint(0, 0)).y(),
              page->sections()[0]->mapTo(page->bodyContent(), QPoint(0, 0)).y())
        << "the target leads the body";
    EXPECT_NE(page->footerButton(QDialogButtonBox::Close), nullptr);
    EXPECT_NE(page->footerButton(QDialogButtonBox::Reset), nullptr);
    EXPECT_FALSE(process->buttons->isVisibleTo(process.get())) << "the window's buttons are the footer's";
    EXPECT_EQ(page->parts().buttonBox, process->buttons);
    EXPECT_EQ(page->parts().targetSelector, process->targetSelector);
    EXPECT_EQ(page->parts().previewLayout, nullptr);
}

// The page's view shows the target's own image, shared - no copy of it - and follows each edit of the target: it shows
// the image the target holds after it.
TEST(MirrorPage, ThePagesViewShowsTheTargetAndFollowsAnEditOfIt)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror followed");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ImageViewControl* const mirror = process->interactionView();
    ASSERT_NE(mirror, nullptr);
    ASSERT_TRUE(settleView(*mirror));
    ASSERT_TRUE(mirror->hasImage());
    EXPECT_EQ(mirror->document().asset(), target->document().asset()) << "the target's image, shared";
    EXPECT_TRUE(mirror->document().isShared());
    EXPECT_FLOAT_EQ(static_cast<float>(documentSample(mirror->document(), 3u, 2u)), 0.25f);

    std::optional<an::consumer::ImageAsset> edited = greyAsset(mirrored.context->engineSession(), 0.75f);
    ASSERT_TRUE(edited.has_value());
    target->replaceImage(std::move(*edited));
    ASSERT_TRUE(settleView(*target));
    ASSERT_TRUE(settleView(*mirror));
    EXPECT_EQ(mirror->document().asset(), target->document().asset()) << "the page shows the target after its edit";
    EXPECT_FLOAT_EQ(static_cast<float>(documentSample(mirror->document(), 3u, 2u)), 0.75f);
}

// The statistics over the page's image are of the image the target holds: an edit of the target - an Apply, an undo -
// is measured anew.
TEST(MirrorPage, ThePagesStatisticsFollowAnEditOfTheTarget)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror measured");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ImageViewControl* const mirror = process->interactionView();
    ASSERT_NE(mirror, nullptr);
    ASSERT_TRUE(settleView(*mirror));
    ASSERT_TRUE(mirror->previewStatistics().has_value());
    ASSERT_NEAR(mirror->previewStatistics()->channel[0].mean, 0.25, 1.0e-6);

    std::optional<an::consumer::ImageAsset> edited = greyAsset(mirrored.context->engineSession(), 0.75f);
    ASSERT_TRUE(edited.has_value());
    target->replaceImage(std::move(*edited));
    ASSERT_TRUE(settleView(*target));
    ASSERT_TRUE(settleView(*mirror));
    ASSERT_TRUE(mirror->previewStatistics().has_value());
    EXPECT_NEAR(mirror->previewStatistics()->channel[0].mean, 0.75, 1.0e-6) << "the statistics of the edited image";
}

// The page's view never writes the target: its document refuses every writer, and the target's image and revision are
// what they were while the page shows it.
TEST(MirrorPage, ThePagesViewNeverWrites)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror read only");
    ASSERT_NE(target, nullptr);
    ASSERT_TRUE(settleView(*target));
    const an::ui::DocumentRevision before = target->document().revision();
    const bool pendingBefore = target->hasPendingChanges();
    MirrorHandle process = showMirror(*target);
    ImageViewControl* const mirror = process->interactionView();
    ASSERT_NE(mirror, nullptr);
    ASSERT_TRUE(settleView(*mirror));

    an::Result<an::ui::ImageDocumentWriter> writer = mirror->document().tryWrite();
    EXPECT_FALSE(writer.hasValue()) << "the page's view hands out no writer";
    mirror->fitToWindow();
    mirror->setViewMode(ImageViewMode::AUTOSTRETCH_MODE);
    ASSERT_TRUE(settleView(*mirror));
    EXPECT_EQ(target->document().revision(), before) << "nothing the page's view does writes the target";
    EXPECT_EQ(target->hasPendingChanges(), pendingBefore);
    EXPECT_FLOAT_EQ(static_cast<float>(documentSample(target->document(), 3u, 2u)), 0.25f);
}

// A process pointed at another image shows that image on its page, which stays the view the person works on.
TEST(MirrorPage, AnotherTargetIsShownOnThePage)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle first = registeredTarget(*mirrored.context, 0.25f, "mirror first");
    ViewHandle second = registeredTarget(*mirrored.context, 0.5f, "mirror second");
    ASSERT_TRUE(first != nullptr && second != nullptr);
    MirrorHandle process = showMirror(*first);
    ImageViewControl* const mirror = process->interactionView();
    ASSERT_NE(mirror, nullptr);

    process->changeTargetViewControl(second.get());
    ASSERT_TRUE(settleView(*mirror));
    EXPECT_EQ(process->interactionView(), mirror);
    EXPECT_EQ(mirror->document().asset(), second->document().asset());
    EXPECT_FLOAT_EQ(static_cast<float>(documentSample(mirror->document(), 3u, 2u)), 0.5f);
}

// Closing the task lets the target's image go: the page's view holds none of it, and the image is held as before the
// task opened.
TEST(MirrorPage, ClosingTheTaskReleasesIt)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror released");
    ASSERT_NE(target, nullptr);
    ASSERT_TRUE(settleView(*target));
    const long holdersBefore = target->document().asset().use_count();
    MirrorHandle process = showMirror(*target);
    ImageViewControl* const mirror = process->interactionView();
    ASSERT_NE(mirror, nullptr);
    ASSERT_TRUE(settleView(*mirror));
    ASSERT_GT(target->document().asset().use_count(), holdersBefore) << "the page's view holds the image";

    ASSERT_TRUE(process->close());
    pumpQuietly();
    ASSERT_TRUE(settleView(*target));
    EXPECT_FALSE(mirror->hasImage()) << "a closed task's view shows nothing";
    EXPECT_EQ(target->document().asset().use_count(), holdersBefore) << "the image is let go";
}

// A process whose descriptor states no mirror page is no page: it stays a window, and the person works on its target.
TEST(MirrorPage, AProcessOfAnotherSurfaceStaysAWindow)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror window");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target, an::ui::ProcessSurface::Window);
    EXPECT_EQ(process->pageLayout(), nullptr);
    EXPECT_TRUE(process->isWindow());
    EXPECT_EQ(process->interactionView(), target.get());
    EXPECT_TRUE(process->interactionChanges.empty());
}

// At exit the application stops every process still open before it drains the thread pool and deletes them. A run on a
// page shows no progress window: its stop is the process's own, which the exit requests with the window's - the exit
// waits for the run's next stop point, never for the whole run.
TEST(MirrorPage, TheApplicationExitingStopsARunThatShowsNoProgressWindow)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror exit");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ASSERT_NE(process->pageLayout(), nullptr);
    const std::shared_ptr<MirrorTestProcess::PageRun> run = process->startPageRun();
    ASSERT_TRUE(pumpUntil([&run]() { return run->started.load(); }));

    const QPointer<TopLevelProcessBaseControl> window(process.release());
    an::ui::destroyProcessWindowsAtExit({window});
    EXPECT_TRUE(window.isNull());
    EXPECT_TRUE(run->ended.load());
    EXPECT_TRUE(run->stoppedOnRequest.load()) << "the exit waited for the whole run";
    QCoreApplication::processEvents();
}

// A page closed while its run is on its way goes out of sight and closes once the run has landed. A person cannot
// close a page that runs, so such a close is its target's or the application's going: nothing the run ends with can be
// shown, and the run is stopped, as closing a window with a progress window stops the run that showed it.
TEST(MirrorPage, ClosingTheProcessStopsARunThatShowsNoProgressWindow)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror closed");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ASSERT_NE(process->pageLayout(), nullptr);
    const std::shared_ptr<MirrorTestProcess::PageRun> run = process->startPageRun();
    ASSERT_TRUE(pumpUntil([&run]() { return run->started.load(); }));

    (void)process->close();
    EXPECT_TRUE(process->isHidden()) << "a process closed during its run goes out of sight";
    ASSERT_TRUE(pumpUntil([&run]() { return run->ended.load(); }));
    EXPECT_TRUE(run->stoppedOnRequest.load()) << "the close left the run to its end";
    // The run has landed: the close ends.
    ASSERT_TRUE(pumpUntil([&process]() { return process->isRunIdle(); }));
    pumpQuietly();
}

// A window of its own closed over a run that shows no progress window lets the run land, as it always did: the person
// who closed it had asked for that run, and its result is shown.
TEST(MirrorPage, AWindowClosedOverARunThatShowsNoProgressWindowLetsItLand)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror window closed");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target, an::ui::ProcessSurface::Window);
    ASSERT_EQ(process->pageLayout(), nullptr);
    // The run ends by itself after a moment, when nothing stops it.
    const std::shared_ptr<MirrorTestProcess::PageRun> run = process->startPageRun(std::chrono::milliseconds(300));
    ASSERT_TRUE(pumpUntil([&run]() { return run->started.load(); }));

    (void)process->close();
    EXPECT_TRUE(process->isHidden());
    ASSERT_TRUE(pumpUntil([&run]() { return run->ended.load(); }));
    EXPECT_FALSE(run->stoppedOnRequest.load()) << "a window closed over its run stopped the run";
    ASSERT_TRUE(pumpUntil([&process]() { return process->isRunIdle(); }));
    pumpQuietly();
}

// What a close of the application asks the open processes: which of them run, by their names, and to stop. A run is
// stopped as its process's Cancel stops it, and the process stays as a cancelled run leaves it.
TEST(MirrorPage, TheRunningProcessesAreNamedAndStoppedAsTheirCancelStopsThem)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror named");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ASSERT_NE(process->pageLayout(), nullptr);
    const std::vector<TopLevelProcessBaseControl*> open{process.get(), nullptr};
    EXPECT_TRUE(an::ui::runningProcessNames(open).isEmpty()) << "an idle process runs nothing";

    const std::shared_ptr<MirrorTestProcess::PageRun> run = process->startPageRun();
    ASSERT_TRUE(pumpUntil([&run]() { return run->started.load(); }));
    EXPECT_EQ(an::ui::runningProcessNames(open), QStringList{QStringLiteral("Test Mirror")});

    an::ui::stopRunningProcesses(open);
    ASSERT_TRUE(pumpUntil([&run]() { return run->ended.load(); }));
    EXPECT_TRUE(run->stoppedOnRequest.load());
    EXPECT_FALSE(process->isHidden()) << "a run its Cancel stops leaves its process open";
    EXPECT_FALSE(process->windowStopToken().stop_requested()) << "the process can run again";
    process->setRunState(an::ui::ProcessRunState{.phase = an::ui::ProcessRunState::Phase::Cancelled});
    ASSERT_TRUE(pumpUntil([&process]() { return process->isRunIdle(); }));
}

// A run no Cancel reaches is stopped as the exit stops it: its process says the run was cancelled, so nothing waits on
// a state that would never end, and closes - its window starts nothing more.
TEST(MirrorPage, ARunNoCancelReachesIsStoppedAsTheExitStopsIt)
{
    MirrorContext mirrored;
    ASSERT_NE(mirrored.context, nullptr);
    ViewHandle target = registeredTarget(*mirrored.context, 0.25f, "mirror hard stop");
    ASSERT_NE(target, nullptr);
    MirrorHandle process = showMirror(*target);
    ASSERT_NE(process->pageLayout(), nullptr);
    const std::shared_ptr<MirrorTestProcess::PageRun> run =
        process->startPageRun(std::chrono::seconds(4), /*ownStop=*/false);
    ASSERT_TRUE(pumpUntil([&run]() { return run->started.load(); }));
    ASSERT_FALSE(process->cancelRun()) << "the run took no stop a Cancel requests";

    const std::vector<TopLevelProcessBaseControl*> open{process.get()};
    an::ui::stopRunningProcesses(open);
    EXPECT_TRUE(an::ui::runningProcessNames(open).isEmpty()) << "a run stopped this way is no longer said to run";
    EXPECT_EQ(process->runState().phase, an::ui::ProcessRunState::Phase::Cancelled);
    EXPECT_TRUE(process->isHidden()) << "a process whose window was stopped closes";
    ASSERT_TRUE(pumpUntil([&run]() { return run->ended.load(); }));
    EXPECT_TRUE(run->stoppedOnRequest.load());
    ASSERT_TRUE(pumpUntil([&process]() { return process->isRunIdle(); }));
    pumpQuietly();
}

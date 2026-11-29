// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// A task's run in the Observatory window, as a person meets it: applied to a sequence, its page shows Overall and
/// Processing in the banner's place and Cancel, and no progress window opens; the list of every task the rail's
/// overflow item opens, one line each with its picture and where its run stands, from which a task is shown; and the
/// end of a run said to assistive technology.

#include "ObservatoryWindowCase.h"

#include "pages/TaskPage.h"
#include "tasks/TaskPresenter.h"
#include "tasks/TaskWindow.h"

#include "app/FileCompanions.h"
#include "components/AnIconRail.h"
#include "components/AnTaskHeader.h"
#include "components/RailItem.h"
#include "controls/ImageRTPreviewControl.h"
#include "controls/ProcessPageLayout.h"
#include "controls/ProgressDialogControl.h"
#include "controls/SequenceContainers.h"
#include "controls/settings/SettingsKeys.h"
#include "session/ImageDocument.h"
#include "services/ProcessLaunchService.h"
#include "tasks/TaskModel.h"

#include <AfterNightConsumerRuntime/ImageAsset.h>
#include <AfterNightConsumerRuntime/OperationScope.h>

#include <QAbstractButton>
#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMenu>
#include <QPointer>
#include <QScopeGuard>
#include <QSemaphore>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace an::tests::observatory
{
namespace
{

using an::ui::ProcessRunState;
using an::ui::shell::Task;
using an::ui::shell::TaskId;
using Phase = ProcessRunState::Phase;
using Window = an::ui::observatory::ObservatoryWindow;

/// A process launched on an image, a page over a view of it.
constexpr std::string_view kTargetProcess = "denoising.actionDeepSNR";
constexpr std::string_view kBrightnessContrast = "tone_brightness.actionAdjustBrightness_Contrast";

void settle()
{
    for (int round = 0; round < 3; ++round)
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

/// Holds every thread of the pool until it is let go, so a run started meanwhile waits, its state on screen.
class PoolHold
{
public:
    PoolHold() : m_state(std::make_shared<State>()), m_threads(QThreadPool::globalInstance()->maxThreadCount())
    {
        for (int thread = 0; thread < m_threads; ++thread)
        {
            QThreadPool::globalInstance()->start([state = m_state]() {
                state->started.release();
                state->letGo.acquire();
            });
        }
        m_held = an::tests::app::processEventsUntil([this]() { return m_state->started.available() >= m_threads; });
    }

    ~PoolHold()
    {
        m_state->letGo.release(m_threads);
    }

    PoolHold(const PoolHold&) = delete;
    PoolHold& operator=(const PoolHold&) = delete;
    PoolHold(PoolHold&&) = delete;
    PoolHold& operator=(PoolHold&&) = delete;

    [[nodiscard]] bool held() const noexcept
    {
        return m_held;
    }

private:
    struct State
    {
        QSemaphore started;
        QSemaphore letGo;
    };
    std::shared_ptr<State> m_state;
    int m_threads = 0;
    bool m_held = false;
};

/// Counts the progress windows shown while it lives.
class ProgressWindowsShown final : public QObject
{
public:
    ProgressWindowsShown()
    {
        qApp->installEventFilter(this);
    }
    ~ProgressWindowsShown() override
    {
        qApp->removeEventFilter(this);
    }

    ProgressWindowsShown(const ProgressWindowsShown&) = delete;
    ProgressWindowsShown& operator=(const ProgressWindowsShown&) = delete;

    [[nodiscard]] int count() const noexcept
    {
        return m_count;
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show && dynamic_cast<ProgressDialogControl*>(watched) != nullptr)
        {
            ++m_count;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    int m_count = 0;
};

/// What assistive technology is told while it lives: the announcements, each with how urgently.
class Announcements
{
public:
    Announcements()
    {
        s_told.clear();
        s_previous = QAccessible::installUpdateHandler([](QAccessibleEvent* event) {
            if (event->type() == QAccessible::Announcement)
            {
                const auto* announced = static_cast<const QAccessibleAnnouncementEvent*>(event);
                s_told.push_back(Told{.message = announced->message(), .politeness = announced->politeness()});
            }
        });
    }
    ~Announcements()
    {
        QAccessible::installUpdateHandler(s_previous);
    }

    Announcements(const Announcements&) = delete;
    Announcements& operator=(const Announcements&) = delete;

    struct Told
    {
        QString message;
        QAccessible::AnnouncementPoliteness politeness = QAccessible::AnnouncementPoliteness::Polite;
    };

    [[nodiscard]] static const std::vector<Told>& told()
    {
        return s_told;
    }

private:
    static inline std::vector<Told> s_told;
    static inline QAccessible::UpdateHandler s_previous = nullptr;
};

/// The cases of a task's run: each opens its images and its processes as a person does.
class TaskRunCase : public ObservatoryWindowCase
{
protected:
    void TearDown() override
    {
        ObservatoryWindowCase::TearDown();
        window().resize(1536, 864);
        settle();
    }

    [[nodiscard]] static an::ui::observatory::TaskPresenter& tasks()
    {
        an::ui::observatory::TaskPresenter* presenter = window().taskPresenter();
        EXPECT_NE(presenter, nullptr);
        return *presenter;
    }

    static TopLevelProcessBaseControl* launch(std::string_view descriptorId)
    {
        const std::size_t before = tasks().model().tasks().size();
        EXPECT_TRUE(core().processLaunch().launch(std::string(descriptorId)));
        settle();
        const std::vector<Task>& now = tasks().model().tasks();
        EXPECT_EQ(now.size(), before + 1u);
        return now.size() > before ? now.back().process.data() : nullptr;
    }

    [[nodiscard]] static an::ui::RailItem railItem(const TaskId id)
    {
        for (const an::ui::RailItem& item : window().rail()->items())
        {
            if (item.id == Window::railTaskId(id))
            {
                return item;
            }
        }
        return an::ui::RailItem{};
    }

    /// Opens tasks - DeepSNR over images of their own - until the rail cannot show them all, at the window's least
    /// size; their ids, in the order they were opened.
    static std::vector<TaskId> openTasksUntilTheRailOverflows()
    {
        window().resize(Window::kMinimumWidth, Window::kMinimumHeight);
        settle();
        std::vector<TaskId> opened;
        for (int count = 0; count < 20 && window().rail()->hiddenTaskCount() == 0; ++count)
        {
            if (openView(QStringLiteral("list-%1").arg(count)) == nullptr)
            {
                break;
            }
            TopLevelProcessBaseControl* const process = launch(kTargetProcess);
            if (process == nullptr || tasks().model().taskFor(process) == nullptr)
            {
                break;
            }
            opened.push_back(tasks().model().taskFor(process)->id);
            settle();
        }
        // Each with its image's picture.
        EXPECT_TRUE(an::tests::app::processEventsUntil([&opened]() {
            for (const TaskId id : opened)
            {
                const Task* task = tasks().model().task(id);
                if (task == nullptr || task->thumbnail.isNull())
                {
                    return false;
                }
            }
            return true;
        }));
        return opened;
    }
};

class SequenceApply : public TaskRunCase
{
};

class TaskList : public TaskRunCase
{
};

class RunEnd : public TaskRunCase
{
};

class ClosingTask : public TaskRunCase
{
};

// A task closed while its preview is on its way leaves at once: its page, its header and its rail item go and the place
// shown before it comes back, and its image takes the same process again; the process waits out of sight for the
// preview to land, and then goes.
TEST_F(ClosingTask, ATaskClosedWithAPreviewOnItsWayLeavesAtOnce)
{
    ImageViewControl* const view = openView(QStringLiteral("closing-preview"));
    ASSERT_NE(view, nullptr);
    window().showViews();
    settle();
    const QPointer<ImageRTPreviewControl> process = dynamic_cast<ImageRTPreviewControl*>(launch(kBrightnessContrast));
    ASSERT_NE(process, nullptr);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&process]() { return process->isProcessIdle(); }));
    const TaskId id = tasks().model().taskFor(process)->id;
    auto* const brightness = process->findChild<QSpinBox*>(QStringLiteral("brightnessValue"));
    ASSERT_NE(brightness, nullptr);
    {
        PoolHold hold;
        ASSERT_TRUE(hold.held());
        brightness->setValue(brightness->value() + 7);
        ASSERT_TRUE(an::tests::app::processEventsUntil([&process]() { return !process->isRunIdle(); }, 3000))
            << "no preview was asked for";
        // A preview is no run: the task can be closed, and its process's close waits for the preview out of sight.
        ASSERT_TRUE(tasks().canClose(id));
        (void)tasks().close(id);
        settle();
        EXPECT_EQ(tasks().model().task(id), nullptr) << "the task stayed while its preview was on its way";
        EXPECT_TRUE(railItem(id).id.isEmpty()) << "its rail item stayed";
        EXPECT_FALSE(window().isTaskPageShown()) << "its page stayed, blank";
        EXPECT_EQ(window().taskPage(id), nullptr);
        EXPECT_TRUE(window().isWorkspaceShown()) << "the place shown before the task";
        EXPECT_FALSE(process.isNull()) << "the process went with its preview still on its way";
        TopLevelProcessBaseControl* const again = launch(kBrightnessContrast);
        EXPECT_NE(again, nullptr) << "the image refused the process its closed task held";
        EXPECT_NE(again, process.data());
    }
    EXPECT_TRUE(an::tests::app::processEventsUntil([&process]() {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return process.isNull();
    })) << "the process stayed once its preview landed";
}

class ExternalToolRun : public TaskRunCase
{
};

} // namespace

// Applied to a sequence, a task's page shows the run's two bars in the banner's place - Overall and Processing - and
// Cancel, the header and the rail say it runs, and no progress window opens; Cancel stops the run, and the view shows
// the sequence it was opened on.
TEST_F(SequenceApply, PageShowsTwoBarsAndCancels)
{
    ImageViewControl* const view = openSequence(QStringLiteral("frames"), 4u);
    ASSERT_NE(view, nullptr);
    ASSERT_TRUE(view->isSequence());
    const QString recording = view->document().sequence()->sourcePath;
    const QPointer<ImageRTPreviewControl> process = dynamic_cast<ImageRTPreviewControl*>(launch(kBrightnessContrast));
    ASSERT_NE(process, nullptr);
    ASSERT_TRUE(window().isTaskPageShown());
    const TaskId id = tasks().model().taskFor(process)->id;
    an::ui::ProcessPageLayout* const layout = process->pageLayout();
    ASSERT_NE(layout, nullptr);
    an::ui::observatory::TaskPage* const page = window().taskPage(id);
    ASSERT_NE(page, nullptr);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&process]() { return process->isProcessIdle(); }));

    const ProgressWindowsShown windows;
    {
        PoolHold hold;
        ASSERT_TRUE(hold.held());
        process->applyProcess();
        settle();
        EXPECT_TRUE(process->runState().running());
        EXPECT_TRUE(layout->runBanner()->isVisible());
        EXPECT_EQ(layout->runBars(), 2) << "Overall and Processing";
        EXPECT_EQ(page->header()->state(), an::ui::AnTaskHeader::State::Running);
        EXPECT_EQ(railItem(id).runPhase, an::ui::RailRunPhase::Running);
        ASSERT_TRUE(layout->cancelButton()->isVisible());
        layout->cancelButton()->click();
    }
    ASSERT_TRUE(an::tests::app::processEventsUntil([&process]() { return process->isProcessIdle(); }));
    ASSERT_TRUE(an::tests::app::processEventsUntil([view]() { return view->isWorkIdle(); }));
    settle();

    EXPECT_EQ(windows.count(), 0) << "no progress window in a page";
    EXPECT_EQ(process->runState().phase, Phase::Cancelled);
    EXPECT_EQ(layout->runBars(), 0);
    ASSERT_TRUE(view->document().sequence().has_value());
    EXPECT_EQ(QFileInfo(view->document().sequence()->sourcePath).canonicalFilePath(),
              QFileInfo(recording).canonicalFilePath())
        << "nothing published";
}

// When the tasks do not fit, the rail's overflow item counts the hidden ones and opens a list of every task, one line
// each: its picture, its process and image, and where its run stands - running, or in a window of its own.
TEST_F(TaskList, TheOverflowItemListsEveryTaskOneLineEach)
{
    const std::vector<TaskId> opened = openTasksUntilTheRailOverflows();
    ASSERT_GT(window().rail()->hiddenTaskCount(), 0) << "the tasks do not fit";
    ASSERT_GE(opened.size(), 2u);
    TopLevelProcessBaseControl* const running = tasks().model().task(opened[1])->process.data();
    ASSERT_NE(running, nullptr);
    running->setRunState(an::ui::runningState({}, 0.42));
    window().showViews();
    settle();

    const QRect overflow = window().rail()->overflowRect();
    ASSERT_TRUE(overflow.isValid());
    QTest::mouseClick(window().rail(), Qt::LeftButton, Qt::NoModifier, overflow.center());
    settle();
    QMenu* const list = window().rail()->taskList();
    ASSERT_NE(list, nullptr);
    EXPECT_TRUE(list->isVisible());
    const QList<QAction*> entries = list->actions();
    ASSERT_EQ(entries.size(), static_cast<qsizetype>(tasks().model().tasks().size())) << "every task, one line each";
    for (qsizetype index = 0; index < entries.size(); ++index)
    {
        const Task& task = tasks().model().tasks()[static_cast<std::size_t>(index)];
        QString expected = an::ui::railItemDescription(railItem(task.id));
        expected.replace(QLatin1Char('&'), QStringLiteral("&&"));
        EXPECT_EQ(entries[index]->text(), expected);
        EXPECT_TRUE(entries[index]->text().startsWith(QStringLiteral("DeepSNR - list-")));
        EXPECT_FALSE(entries[index]->icon().isNull()) << "its picture";
    }
    EXPECT_TRUE(entries[1]->text().endsWith(QStringLiteral("applying 42 %"))) << entries[1]->text().toStdString();
    list->close();
    running->setRunState(ProcessRunState{.phase = Phase::Cancelled});
}

// Choosing a task in the list shows it: its page in the centre, the current task.
TEST_F(TaskList, ChoosingAnEntryShowsTheTask)
{
    const std::vector<TaskId> opened = openTasksUntilTheRailOverflows();
    ASSERT_GT(window().rail()->hiddenTaskCount(), 0);
    ASSERT_GE(opened.size(), 2u);
    window().showViews();
    settle();
    const QRect overflow = window().rail()->overflowRect();
    ASSERT_TRUE(overflow.isValid());
    QTest::mouseClick(window().rail(), Qt::LeftButton, Qt::NoModifier, overflow.center());
    settle();
    QMenu* const list = window().rail()->taskList();
    ASSERT_NE(list, nullptr);
    ASSERT_EQ(list->actions().size(), static_cast<qsizetype>(opened.size()));

    list->actions().constFirst()->trigger();
    settle();
    EXPECT_TRUE(window().isTaskPageShown());
    EXPECT_EQ(window().shownTask(), opened.front());
    EXPECT_EQ(tasks().model().current(), opened.front());
}

// The end of a run is said to assistive technology: applied to its image, politely; failed, with why, at once; and
// stopped.
TEST_F(RunEnd, IsAnnounced)
{
    ImageViewControl* const view = openView(QStringLiteral("announced"));
    ASSERT_NE(view, nullptr);
    TopLevelProcessBaseControl* const process = launch(kTargetProcess);
    ASSERT_NE(process, nullptr);
    const Announcements announcements;

    process->setRunState(an::ui::runningState());
    EXPECT_TRUE(Announcements::told().empty()) << "a run that starts is not announced";
    process->setRunState(ProcessRunState{.phase = Phase::Succeeded});
    ASSERT_EQ(Announcements::told().size(), 1u);
    EXPECT_EQ(Announcements::told().back().message, QStringLiteral("DeepSNR applied to announced"));
    EXPECT_EQ(Announcements::told().back().politeness, QAccessible::AnnouncementPoliteness::Polite);

    process->setRunState(an::ui::runningState());
    process->setRunState(ProcessRunState{.phase = Phase::Failed, .text = QStringLiteral("out of memory")});
    ASSERT_EQ(Announcements::told().size(), 2u);
    EXPECT_EQ(Announcements::told().back().message, QStringLiteral("DeepSNR failed: out of memory"));
    EXPECT_EQ(Announcements::told().back().politeness, QAccessible::AnnouncementPoliteness::Assertive);

    process->setRunState(an::ui::runningState());
    process->setRunState(ProcessRunState{.phase = Phase::Cancelled});
    ASSERT_EQ(Announcements::told().size(), 3u);
    EXPECT_EQ(Announcements::told().back().message, QStringLiteral("DeepSNR stopped"));
}

// An external tool's run is its program's: DeepSNR applied from its page over an image hands the image to the program
// the settings name - here the stand-in the external tools' suite is, answering at half the codes - the rail shows the
// run while it goes, and it lands as one step of the image's history, the image the program's answer.
TEST_F(ExternalToolRun, DeepSnrAppliedFromItsPageRunsTheProgramAndLandsItsAnswer)
{
#if defined(Q_OS_WIN)
    const QString name = QStringLiteral("Test_ProcessesExternalTools.exe");
#else
    const QString name = QStringLiteral("Test_ProcessesExternalTools");
#endif
    const QString standIn = QDir(QCoreApplication::applicationDirPath()).filePath(name);
    ASSERT_TRUE(QFileInfo(standIn).isExecutable())
        << "the stand-in for the external programs is the external tools' suite, and it is not beside this one";
    QTemporaryDir records;
    ASSERT_TRUE(records.isValid());
    const QString recorded = records.filePath(QStringLiteral("runs.txt"));
    qputenv("AFTERNIGHT_STANDIN_TOOL", "deepsnr");
    qputenv("AFTERNIGHT_STANDIN_TOOL_BEHAVIOUR", "half");
    qputenv("AFTERNIGHT_STANDIN_TOOL_RECORD", recorded.toUtf8());
    an::ui::IGlobalSettingsProvider* const settings = core().globalSettings();
    ASSERT_NE(settings, nullptr);
    const QString key = QString::fromLatin1(SettingsKeys::TOOLS_DEEPSNR_PATH);
    const QString before = settings->select(key, QString());
    ASSERT_TRUE(settings->upsert(key, standIn));
    const auto putBack = qScopeGuard([settings, key, before]() {
        qunsetenv("AFTERNIGHT_STANDIN_TOOL");
        qunsetenv("AFTERNIGHT_STANDIN_TOOL_BEHAVIOUR");
        qunsetenv("AFTERNIGHT_STANDIN_TOOL_RECORD");
        (void)settings->upsert(key, before);
    });

    // An image of the program's least size.
    std::optional<an::consumer::ImageAsset> asset = an::tests::app::filledAsset(session(), 0.5f, 512u, 512u);
    ASSERT_TRUE(asset.has_value());
    an::Result<an::ui::ImageDocument> document = an::ui::ImageDocument::create(
        std::move(*asset), an::ui::DocumentNames{.displayName = QStringLiteral("denoised"), .sourcePath = {}});
    ASSERT_TRUE(document.hasValue()) << document.status().message();
    ImageViewControl* const view = core().viewService().userViews().createNewImageViewControlFromImage(
        nullptr, std::move(*document), nullptr, "denoised");
    ASSERT_NE(view, nullptr);
    core().viewService().setActiveImageViewControl(view);
    settle();
    ASSERT_FALSE(view->viewHistory()->hasUndo());

    TopLevelProcessBaseControl* const process = launch(kTargetProcess);
    ASSERT_NE(process, nullptr);
    const Task* const task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    const TaskId id = task->id;
    ASSERT_NE(process->pageLayout(), nullptr);
    QAbstractButton* apply = nullptr;
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() {
        apply = process->pageLayout()->footerButton(QDialogButtonBox::Ok);
        return apply != nullptr && apply->isEnabled();
    })) << "the page does not offer its Apply over the image";
    apply->click();

    bool railShowedTheRun = false;
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            railShowedTheRun = railShowedTheRun || railItem(id).runPhase == an::ui::RailRunPhase::Running;
            return !process->runState().running() && process->runState().phase != Phase::Idle;
        },
        60000))
        << "the run did not end";
    ASSERT_EQ(process->runState().phase, Phase::Succeeded) << process->runState().text.toStdString();
    EXPECT_TRUE(railShowedTheRun) << "the rail did not show the run while it went";
    ASSERT_TRUE(an::tests::app::processEventsUntil([view]() { return view->viewHistory()->hasUndo(); }, 20000))
        << "the answer is not a step of the image's history";
    EXPECT_NEAR(an::tests::app::viewSample(*view, 256u, 256u), 0.25, 1e-3) << "the image is not the program's answer";

    QFile runs(recorded);
    ASSERT_TRUE(runs.open(QIODevice::ReadOnly | QIODevice::Text)) << "the program was never run over an image";
    const QStringList lines = QString::fromUtf8(runs.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    EXPECT_EQ(lines.size(), 1) << lines.join(QStringLiteral(" | ")).toStdString();
}

} // namespace an::tests::observatory

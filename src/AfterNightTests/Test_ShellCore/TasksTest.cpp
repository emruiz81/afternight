// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The tasks of the shell core, over process windows and views of a real session: every registered process window is a
/// task named by the descriptor it was launched as, with its glyph and its target; the same process on two images is
/// two tasks; the tasks on a view and the one whose run is on its way there; a run that ends leaves its result until
/// the task is shown; a window that goes takes its task with it; the observers are told in order. And the thumbnails of
/// the views a shell follows: a square of 60 pixels presented as the view presents its image, admitted as a preview
/// that never waits, made again when the image changes and dropped when the view goes; the GUI thread makes no call of
/// the engine. And the sessions of the extension host, over a stand-in for the launch coordinator: each is an External
/// task from its start, its run its host's word, blocking no view; its end as it should takes the task away, a host
/// that died leaves it failed until it is closed, and Show and Close ask the host.

#include "ShellCoreTestSupport.h"
#include "ShellCoreViewSupport.h"
#include "StandInExtensionSessions.h"

#include "actions/ActionCatalogue.h"
#include "actions/ActionIds.h"
#include "core/ApplicationContext.h"
#include "core/ApplicationCore.h"
#include "core/ApplicationEvents.h"
#include "core/ShellCoordinators.h"
#include "core/ShellExit.h"
#include "services/OpenProcessRegistry.h"
#include "tasks/FloatingTaskSize.h"
#include "tasks/RunEndNotices.h"
#include "tasks/TaskModel.h"
#include "views/ViewService.h"
#include "views/ViewThumbnailService.h"

#include "app/AppLifecycleCoordinator.h"
#include "app/ProcessRegistry.h"
#include "controls/IAppContext.h"
#include "controls/ImageProcessControl.h"
#include "controls/ImageViewControl.h"
#include "controls/ImageViewControlManager.h"
#include "controls/ProcessLaunchScope.h"
#include "controls/ProcessPresentation.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "session/ImageDocument.h"
#include "widgets/ImageViewWidgetDisplayModule.h"

#include <AfterNightConsumerRuntime/EngineSession.h>
#include <AfterNightConsumerRuntime/ImageAsset.h>
#include <AfterNightConsumerRuntime/OperationScope.h>

#include <AfterNightEngine/Core/ImageExtent.h>
#include <AfterNightEngine/Image/Image.h>
#include <AfterNightEngine/Image/ImageDescriptor.h>

#include <QColor>
#include <QStringList>
#include <QToolButton>
#include <QMenu>
#include <QMainWindow>
#include <QMessageBox>
#include <QImage>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTemporaryDir>
#include <QThreadPool>

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

using an::tests::shellcore::pumpUntil;
using an::tests::shellcore::RecordingShell;
using an::tests::shellcore::ScopedStorageRoot;
using an::tests::shellcore::SessionProvider;
using an::ui::ProcessRunState;
using an::ui::process_registry::ProcessDescriptor;
using an::ui::process_registry::ProcessRegistry;
using an::ui::shell::ApplicationCore;
using an::ui::shell::Task;
using an::ui::shell::TaskId;
using Phase = ProcessRunState::Phase;
using Model = an::ui::shell::TaskModel;
using Thumbnails = an::ui::shell::ViewThumbnailService;

/// A grey Float32 image of `width` x `height`, each sample `value(x, y)`.
[[nodiscard]] std::optional<an::consumer::ImageAsset>
greyAsset(const an::consumer::EngineSession& session, const std::uint32_t width, const std::uint32_t height,
          const std::function<float(std::uint32_t, std::uint32_t)>& value)
{
    an::Result<an::consumer::SessionHold> hold = session.hold();
    if (!hold.hasValue())
    {
        return std::nullopt;
    }
    const std::optional<an::ImageExtent> extent = an::ImageExtent::create(width, height, 1u, hold->engine().limits());
    if (!extent.has_value())
    {
        return std::nullopt;
    }
    const std::optional<an::ImageDescriptor> descriptor =
        an::ImageDescriptor::create(an::ImageDescriptorRequest{.extent = *extent,
                                                               .sampleType = an::SampleType::Float32,
                                                               .channelSchema = an::ChannelSchema::Mono,
                                                               .colorSpace = an::ColorSpace::Unspecified,
                                                               .numericDomain = an::NumericDomain::NormalizedLinear,
                                                               .cfa = an::CfaDescriptor{},
                                                               .coordinateOrigin = an::CoordinateOrigin::TopLeft,
                                                               .pixelAspectRatio = 1.0});
    if (!descriptor.has_value())
    {
        return std::nullopt;
    }
    an::Result<an::Image<float>> image =
        an::Image<float>::createFilled(hold->engine(), *descriptor, an::StorageArrangement::Planar, 0.0f);
    if (!image.hasValue())
    {
        return std::nullopt;
    }
    {
        std::optional<an::ImageWriteAccess<float>> access = image->write();
        if (!access.has_value())
        {
            return std::nullopt;
        }
        for (std::uint32_t y = 0u; y < height; ++y)
        {
            const auto row = access->view().row(0u, y);
            for (std::uint32_t x = 0u; x < width; ++x)
            {
                (*row)[x] = value(x, y);
            }
        }
    }
    an::Result<an::consumer::ImageAsset> asset =
        an::consumer::ImageAsset::adopt(session, an::consumer::AnyImage(std::move(*image)));
    if (!asset.hasValue())
    {
        return std::nullopt;
    }
    return std::move(*asset);
}

/// The registry as it was, put back when the case ends: the cases register descriptors of their own.
class RegistryKept
{
public:
    RegistryKept() : m_kept(ProcessRegistry::instance().all()) {}
    ~RegistryKept()
    {
        ProcessRegistry::instance().clear();
        for (const ProcessDescriptor& descriptor : m_kept)
        {
            (void)ProcessRegistry::instance().registerProcess(descriptor);
        }
    }
    RegistryKept(const RegistryKept&) = delete;
    RegistryKept& operator=(const RegistryKept&) = delete;

private:
    std::vector<ProcessDescriptor> m_kept;
};

/// A descriptor of the cases' own.
[[nodiscard]] ProcessDescriptor descriptorOf(const std::string& id, const std::string& name,
                                             const std::string& category, const std::string& action,
                                             const std::string& icon = {})
{
    ProcessDescriptor descriptor;
    descriptor.id = id;
    descriptor.display_name = name;
    descriptor.category = category;
    descriptor.action_object_name = action;
    descriptor.icon_key = icon;
    descriptor.process_name = name;
    descriptor.launch_mode = an::ui::process_registry::ProcessLaunchMode::SingleImage;
    descriptor.launch_single_image = [](ImageViewControl*) {};
    return descriptor;
}

class TasksFixture : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_widgetsBefore = an::tests::shellcore::widgetsNow();
        ASSERT_TRUE(m_root.isValid());
        m_session = an::tests::shellcore::openSession();
        ASSERT_NE(m_session, nullptr);
        m_core.openStores();
        m_core.setShell(&m_shell);
        m_core.setEngineSessionProvider(m_session.get());
        m_target = std::make_unique<an::ui::shell::ServiceEventTarget>(
            m_core, an::ui::shell::ServiceEventTarget::Dependencies{});
        m_core.setEventTarget(m_target.get());
        m_context = std::make_unique<an::ui::shell::ApplicationContext>(m_core, m_shell);
        an::ui::clearAppContext();
        an::ui::setAppContext(m_context.get());
    }

    void TearDown() override
    {
        m_thumbnails.reset();
        m_model.reset();
        for (const QPointer<TopLevelProcessBaseControl>& process : m_processes)
        {
            delete process.data();
        }
        m_core.viewService().manager().clear();
        for (const QPointer<QWidget>& dock : m_docks)
        {
            delete dock.data();
        }
        for (const QPointer<ImageViewControl>& view : m_views)
        {
            delete view.data();
        }
        an::tests::shellcore::settle();
        m_core.discardPendingEvents();
        m_core.setEventTarget(nullptr);
        an::ui::clearAppContext();
        m_core.setEngineSessionProvider(nullptr);
        m_core.setShell(nullptr);
        m_core.closeStores();
        const QStringList left = an::tests::shellcore::widgetsLeftSince(m_widgetsBefore);
        EXPECT_TRUE(left.isEmpty()) << "the case left widgets behind: "
                                    << left.join(QStringLiteral(", ")).toStdString();
    }

    [[nodiscard]] const an::consumer::EngineSession& session() const
    {
        return m_session->engineSession();
    }

    /// A view of an image named `name`, made by the views' factory; the case deletes it.
    ImageViewControl* viewOf(
        const QString& name, const std::uint32_t width = 8u, const std::uint32_t height = 4u,
        const std::function<float(std::uint32_t, std::uint32_t)>& value = [](std::uint32_t, std::uint32_t) {
            return 0.25f;
        })
    {
        std::optional<an::consumer::ImageAsset> asset = greyAsset(session(), width, height, value);
        EXPECT_TRUE(asset.has_value());
        if (!asset.has_value())
        {
            return nullptr;
        }
        an::Result<an::ui::ImageDocument> document = an::ui::ImageDocument::create(
            std::move(*asset), an::ui::DocumentNames{.displayName = name, .sourcePath = {}});
        EXPECT_TRUE(document.hasValue());
        if (!document.hasValue())
        {
            return nullptr;
        }
        an::ui::IViewFactory& factory = m_core.viewService();
        ImageViewControl* view = factory.createNewImageViewControlFromImage(
            nullptr, std::move(*document), nullptr, "made", ViewControlMode::standard, nullptr, false, false);
        EXPECT_NE(view, nullptr);
        if (view != nullptr)
        {
            m_views.emplace_back(view);
            m_docks.emplace_back(view->getDockWidget());
        }
        return view;
    }

    /// A process window over a view, made inside a launch of `descriptor` when one is given; the case deletes it.
    ImageProcessControl* processOn(ImageViewControl* view, const std::string& name,
                                   const ProcessDescriptor* descriptor = nullptr)
    {
        std::optional<an::ui::ProcessLaunchScope> scope;
        if (descriptor != nullptr)
        {
            scope.emplace(*descriptor);
        }
        auto* process = new ImageProcessControl(view, name);
        process->setAttribute(Qt::WA_DeleteOnClose, false);
        m_processes.emplace_back(process);
        return process;
    }

    Model& model()
    {
        if (!m_model)
        {
            m_model = std::make_unique<Model>(m_core.openProcesses());
        }
        return *m_model;
    }

    /// The model over the open processes and the stand-in's sessions.
    Model& modelOverSessions()
    {
        if (!m_model)
        {
            m_model = std::make_unique<Model>(m_core.openProcesses(), &m_sessions);
        }
        return *m_model;
    }

    Thumbnails& thumbnails()
    {
        if (!m_thumbnails)
        {
            m_thumbnails = std::make_unique<Thumbnails>(m_core);
        }
        return *m_thumbnails;
    }

    QTemporaryDir m_root;
    ScopedStorageRoot m_scopedRoot{m_root.path()};
    std::unique_ptr<SessionProvider> m_session;
    ApplicationCore m_core;
    RecordingShell m_shell;
    std::unique_ptr<an::ui::shell::ServiceEventTarget> m_target;
    std::unique_ptr<an::ui::shell::ApplicationContext> m_context;
    an::tests::shellcore::StandInExtensionSessions m_sessions;
    std::unique_ptr<Model> m_model;
    std::unique_ptr<Thumbnails> m_thumbnails;
    std::vector<QPointer<TopLevelProcessBaseControl>> m_processes;
    std::vector<QPointer<ImageViewControl>> m_views;
    std::vector<QPointer<QWidget>> m_docks;
    QSet<QWidget*> m_widgetsBefore;
};

class TaskModel : public TasksFixture
{
};

class ViewThumbnailService : public TasksFixture
{
};

class ExternalTasks : public TasksFixture
{
};

/// The mean of a picture's red, green and blue over every pixel.
[[nodiscard]] double meanLevel(const QImage& picture)
{
    double sum = 0.0;
    for (int y = 0; y < picture.height(); ++y)
    {
        for (int x = 0; x < picture.width(); ++x)
        {
            const QColor colour = picture.pixelColor(x, y);
            sum += (colour.red() + colour.green() + colour.blue()) / 3.0;
        }
    }
    return sum / (static_cast<double>(picture.width()) * picture.height());
}

} // namespace

// A process window registered is a task: the descriptor it was launched as names it, with its category and its glyph -
// the descriptor's icon, else its action's, else the generic one, and the generic one too for an icon that is a picture
// in colours of its own, which the rail and the header cannot draw in the look's - and the image it targets; one made
// outside a launch is named by its own name. A model made after the windows are open takes them in, their targets with
// them.
TEST_F(TaskModel, ARegisteredProcessIsATaskWithItsDescriptorsNamesAndItsTarget)
{
    const RegistryKept kept;
    const ProcessDescriptor curves =
        descriptorOf("tests.curves", "Curves Transformation", "transforms", "actionCurves_Transformation", "histogram");
    const ProcessDescriptor open =
        descriptorOf("tests.open", "Opener", "files", std::string(an::ui::shell::ids::kOpen));
    const ProcessDescriptor plain = descriptorOf("tests.plain", "Plain", "filters", "actionNoSuchAction");
    const ProcessDescriptor pictured =
        descriptorOf("tests.pictured", "Pictured", "tone_brightness", std::string(an::ui::shell::ids::kAdjustHSL));
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(curves));
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(open));
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(plain));
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(pictured));
    ImageViewControl* view = viewOf(QStringLiteral("M31"));
    ASSERT_NE(view, nullptr);

    Model& tasks = model();
    ImageProcessControl* first = processOn(view, "CurvesTransformationProcess", &curves);
    // The shell's presenter says which image the process targets.
    tasks.setTarget(*first, view);
    ASSERT_EQ(tasks.tasks().size(), 1u);
    const Task& task = tasks.tasks().front();
    EXPECT_NE(task.id, 0u);
    EXPECT_EQ(task.descriptorId, "tests.curves");
    EXPECT_EQ(task.displayName, QStringLiteral("Curves Transformation"));
    EXPECT_EQ(task.processName, QStringLiteral("CurvesTransformationProcess"));
    EXPECT_EQ(task.category, QStringLiteral("transforms"));
    EXPECT_EQ(task.iconKey, QStringLiteral("histogram"));
    EXPECT_EQ(task.process.data(), first);
    EXPECT_EQ(task.target.data(), view);
    EXPECT_EQ(task.targetName, QString::fromStdString(view->getUniqueName()));
    EXPECT_EQ(task.surface, an::ui::ProcessSurface::Window);
    EXPECT_EQ(task.presentation, an::ui::shell::TaskPresentation::Window);
    EXPECT_EQ(task.run.phase, Phase::Idle);
    EXPECT_EQ(tasks.taskFor(first), &task);

    (void)processOn(view, "OpenerProcess", &open);
    (void)processOn(view, "PlainProcess", &plain);
    auto* unlaunched = processOn(view, "Unlaunched Process");
    ASSERT_EQ(tasks.tasks().size(), 4u);
    const an::ui::shell::ActionSpec* opener = an::ui::shell::ActionCatalogue::specOf(an::ui::shell::ids::kOpen);
    ASSERT_NE(opener, nullptr);
    EXPECT_EQ(tasks.tasks()[1].iconKey, QString::fromLatin1(opener->iconKey)) << "the action's icon";
    EXPECT_EQ(tasks.tasks()[2].iconKey, QString::fromLatin1(Model::kGenericGlyph));
    EXPECT_EQ(tasks.taskFor(unlaunched)->displayName, QStringLiteral("Unlaunched Process"));
    EXPECT_TRUE(tasks.taskFor(unlaunched)->descriptorId.empty());
    EXPECT_TRUE(tasks.taskFor(unlaunched)->category.isEmpty());

    // A model made now takes the open windows in, each with the image it targets.
    const Model later(m_core.openProcesses());
    EXPECT_EQ(later.tasks().size(), 4u);
    ASSERT_NE(later.taskFor(unlaunched), nullptr);
    EXPECT_EQ(later.taskFor(unlaunched)->target.data(), view);

    // An action whose icon is a picture in colours of its own - Hue/Saturation/Lightness's - gives its task the generic
    // glyph.
    (void)processOn(view, "PicturedProcess", &pictured);
    ASSERT_EQ(tasks.tasks().size(), 5u);
    EXPECT_EQ(tasks.tasks()[4].iconKey.toStdString(), std::string(Model::kGenericGlyph));
}

// A process launched on no image chooses every image it reads: its task has no single target, whatever image the
// process tells it works on, so it is named by its process alone and shows no image's thumbnail.
TEST_F(TaskModel, AProcessLaunchedOnNoImageHasNoTarget)
{
    const RegistryKept kept;
    ProcessDescriptor composition =
        descriptorOf("tests.composition", "Channel Composition", "color", "actionChannelComposition");
    composition.launch_mode = an::ui::process_registry::ProcessLaunchMode::TopLevel;
    composition.launch_single_image = nullptr;
    composition.launch_top_level = []() {};
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(composition));
    ImageViewControl* view = viewOf(QStringLiteral("red"));
    ASSERT_NE(view, nullptr);

    Model& tasks = model();
    ImageProcessControl* process = processOn(view, "Channel Composition", &composition);
    ASSERT_EQ(tasks.tasks().size(), 1u);
    const Task& task = tasks.tasks().front();
    EXPECT_FALSE(task.singleTarget);
    EXPECT_TRUE(task.target.isNull()) << "the image its first input is read from is not its target";
    EXPECT_TRUE(task.targetName.isEmpty());
    tasks.setTarget(*process, view);
    EXPECT_TRUE(tasks.tasks().front().target.isNull());
    EXPECT_TRUE(tasks.tasksOn(view).empty());

    // A process launched on an image keeps its target.
    const ProcessDescriptor curves =
        descriptorOf("tests.curves", "Curves Transformation", "transforms", "actionCurves_Transformation");
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(curves));
    ImageProcessControl* const second = processOn(view, "Curves", &curves);
    tasks.setTarget(*second, view);
    ASSERT_EQ(tasks.tasks().size(), 2u);
    EXPECT_TRUE(tasks.tasks()[1].singleTarget);
    EXPECT_EQ(tasks.tasks()[1].target.data(), view);
}

// The same process opened over two images is two tasks, each on its own view.
TEST_F(TaskModel, TheSameProcessOnTwoImagesIsTwoTasks)
{
    ImageViewControl* left = viewOf(QStringLiteral("left"));
    ImageViewControl* right = viewOf(QStringLiteral("right"));
    ASSERT_TRUE(left != nullptr && right != nullptr);
    Model& tasks = model();
    ImageProcessControl* onLeft = processOn(left, "Curves Transformation");
    ImageProcessControl* onRight = processOn(right, "Curves Transformation");
    tasks.setTarget(*onLeft, left);
    tasks.setTarget(*onRight, right);

    ASSERT_EQ(tasks.tasks().size(), 2u);
    const TaskId leftId = tasks.taskFor(onLeft)->id;
    const TaskId rightId = tasks.taskFor(onRight)->id;
    EXPECT_NE(leftId, rightId);
    EXPECT_EQ(tasks.tasksOn(left), std::vector<TaskId>{leftId});
    EXPECT_EQ(tasks.tasksOn(right), std::vector<TaskId>{rightId});
    EXPECT_TRUE(tasks.tasksOn(nullptr).empty());

    // A process pointed at the other image is a task on that one.
    tasks.setTarget(*onLeft, right);
    EXPECT_TRUE(tasks.tasksOn(left).empty());
    EXPECT_EQ(tasks.tasksOn(right), (std::vector<TaskId>{leftId, rightId}));
}

// The task whose run is on its way over a view is the one the view is blocked by; none once the run has ended.
TEST_F(TaskModel, TheRunningTaskOnAView)
{
    ImageViewControl* view = viewOf(QStringLiteral("target"));
    ImageViewControl* other = viewOf(QStringLiteral("other"));
    ASSERT_TRUE(view != nullptr && other != nullptr);
    Model& tasks = model();
    ImageProcessControl* idle = processOn(view, "Idle Process");
    ImageProcessControl* running = processOn(view, "Running Process");
    tasks.setTarget(*idle, view);
    tasks.setTarget(*running, view);
    EXPECT_EQ(tasks.runningTaskOn(view), nullptr);

    tasks.setRunState(*running, an::ui::runningState({}, 0.42));
    ASSERT_NE(tasks.runningTaskOn(view), nullptr);
    EXPECT_EQ(tasks.runningTaskOn(view)->process.data(), running);
    EXPECT_EQ(tasks.runningTaskOn(view)->run.progress, std::optional<double>(0.42));
    EXPECT_EQ(tasks.runningTaskOn(other), nullptr);

    tasks.setRunState(*running, ProcessRunState{.phase = Phase::Succeeded});
    EXPECT_EQ(tasks.runningTaskOn(view), nullptr);
}

// A run that ends while its task is not the current one leaves its result - succeeded or failed - until the task is
// shown, and then it is let go; one that ends while its task is current is seen; a stop leaves no result to see.
TEST_F(TaskModel, AnEndedRunLeavesItsResultUntilTheTaskIsShown)
{
    ImageViewControl* view = viewOf(QStringLiteral("target"));
    ASSERT_NE(view, nullptr);
    Model& tasks = model();
    ImageProcessControl* process = processOn(view, "Curves Transformation");
    const TaskId id = tasks.taskFor(process)->id;
    ASSERT_EQ(tasks.current(), 0u);

    tasks.setRunState(*process, an::ui::runningState());
    tasks.setRunState(*process, ProcessRunState{.phase = Phase::Succeeded});
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Succeeded);
    EXPECT_TRUE(tasks.task(id)->unseenResult);
    ASSERT_TRUE(tasks.setCurrent(id));
    EXPECT_EQ(tasks.current(), id);
    EXPECT_FALSE(tasks.task(id)->unseenResult);
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Idle);

    tasks.setRunState(*process, an::ui::runningState());
    tasks.setRunState(*process, ProcessRunState{.phase = Phase::Failed, .text = QStringLiteral("out of memory")});
    EXPECT_FALSE(tasks.task(id)->unseenResult) << "it ended while it was shown";
    EXPECT_EQ(tasks.task(id)->run.text, QStringLiteral("out of memory"));

    ASSERT_TRUE(tasks.setCurrent(0u));
    tasks.setRunState(*process, an::ui::runningState());
    EXPECT_FALSE(tasks.task(id)->unseenResult) << "a new run lets the last result go";
    tasks.setRunState(*process, ProcessRunState{.phase = Phase::Failed, .text = QStringLiteral("out of memory")});
    EXPECT_TRUE(tasks.task(id)->unseenResult);
    tasks.setRunState(*process, an::ui::runningState());
    tasks.setRunState(*process, ProcessRunState{.phase = Phase::Cancelled});
    EXPECT_FALSE(tasks.task(id)->unseenResult) << "a stop says nothing";
    EXPECT_FALSE(tasks.setCurrent(id + 1000u)) << "an id the model does not hold";
}

// A process window that goes takes its task with it, the current task among them.
TEST_F(TaskModel, AWindowThatGoesTakesItsTask)
{
    ImageViewControl* view = viewOf(QStringLiteral("target"));
    ASSERT_NE(view, nullptr);
    Model& tasks = model();
    ImageProcessControl* kept = processOn(view, "Kept");
    ImageProcessControl* gone = processOn(view, "Gone");
    const TaskId goneId = tasks.taskFor(gone)->id;
    ASSERT_TRUE(tasks.setCurrent(goneId));

    delete gone;
    ASSERT_EQ(tasks.tasks().size(), 1u);
    EXPECT_EQ(tasks.tasks().front().process.data(), kept);
    EXPECT_EQ(tasks.task(goneId), nullptr);
    EXPECT_EQ(tasks.current(), 0u);
}

// Every change is told to the observers, in the order it happened, and the observers in the order they came; a change
// that changes nothing is told to none, and an observer that left is told nothing.
TEST_F(TaskModel, ObserversAreToldInOrder)
{
    ImageViewControl* view = viewOf(QStringLiteral("target"));
    ASSERT_NE(view, nullptr);
    Model& tasks = model();
    std::vector<std::string> told;
    const auto record = [&told](const char* who) {
        return [&told, who](const Model::Change change, const TaskId id) {
            const char* names[] = {"added", "removed", "changed", "current"};
            told.push_back(std::string(who) + " " + names[static_cast<int>(change)] + " " + std::to_string(id));
        };
    };
    const std::size_t first = tasks.subscribe(record("a"));
    const std::size_t second = tasks.subscribe(record("b"));

    ImageProcessControl* process = processOn(view, "Curves Transformation");
    const TaskId id = tasks.taskFor(process)->id;
    tasks.setTarget(*process, view);
    tasks.setTarget(*process, view);
    tasks.setRunState(*process, an::ui::runningState());
    tasks.setCurrent(id);
    tasks.unsubscribe(second);
    delete process;
    const std::string n = std::to_string(id);
    EXPECT_EQ(told, (std::vector<std::string>{"a added " + n, "b added " + n, "a changed " + n, "b changed " + n,
                                              "a changed " + n, "b changed " + n, "a current " + n, "b current " + n,
                                              "a current 0", "a removed " + n}));
    tasks.unsubscribe(first);
}

// A thumbnail is a square of 60 pixels: the whole image, presented as the view presents it - linear, its samples read
// as they are; stretched, brighter - with no call of the engine on the GUI thread.
TEST_F(ViewThumbnailService, ASixtyPixelSquareThroughTheViewsDisplay)
{
    const auto dark = [](std::uint32_t x, std::uint32_t y) { return 0.01f + 0.0004f * static_cast<float>(x + y); };
    ImageViewControl* linear = viewOf(QStringLiteral("linear"), 160u, 96u, dark);
    ImageViewControl* stretched = viewOf(QStringLiteral("stretched"), 160u, 96u, dark);
    ASSERT_TRUE(linear != nullptr && stretched != nullptr);
    linear->setViewMode(ImageViewMode::LINEAR_MODE);
    stretched->setViewMode(ImageViewMode::AUTOSTRETCH_MODE);
    an::tests::shellcore::settle();

    Thumbnails& service = thumbnails();
    std::vector<ImageViewControl*> told;
    const std::size_t token =
        service.subscribe([&told](ImageViewControl* view, const QImage&) { told.push_back(view); });
    service.follow(linear);
    service.follow(stretched);
    ASSERT_TRUE(pumpUntil([&service]() { return service.isIdle() && service.telemetry().published >= 2u; }));

    const QImage plain = service.thumbnail(linear);
    const QImage bright = service.thumbnail(stretched);
    ASSERT_FALSE(plain.isNull());
    EXPECT_EQ(plain.size(), QSize(Thumbnails::kSide, Thumbnails::kSide));
    EXPECT_EQ(bright.size(), QSize(Thumbnails::kSide, Thumbnails::kSide));
    // The linear picture holds the samples as they are, a few hundredths of full scale.
    EXPECT_LT(meanLevel(plain), 0.25 * 255.0);
    EXPECT_GT(meanLevel(bright), meanLevel(plain) + 20.0) << "the stretched view's picture is stretched";
    EXPECT_EQ(told.size(), 2u);
    EXPECT_EQ(service.telemetry().engineCallsOnGuiThread, 0u);
    EXPECT_GT(service.telemetry().engineCalls, 0u);
    service.unsubscribe(token);
}

// A rendering is admitted as a preview that never waits: while every thread of the session is held it is refused - no
// request of the session waits - and it is asked for again a little later, once the threads are free.
TEST_F(ViewThumbnailService, AdmittedWithTryAdmitAsAPreview)
{
    ImageViewControl* view = viewOf(QStringLiteral("refused"));
    ASSERT_NE(view, nullptr);
    an::tests::shellcore::settle();
    // Every thread is held only when nothing else holds one as the hold is taken: what the view started as it was made
    // has ended first. Taken beside it, the hold had the threads it left, and the rendering was admitted on the ones
    // it gave back - about once in forty runs.
    ASSERT_TRUE(pumpUntil([this]() {
        const an::consumer::AdmissionSnapshot now = session().admission();
        return now.previewThreads == 0u && now.otherThreads == 0u;
    })) << "the session never came to rest";
    std::optional<an::consumer::OperationScope> held;
    {
        an::Result<an::consumer::OperationScope> admitted = session().tryAdmit(
            an::consumer::OperationRequest{.purpose = an::consumer::OperationPurpose::Apply, .maxConcurrency = 0u});
        ASSERT_TRUE(admitted.hasValue()) << admitted.status().message();
        held.emplace(std::move(*admitted));
    }
    const an::consumer::AdmissionSnapshot before = session().admission();
    ASSERT_EQ(before.otherThreads, before.width) << "the hold left a thread of the session free";

    Thumbnails& service = thumbnails();
    service.follow(view);
    const auto counts = [&service]() {
        const an::ui::shell::ViewThumbnailTelemetry told = service.telemetry();
        return "started " + std::to_string(told.started) + ", published " + std::to_string(told.published) +
               ", discarded " + std::to_string(told.discarded) + ", refused " + std::to_string(told.refused) +
               ", failed " + std::to_string(told.failed);
    };
    ASSERT_TRUE(pumpUntil([&service]() { return service.telemetry().refused >= 1u; })) << counts();
    EXPECT_TRUE(service.thumbnail(view).isNull());
    EXPECT_GT(session().admission().refusedBusy, before.refusedBusy);
    EXPECT_EQ(session().admission().queued, 0u) << "a rendering never waits for a thread";

    held.reset();
    ASSERT_TRUE(pumpUntil([&service]() { return service.isIdle() && service.telemetry().published >= 1u; }));
    EXPECT_FALSE(service.thumbnail(view).isNull());
}

// The image updated, the thumbnail is made again; the view gone, its thumbnail is dropped and its listeners told.
TEST_F(ViewThumbnailService, RedoneOnAnImageUpdateAndDroppedWhenTheViewGoes)
{
    ImageViewControl* view = viewOf(QStringLiteral("updated"));
    ASSERT_NE(view, nullptr);
    view->setViewMode(ImageViewMode::LINEAR_MODE);
    Thumbnails& service = thumbnails();
    QImage last;
    int dropped = 0;
    const std::size_t token = service.subscribe([&last, &dropped](ImageViewControl*, const QImage& thumbnail) {
        last = thumbnail;
        dropped += thumbnail.isNull() ? 1 : 0;
    });
    service.follow(view);
    ASSERT_TRUE(pumpUntil([&service]() { return service.isIdle() && service.telemetry().published >= 1u; }));
    const double before = meanLevel(service.thumbnail(view));

    std::optional<an::consumer::ImageAsset> brighter =
        greyAsset(session(), 8u, 4u, [](std::uint32_t, std::uint32_t) { return 0.75f; });
    ASSERT_TRUE(brighter.has_value());
    view->replaceImage(std::move(*brighter));
    ASSERT_TRUE(pumpUntil([&service]() { return service.isIdle() && service.telemetry().published >= 2u; }));
    EXPECT_GT(meanLevel(service.thumbnail(view)), before + 100.0);
    EXPECT_EQ(last.cacheKey(), service.thumbnail(view).cacheKey());

    // The view goes as the application lets it go: its dock, which holds it, deleted.
    const QPointer<ImageViewControl> going(view);
    m_core.viewService().manager().clear();
    for (QPointer<QWidget>& dock : m_docks)
    {
        delete dock.data();
    }
    delete going.data();
    an::tests::shellcore::settle();
    EXPECT_FALSE(service.follows(view));
    EXPECT_TRUE(service.thumbnail(view).isNull());
    EXPECT_EQ(dropped, 1);
    EXPECT_TRUE(last.isNull());
    service.unsubscribe(token);
}

// A view let go and followed again is followed afresh: a rendering asked for before it was let go lands on nothing,
// and the service comes to rest once the new one has landed.
TEST_F(ViewThumbnailService, ARenderingAskedBeforeAViewWasFollowedAgainLandsOnNothing)
{
    ImageViewControl* view = viewOf(QStringLiteral("followed-again"));
    ASSERT_NE(view, nullptr);
    an::tests::shellcore::settle();
    Thumbnails& service = thumbnails();
    service.follow(view);
    service.forget(view);
    service.follow(view);
    ASSERT_TRUE(pumpUntil([&service]() { return service.isIdle() && service.telemetry().published >= 1u; }))
        << "the service never came to rest: the rendering of the view let go was counted against the new following";
    EXPECT_GE(service.telemetry().discarded, 1u);
    EXPECT_FALSE(service.thumbnail(view).isNull());
}

// The service gone while a rendering waits on its image's lease: the rendering ends on its worker once the lease is
// free, and lands nothing - no listener is told.
TEST_F(ViewThumbnailService, ARenderingThatEndsAfterTheServiceWentLandsNothing)
{
    ImageViewControl* view = viewOf(QStringLiteral("gone-while-rendering"));
    ASSERT_NE(view, nullptr);
    an::tests::shellcore::settle();
    const std::shared_ptr<an::consumer::ImageAsset> asset =
        std::const_pointer_cast<an::consumer::ImageAsset>(view->document().asset());
    ASSERT_NE(asset, nullptr);
    std::optional<an::consumer::AssetWriteLease> writer;
    {
        an::Result<an::consumer::AssetWriteLease> held = asset->write();
        ASSERT_TRUE(held.hasValue()) << held.status().message();
        writer.emplace(std::move(*held));
    }
    int told = 0;
    {
        Thumbnails& service = thumbnails();
        (void)service.subscribe([&told](ImageViewControl*, const QImage&) { ++told; });
        service.follow(view);
        ASSERT_FALSE(service.isIdle()) << "no rendering was under way";
    }
    m_thumbnails.reset();
    writer.reset();
    EXPECT_TRUE(QThreadPool::globalInstance()->waitForDone(30000)) << "the rendering never ended";
    an::tests::shellcore::settle();
    EXPECT_EQ(told, 0) << "a rendering landed after the service went";
}

// A session of the extension host is an External task from the moment it starts: no process window, named by the
// descriptor it was launched for with its glyph and its category, on the image it was launched on. A model made while a
// session runs takes it in. The session's end as it should takes the task away, the current one among them, and the
// observers are told both.
// A session whose panel the application draws is its process's task, made when the process registers: the session
// makes no task of its own, while it runs or when it ends.
TEST_F(ExternalTasks, ASessionWhosePanelTheApplicationDrawsIsNoTaskOfItsOwn)
{
    ImageViewControl* view = viewOf(QStringLiteral("M51"));
    ASSERT_NE(view, nullptr);
    using Sessions = an::tests::shellcore::StandInExtensionSessions;
    an::ui::extensions::ExtensionSessionStanding hosted =
        Sessions::session("hosted", "an.demo.hosted", QStringLiteral("Hosted Demo"), view);
    hosted.hostedPanel = true;
    m_sessions.stand(hosted);

    Model& tasks = modelOverSessions();
    EXPECT_TRUE(tasks.tasks().empty()) << "a session running when the model is made";
    hosted.host = an::ui::extensions::ExtensionHostStanding::Ready;
    m_sessions.stand(hosted);
    EXPECT_TRUE(tasks.tasks().empty()) << "a session that moves on";
    EXPECT_EQ(tasks.taskForSession("hosted"), nullptr);
    m_sessions.end("hosted", true, QStringLiteral("crashed"));
    EXPECT_TRUE(tasks.tasks().empty()) << "a session that ends";
}

TEST_F(ExternalTasks, ASessionAddsATaskAndItsEndRemovesIt)
{
    const RegistryKept kept;
    const ProcessDescriptor denoise =
        descriptorOf("an.demo.denoise", "Demo Denoise", "extensions", "actionDemoDenoise", "extension");
    ASSERT_TRUE(ProcessRegistry::instance().registerProcess(denoise));
    ImageViewControl* view = viewOf(QStringLiteral("M42"));
    ASSERT_NE(view, nullptr);
    using Sessions = an::tests::shellcore::StandInExtensionSessions;
    m_sessions.stand(Sessions::session("early", "an.demo.denoise", QStringLiteral("Demo Denoise"), view));

    Model& tasks = modelOverSessions();
    EXPECT_EQ(m_sessions.observers(), 1);
    ASSERT_EQ(tasks.tasks().size(), 1u) << "a session running when the model is made is a task";
    const Task early = tasks.tasks().front();
    EXPECT_EQ(early.presentation, an::ui::shell::TaskPresentation::External);
    EXPECT_TRUE(early.process.isNull());
    EXPECT_EQ(early.sessionId, "early");
    EXPECT_EQ(early.descriptorId, "an.demo.denoise");
    EXPECT_EQ(early.displayName, QStringLiteral("Demo Denoise"));
    EXPECT_EQ(early.category, QStringLiteral("extensions"));
    EXPECT_EQ(early.iconKey, QStringLiteral("extension"));
    EXPECT_EQ(early.target.data(), view);
    EXPECT_EQ(early.targetName, QString::fromStdString(view->getUniqueName()));
    EXPECT_EQ(early.host, an::ui::extensions::ExtensionHostStanding::Starting);
    EXPECT_EQ(tasks.taskForSession("early"), tasks.task(early.id));

    std::vector<std::string> told;
    const std::size_t token = tasks.subscribe([&told](const Model::Change change, const TaskId id) {
        const char* names[] = {"added", "removed", "changed", "current"};
        told.push_back(std::string(names[static_cast<int>(change)]) + " " + std::to_string(id));
    });
    // A session of no descriptor the registry holds is named as it was launched.
    m_sessions.stand(Sessions::session("late", "an.gone.process", QStringLiteral("Gone Process")));
    const Task* late = tasks.taskForSession("late");
    ASSERT_NE(late, nullptr);
    const TaskId lateId = late->id;
    EXPECT_EQ(late->displayName, QStringLiteral("Gone Process"));
    EXPECT_EQ(late->iconKey, QString::fromLatin1(Model::kGenericGlyph));
    EXPECT_TRUE(late->target.isNull());
    EXPECT_TRUE(late->targetName.isEmpty());

    Sessions::Standing ready = Sessions::session("late", "an.gone.process", QStringLiteral("Gone Process"));
    ready.host = an::ui::extensions::ExtensionHostStanding::Ready;
    m_sessions.stand(ready);
    EXPECT_EQ(tasks.task(lateId)->host, an::ui::extensions::ExtensionHostStanding::Ready);
    ASSERT_TRUE(tasks.setCurrent(lateId));
    m_sessions.end("late");
    EXPECT_EQ(tasks.task(lateId), nullptr);
    EXPECT_EQ(tasks.taskForSession("late"), nullptr);
    EXPECT_EQ(tasks.current(), 0u);
    const std::string n = std::to_string(lateId);
    EXPECT_EQ(told,
              (std::vector<std::string>{"added " + n, "changed " + n, "current " + n, "current 0", "removed " + n}));
    tasks.unsubscribe(token);
    m_model.reset();
    EXPECT_EQ(m_sessions.observers(), 0) << "the model stops listening when it goes";
}

// The run of the window a host shows reaches its task with how far it has come; a run that ended while the task was not
// looked at leaves its result until it is shown. A host's run never blocks the image: the host holds no lock on it.
TEST_F(ExternalTasks, ProgressReachesTheTasksRun)
{
    ImageViewControl* view = viewOf(QStringLiteral("target"));
    ASSERT_NE(view, nullptr);
    using Sessions = an::tests::shellcore::StandInExtensionSessions;
    Model& tasks = modelOverSessions();
    Sessions::Standing standing = Sessions::session("s1", "an.demo.denoise", QStringLiteral("Demo Denoise"), view);
    standing.host = an::ui::extensions::ExtensionHostStanding::Ready;
    m_sessions.stand(standing);
    const TaskId id = tasks.taskForSession("s1")->id;

    standing.run = an::ui::runningState(QStringLiteral("Denoising"), 0.42);
    m_sessions.stand(standing);
    ASSERT_TRUE(tasks.task(id)->run.running());
    EXPECT_EQ(tasks.task(id)->run.progress, std::optional<double>(0.42));
    EXPECT_EQ(tasks.task(id)->run.text, QStringLiteral("Denoising"));
    EXPECT_EQ(tasks.runningTaskOn(view), nullptr) << "a host's run holds no lock on its image";

    standing.run = ProcessRunState{.phase = Phase::Succeeded};
    m_sessions.stand(standing);
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Succeeded);
    EXPECT_TRUE(tasks.task(id)->unseenResult);
    ASSERT_TRUE(tasks.setCurrent(id));
    EXPECT_FALSE(tasks.task(id)->unseenResult);
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Idle);
    standing.raisesItsWindow = true;
    m_sessions.stand(standing);
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Idle) << "a run already seen is not shown again";
    EXPECT_TRUE(tasks.task(id)->raisesItsWindow);
}

// A host that stops answering fails its task, and a session that ended because its host failed leaves the task failed,
// with why, until the person closes it: showing it does not let the failure go, and the task is no session's any more.
TEST_F(ExternalTasks, AHostThatDiesLeavesAFailedTaskUntilItIsDismissed)
{
    using Sessions = an::tests::shellcore::StandInExtensionSessions;
    Model& tasks = modelOverSessions();
    Sessions::Standing standing = Sessions::session("s1", "an.demo.denoise", QStringLiteral("Demo Denoise"));
    standing.host = an::ui::extensions::ExtensionHostStanding::Ready;
    m_sessions.stand(standing);
    const TaskId id = tasks.taskForSession("s1")->id;

    standing.host = an::ui::extensions::ExtensionHostStanding::NotResponding;
    m_sessions.stand(standing);
    EXPECT_EQ(tasks.task(id)->host, an::ui::extensions::ExtensionHostStanding::NotResponding);
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Failed);
    EXPECT_TRUE(tasks.task(id)->unseenResult);

    m_sessions.end("s1", true, QStringLiteral("The extension stopped responding."));
    const Task* failed = tasks.task(id);
    ASSERT_NE(failed, nullptr) << "a host that died leaves its task";
    EXPECT_TRUE(failed->hostFailed);
    EXPECT_EQ(failed->run.phase, Phase::Failed);
    EXPECT_EQ(failed->run.text, QStringLiteral("The extension stopped responding."));
    EXPECT_FALSE(failed->raisesItsWindow);
    EXPECT_EQ(tasks.taskForSession("s1"), nullptr) << "the task is no session's any more";
    ASSERT_TRUE(tasks.setCurrent(id));
    EXPECT_EQ(tasks.task(id)->run.phase, Phase::Failed) << "showing a failed task does not let the failure go";
    EXPECT_TRUE(tasks.task(id)->unseenResult);
    EXPECT_FALSE(tasks.raiseExternal(id)) << "a host that is gone shows nothing";

    EXPECT_TRUE(tasks.closeExternal(id));
    EXPECT_EQ(tasks.task(id), nullptr);
    EXPECT_TRUE(m_sessions.closed().empty()) << "a failed task is dismissed, no session is closed";
}

// Show and Close of an External task ask its host through the feed: Show only of a host that raises its window, Close
// ends the session and takes its task. Neither acts on a task of a process window.
TEST_F(ExternalTasks, ShowAndCloseAskTheHost)
{
    ImageViewControl* view = viewOf(QStringLiteral("target"));
    ASSERT_NE(view, nullptr);
    using Sessions = an::tests::shellcore::StandInExtensionSessions;
    Model& tasks = modelOverSessions();
    Sessions::Standing standing = Sessions::session("s1", "an.demo.denoise", QStringLiteral("Demo Denoise"), view);
    standing.host = an::ui::extensions::ExtensionHostStanding::Ready;
    m_sessions.stand(standing);
    const TaskId id = tasks.taskForSession("s1")->id;

    EXPECT_FALSE(tasks.raiseExternal(id)) << "a host that does not raise its window";
    EXPECT_TRUE(m_sessions.raised().empty());
    standing.raisesItsWindow = true;
    m_sessions.stand(standing);
    EXPECT_TRUE(tasks.raiseExternal(id));
    EXPECT_EQ(m_sessions.raised(), (std::vector<std::string>{"s1"}));

    ImageProcessControl* process = processOn(view, "Curves Transformation");
    const TaskId processTask = tasks.taskFor(process)->id;
    EXPECT_FALSE(tasks.raiseExternal(processTask));
    EXPECT_FALSE(tasks.closeExternal(processTask));

    EXPECT_TRUE(tasks.closeExternal(id));
    EXPECT_EQ(m_sessions.closed(), (std::vector<std::string>{"s1"}));
    EXPECT_EQ(tasks.task(id), nullptr) << "the session ended as it should";
    EXPECT_EQ(tasks.tasks().size(), 1u);
}

namespace
{

/// Process settings kept in memory, as the store keeps them: a window's state, its size and the settings' text.
class KeptProcessSettings final : public an::ui::IProcessSettingsProvider
{
public:
    struct Row
    {
        int state = 0;
        int width = -1;
        int height = -1;
        QString json;
    };

    bool upsert(const QString& processName, const int state, const int width, const int height,
                const QString& json) override
    {
        rows[processName] = Row{state, width, height, json};
        return true;
    }

    bool select(const QString& processName, int& state, int& width, int& height, QString& json) override
    {
        const auto found = rows.find(processName);
        if (found == rows.end())
        {
            return false;
        }
        state = found->second.state;
        width = found->second.width;
        height = found->second.height;
        json = found->second.json;
        return true;
    }

    std::map<QString, Row> rows;
};

} // namespace

// A task's window opens at the size its process's window was last given, or at three quarters of the centre when it
// was never given one; within the screen's available area when that holds the least size, and never under the least.
TEST(FloatingTaskSize, IsTheProcessWindowsKeptSizeWithinTheScreenAndNeverUnderTheLeast)
{
    KeptProcessSettings settings;
    const QSize least(720, 480);
    const QSize centre(1600, 1000);
    const std::optional<QSize> screen = QSize(1920, 1040);
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, screen),
              QSize(1200, 750))
        << "never given a size: three quarters of the centre";
    EXPECT_EQ(an::ui::shell::floatingTaskSize(nullptr, QStringLiteral("Curves"), centre, least, screen),
              QSize(1200, 750));

    settings.rows[QStringLiteral("Curves")] = {0, 900, 640, QStringLiteral("{}")};
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, screen),
              QSize(900, 640));
    settings.rows[QStringLiteral("Curves")] = {0, 2600, 1500, QString()};
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, screen),
              QSize(1920, 1040))
        << "a kept size larger than the screen";
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, std::nullopt),
              QSize(2600, 1500))
        << "no screen bounds nothing";
    settings.rows[QStringLiteral("Curves")] = {0, 300, 200, QString()};
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, screen), least);
    settings.rows[QStringLiteral("Curves")] = {0, 2600, 1500, QString()};
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, QSize(640, 400)),
              QSize(2600, 1500))
        << "a screen that cannot hold the least size bounds nothing";
    settings.rows[QStringLiteral("Curves")] = {0, 0, 640, QString()};
    EXPECT_EQ(an::ui::shell::floatingTaskSize(&settings, QStringLiteral("Curves"), centre, least, screen),
              QSize(1200, 750))
        << "a kept size of no width is no size";
}

// The size a task's window was given is kept where its process's window's size is kept, and the process's settings
// and its window's state stay as they are; a size of nothing keeps nothing.
TEST(FloatingTaskSize, IsKeptBesideTheProcessesSettings)
{
    KeptProcessSettings settings;
    an::ui::shell::keepFloatingTaskSize(&settings, QStringLiteral("Curves"), QSize(1000, 700));
    ASSERT_EQ(settings.rows.count(QStringLiteral("Curves")), 1u);
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].width, 1000);
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].height, 700);
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].state, static_cast<int>(Qt::WindowNoState));

    settings.rows[QStringLiteral("Curves")] = {static_cast<int>(Qt::WindowMaximized), 1000, 700,
                                               QStringLiteral("{\"points\":3}")};
    an::ui::shell::keepFloatingTaskSize(&settings, QStringLiteral("Curves"), QSize(1100, 760));
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].width, 1100);
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].height, 760);
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].state, static_cast<int>(Qt::WindowMaximized));
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].json, QStringLiteral("{\"points\":3}"));

    an::ui::shell::keepFloatingTaskSize(&settings, QStringLiteral("Curves"), QSize());
    an::ui::shell::keepFloatingTaskSize(&settings, QString(), QSize(10, 10));
    an::ui::shell::keepFloatingTaskSize(nullptr, QStringLiteral("Curves"), QSize(10, 10));
    EXPECT_EQ(settings.rows[QStringLiteral("Curves")].width, 1100);
    EXPECT_EQ(settings.rows.size(), 1u);
}

namespace
{

using an::ui::ProcessRunState;
using an::ui::shell::RunEndNotice;
using an::ui::shell::RunEndSubject;
using an::ui::shell::TaskPresentation;

[[nodiscard]] ProcessRunState phaseOf(const ProcessRunState::Phase phase, const QString& text = {})
{
    ProcessRunState state;
    state.phase = phase;
    state.text = text;
    return state;
}

} // namespace

// A run's end is said to assistive technology: applied to its image, applied, finished for work of its own, failed with
// why at once, stopped; nothing is said of a change that is not a run that ended.
TEST(RunEndNotices, TheEndOfARunIsSaidToAssistiveTechnology)
{
    const ProcessRunState running = an::ui::runningState();
    const ProcessRunState succeeded = phaseOf(ProcessRunState::Phase::Succeeded);
    RunEndSubject curves{.displayName = QStringLiteral("Curves"), .targetName = QStringLiteral("M42")};
    EXPECT_EQ(an::ui::shell::runEndAnnouncement(running, succeeded, curves)->text,
              QStringLiteral("Curves applied to M42"));
    EXPECT_FALSE(an::ui::shell::runEndAnnouncement(running, succeeded, curves)->assertive);
    curves.targetName.clear();
    EXPECT_EQ(an::ui::shell::runEndAnnouncement(running, succeeded, curves)->text, QStringLiteral("Curves applied"));
    const RunEndSubject job{.displayName = QStringLiteral("Image Integration"), .ownWork = true};
    EXPECT_EQ(an::ui::shell::runEndAnnouncement(running, succeeded, job)->text,
              QStringLiteral("Image Integration finished"));

    const std::optional<an::ui::shell::RunEndAnnouncement> failed = an::ui::shell::runEndAnnouncement(
        running, phaseOf(ProcessRunState::Phase::Failed, QStringLiteral("out of memory")), curves);
    ASSERT_TRUE(failed.has_value());
    EXPECT_EQ(failed->text, QStringLiteral("Curves failed: out of memory"));
    EXPECT_TRUE(failed->assertive) << "a failure is said at once";
    EXPECT_EQ(an::ui::shell::runEndAnnouncement(running, phaseOf(ProcessRunState::Phase::Failed), curves)->text,
              QStringLiteral("Curves failed"));
    EXPECT_EQ(an::ui::shell::runEndAnnouncement(running, phaseOf(ProcessRunState::Phase::Cancelled), curves)->text,
              QStringLiteral("Curves stopped"));

    EXPECT_FALSE(an::ui::shell::runEndAnnouncement(ProcessRunState{}, succeeded, curves).has_value())
        << "a run that was not on its way";
    EXPECT_FALSE(an::ui::shell::runEndAnnouncement(running, an::ui::runningState(QStringLiteral("more")), curves));
}

// Work of its own that ends while another place is shown is said where the person is, with Show; on its own page, or
// floating, it says how it ended itself. A run that applied something to an image, on a page, is said applied with the
// time it took and Undo, in the window its page is in; a failure or a stop applied nothing, and a process in a window
// of its own says its end itself.
TEST(RunEndNotices, TheNoticeOfARunsEndIsSaidWhereThePersonIs)
{
    const ProcessRunState running = an::ui::runningState();
    const ProcessRunState succeeded = phaseOf(ProcessRunState::Phase::Succeeded);
    RunEndSubject job{
        .displayName = QStringLiteral("Image Integration"), .targetName = QStringLiteral("NGC 7000"), .ownWork = true};
    std::optional<RunEndNotice> notice = an::ui::shell::runEndNotice(running, succeeded, job, 12.0);
    ASSERT_TRUE(notice.has_value());
    EXPECT_EQ(notice->text, QStringLiteral("Image Integration finished"));
    EXPECT_EQ(notice->detail, QStringLiteral("NGC 7000"));
    EXPECT_EQ(notice->actionText, QStringLiteral("Show"));
    EXPECT_EQ(notice->action, RunEndNotice::Action::ShowTask);
    EXPECT_EQ(notice->where, RunEndNotice::Where::MainWindow);
    EXPECT_EQ(an::ui::shell::runEndNotice(running, phaseOf(ProcessRunState::Phase::Failed), job, 1.0)->text,
              QStringLiteral("Image Integration failed"));
    EXPECT_EQ(an::ui::shell::runEndNotice(running, phaseOf(ProcessRunState::Phase::Cancelled), job, 1.0)->text,
              QStringLiteral("Image Integration stopped"));
    job.shown = true;
    EXPECT_FALSE(an::ui::shell::runEndNotice(running, succeeded, job, 1.0).has_value()) << "its page says its end";
    job.shown = false;
    job.presentation = TaskPresentation::Window;
    EXPECT_FALSE(an::ui::shell::runEndNotice(running, succeeded, job, 1.0).has_value());

    RunEndSubject curves{.displayName = QStringLiteral("Curves"), .targetName = QStringLiteral("M42"), .shown = true};
    notice = an::ui::shell::runEndNotice(running, succeeded, curves, 1.25);
    ASSERT_TRUE(notice.has_value());
    EXPECT_EQ(notice->text, QStringLiteral("Curves applied"));
    EXPECT_EQ(notice->detail, QStringLiteral("1.3 s"));
    EXPECT_EQ(notice->actionText, QStringLiteral("Undo"));
    EXPECT_EQ(notice->action, RunEndNotice::Action::Undo);
    EXPECT_EQ(notice->where, RunEndNotice::Where::MainWindow);
    curves.presentation = TaskPresentation::Window;
    EXPECT_EQ(an::ui::shell::runEndNotice(running, succeeded, curves, 1.0)->where, RunEndNotice::Where::TaskWindow)
        << "a floating page's run is said in its own window";
    curves.hasPage = false;
    EXPECT_FALSE(an::ui::shell::runEndNotice(running, succeeded, curves, 1.0).has_value())
        << "a process in a window of its own";
    curves.presentation = TaskPresentation::Page;
    curves.hasPage = true;
    EXPECT_FALSE(an::ui::shell::runEndNotice(running, phaseOf(ProcessRunState::Phase::Failed), curves, 1.0));
    EXPECT_FALSE(an::ui::shell::runEndNotice(running, phaseOf(ProcessRunState::Phase::Cancelled), curves, 1.0));
    EXPECT_FALSE(an::ui::shell::runEndNotice(ProcessRunState{}, succeeded, curves, 1.0));
}

// Images that land are said once for all of them: one names itself and its workspace; several are counted, in their
// workspace when they share one.
TEST(RunEndNotices, ImagesThatLandAreSaidOnce)
{
    EXPECT_EQ(an::ui::shell::landedText({QStringLiteral("master")}, QStringLiteral("Workspace 1")),
              QStringLiteral("master opened in Workspace 1"));
    EXPECT_EQ(an::ui::shell::landedText({QStringLiteral("master"), QStringLiteral("map"), QStringLiteral("weights")},
                                        QStringLiteral("Workspace 2")),
              QStringLiteral("3 images opened in Workspace 2"));
    EXPECT_EQ(an::ui::shell::landedText({QStringLiteral("master"), QStringLiteral("map")}, QString()),
              QStringLiteral("2 images opened"));
}

// A shell's window that goes ends the core's hold in the order the core needs: the process windows stop and go while
// the stores are open, what the shell does after them runs then, the stores close only after, the work handed to the
// window goes, and the views still listed go.
TEST_F(TasksFixture, AShellWindowThatGoesEndsTheCoresHoldInOrder)
{
    ImageViewControl* const view = viewOf(QStringLiteral("going"));
    ASSERT_NE(view, nullptr);
    const QPointer<TopLevelProcessBaseControl> process(processOn(view, "Going Process"));
    ASSERT_EQ(m_core.openProcesses().snapshot().size(), 1u);
    ASSERT_NE(m_core.globalSettingsStore(), nullptr);

    bool processGoneThen = false;
    bool storesOpenThen = false;
    an::ui::shell::endShellWindow(m_core, [&]() {
        processGoneThen = process.isNull();
        storesOpenThen = m_core.globalSettingsStore() != nullptr;
    });
    EXPECT_TRUE(processGoneThen) << "what the shell does after the process windows ran before they went";
    EXPECT_TRUE(storesOpenThen) << "the stores closed before the process windows went";
    EXPECT_TRUE(process.isNull());
    EXPECT_TRUE(m_core.openProcesses().snapshot().empty());
    EXPECT_EQ(m_core.globalSettingsStore(), nullptr) << "the stores stayed open";
    EXPECT_EQ(m_core.eventTarget(), nullptr);
    // The context the core made as it was initialized is taken out of the global with it, which the application's
    // teardown holds (`ApplicationTeardown.TheWindowTakesItsContextDownAndTheSessionShutsDownCleanly`): this suite's
    // core is never initialized.
    EXPECT_TRUE(m_core.viewService().getListOfViewControls().empty()) << "a view is still listed";
}

namespace
{

/// A process window that records, in order, its stop, what it keeps as the application ends and its going.
class KeepingProcess final : public ImageProcessControl
{
public:
    KeepingProcess(ImageViewControl* view, std::vector<std::string>& calls)
        : ImageProcessControl(view, "Keeping Process"), m_calls(calls)
    {
        setAttribute(Qt::WA_DeleteOnClose, false);
    }

    ~KeepingProcess() override
    {
        m_calls.emplace_back("deleted");
    }

    KeepingProcess(const KeepingProcess&) = delete;
    KeepingProcess& operator=(const KeepingProcess&) = delete;

    void keepStateAtExit() override
    {
        m_calls.emplace_back(windowStopToken().stop_requested() ? "kept after its stop" : "kept before its stop");
    }

protected:
    void onStopWorkInFlight() override
    {
        m_calls.emplace_back("stopped");
        ImageProcessControl::onStopWorkInFlight();
    }

private:
    std::vector<std::string>& m_calls;
};

} // namespace

// The application ending deletes its process windows without closing them, so each is asked to keep what it would keep
// at its close - a session saved last - once its work has stopped and before it goes.
TEST_F(TasksFixture, TheApplicationEndingHasEachProcessWindowKeepWhatItHolds)
{
    ImageViewControl* const view = viewOf(QStringLiteral("kept"));
    ASSERT_NE(view, nullptr);
    std::vector<std::string> calls;
    const QPointer<TopLevelProcessBaseControl> process(new KeepingProcess(view, calls));
    m_processes.emplace_back(process);

    an::ui::shell::endShellWindow(m_core, {});
    EXPECT_TRUE(process.isNull());
    EXPECT_EQ(calls, (std::vector<std::string>{"stopped", "kept after its stop", "deleted"}));
}

// The application's close takes its views as they are once its question is answered: a view closed while the question
// was up is not touched, and one made meanwhile is closed with the others.
TEST_F(TasksFixture, ACloseTakesTheViewsAsTheyAreOnceItsQuestionIsAnswered)
{
    ImageViewControl* const kept = viewOf(QStringLiteral("kept"));
    const QPointer<ImageViewControl> gone(viewOf(QStringLiteral("gone")));
    ASSERT_NE(kept, nullptr);
    ASSERT_FALSE(gone.isNull());
    ASSERT_EQ(m_core.viewService().getListOfViewControls().size(), 2u);

    QMainWindow window;
    QPointer<ImageViewControl> made;
    int questions = 0;
    an::ui::AppLifecycleCoordinator::Dependencies dependencies;
    dependencies.mainWindow = &window;
    dependencies.imageViewControlManager = &m_core.viewService().manager();
    // A process open, so the close asks.
    dependencies.getNumOfOpenProcesses = []() { return static_cast<std::size_t>(1); };
    dependencies.messageBoxYesNo = [&](QWidget*, const QString&, const QString&, bool, int* ret) {
        ++questions;
        // While the question is up a view is closed, as a person closes its tab, and another lands.
        QWidget* const dock = gone->getDockWidget();
        gone->deepClose();
        delete gone.data();
        delete dock;
        made = viewOf(QStringLiteral("made"));
        *ret = QMessageBox::Yes;
    };
    const an::ui::AppLifecycleCoordinator coordinator(dependencies);
    ASSERT_TRUE(coordinator.prepareForClose());
    EXPECT_EQ(questions, 1);
    ASSERT_FALSE(made.isNull());
    EXPECT_TRUE(m_core.viewService().getListOfViewControls().empty())
        << "a view made while the question was up was left open";
}

// The coordinators a shell's window composes are made over the core with what the window lends them: each of the six,
// the theme put in force through the window's hook, none of the window's state left unlent.
TEST_F(TasksFixture, TheShellsCoordinatorsAreMadeOverTheCoreWithTheWindowsParts)
{
    QMainWindow window;
    QMenu recent;
    bool darkMode = false;
    bool terminating = false;
    int batchThreads = 0;
    int previewThreads = 0;
    QToolButton* lockButton = nullptr;
    KDDockWidgets::QtWidgets::MainWindow* dockArea = nullptr;
    QStringList themes;
    an::ui::shell::ShellWindowParts parts;
    parts.window = &window;
    parts.darkMode = &darkMode;
    parts.terminating = &terminating;
    parts.batchThreads = &batchThreads;
    parts.previewThreads = &previewThreads;
    parts.recentFilesMenu = &recent;
    parts.lockButton = &lockButton;
    parts.dockArea = &dockArea;
    parts.applyTheme = [&themes](const QString& themeId) { themes.append(themeId); };
    {
        an::ui::shell::ShellCoordinators made = an::ui::shell::makeShellCoordinators(m_core, std::move(parts));
        EXPECT_TRUE(made.theme != nullptr);
        EXPECT_TRUE(made.files != nullptr);
        EXPECT_TRUE(made.imageOperations != nullptr);
        EXPECT_TRUE(made.maskOverlay != nullptr);
        EXPECT_TRUE(made.dialogs != nullptr);
        EXPECT_TRUE(made.lifecycle != nullptr);
        an::ui::shell::ShellCoordinators moved = std::move(made);
        EXPECT_TRUE(moved.lifecycle != nullptr);
        EXPECT_TRUE(made.lifecycle == nullptr);
    }
    EXPECT_TRUE(themes.isEmpty()) << "a theme was put in force as the coordinators were made";
}

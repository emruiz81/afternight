// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// An extension's process the application draws is a task like a built-in process's: a preview page, or a mirror page
/// for one that does not preview, its header naming it with the quiet "extension" tag, its column the panel of its
/// parameters, floated to a window of its own and attached again like any other. While its host starts its body says
/// so; a host that failed leaves the task failed, its banner offering Restart and Close.

#include "Test_ShellObservatory/ObservatoryWindowCase.h"

#include "app/ExtensionCommon.h"
#include "app/ExtensionEnvironmentManager.h"
#include "app/ExtensionHostManager.h"
#include "app/ExtensionHostedSession.h"
#include "app/ExtensionViewRequests.h"
#include "app/ExtensionManager.h"
#include "app/ProcessRegistry.h"
#include "components/AnInfoBanner.h"
#include "components/AnTaskHeader.h"
#include "controls/ExtensionHostedProcess.h"
#include "controls/ProcessLaunchScope.h"
#include "controls/ProcessPageLayout.h"
#include "pages/TaskPage.h"
#include "services/ProcessLaunchService.h"
#include "session/ImageDocument.h"
#include "tasks/TaskModel.h"
#include "tasks/TaskPresenter.h"
#include "tasks/TaskWindow.h"

#include <QCborArray>
#include <QCborMap>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSlider>
#include <QStringList>

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace an::tests::observatory
{

namespace
{

using an::ui::extensions::ExtensionHostedProcess;
using an::ui::shell::Task;
using an::ui::shell::TaskPresentation;

/// Lets the window settle: posted work delivered, the deletions done, the layouts applied.
void settle()
{
    for (int round = 0; round < 3; ++round)
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

/// The parameter list an extension states for its window: one float.
[[nodiscard]] QJsonArray strengthOnly()
{
    return QCborArray{QCborMap{{QStringLiteral("id"), QStringLiteral("strength")},
                               {QStringLiteral("type"), QStringLiteral("float")},
                               {QStringLiteral("label"), QStringLiteral("Strength")},
                               {QStringLiteral("default"), 0.5},
                               {QStringLiteral("min"), 0.0},
                               {QStringLiteral("max"), 1.0}}}
        .toJsonArray();
}

/// Writes a text file whole, its folders made.
void writeWhole(const std::filesystem::path& path, const std::string& text)
{
    std::error_code made;
    std::filesystem::create_directories(path.parent_path(), made);
    QFile file(QString::fromStdString(path.string()));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate)) << path.string();
    ASSERT_EQ(file.write(text.data(), static_cast<qint64>(text.size())), static_cast<qint64>(text.size()));
}

/// The names of a folder's entries; none when it does not exist.
[[nodiscard]] std::vector<std::string> entriesOf(const std::filesystem::path& folder)
{
    std::vector<std::string> names;
    std::error_code listed;
    for (const auto& entry : std::filesystem::directory_iterator(folder, listed))
    {
        names.push_back(entry.path().filename().string());
    }
    return names;
}

class HostedTasks : public ObservatoryWindowCase
{
protected:
    [[nodiscard]] static an::ui::observatory::TaskPresenter& tasks()
    {
        an::ui::observatory::TaskPresenter* presenter = window().taskPresenter();
        EXPECT_NE(presenter, nullptr);
        return *presenter;
    }

    /// Opens an extension's process over a view, as the launch coordinator makes one for a session whose panel the
    /// application draws: under its descriptor, the parameters kept from an earlier start drawn at once.
    static ExtensionHostedProcess* openHosted(ImageViewControl* target, const bool previews)
    {
        an::ui::process_registry::ProcessDescriptor descriptor;
        descriptor.id = "tests.hosted.extension";
        descriptor.display_name = "Hosted Demo";
        descriptor.process_name = "Hosted Demo";
        descriptor.category = "filters";
        descriptor.action_object_name = "actionNoSuchHostedExtension";
        descriptor.is_extension_process = true;
        descriptor.extension_id = "tests.hosted";
        // As the launch coordinator states it: where the process is shown is its manifest's.
        descriptor.surface = previews ? an::ui::ProcessSurface::PreviewPage : an::ui::ProcessSurface::MirrorPage;
        ExtensionHostedProcess::Setup setup;
        setup.displayName = "Hosted Demo";
        setup.previews = previews;
        setup.keptParams = strengthOnly();
        ExtensionHostedProcess* process = nullptr;
        {
            const an::ui::ProcessLaunchScope launch(descriptor);
            process = new ExtensionHostedProcess(target, std::move(setup));
        }
        process->show();
        settle();
        return process;
    }
};

TEST_F(HostedTasks, AHostedExtensionIsATaskPageWithItsTag)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-target"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, true);
    ASSERT_NE(process, nullptr);

    ASSERT_TRUE(process->isPresentedAsPage());
    const Task* task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->presentation, TaskPresentation::Page);
    EXPECT_EQ(task->surface, an::ui::ProcessSurface::PreviewPage);
    EXPECT_EQ(task->descriptorId, "tests.hosted.extension");
    EXPECT_EQ(task->target.data(), view);
    an::ui::observatory::TaskPage* const page = window().taskPage(task->id);
    ASSERT_NE(page, nullptr);
    EXPECT_EQ(page->header()->processName(), QStringLiteral("Hosted Demo"));

    // The column's header carries the quiet tag, and the body the panel drawn from the extension's parameters.
    const an::ui::ProcessPageLayout* const layout = process->pageLayout();
    ASSERT_NE(layout, nullptr);
    EXPECT_EQ(layout->tag(), QStringLiteral("extension"));
    EXPECT_EQ(layout->tagToolTip(), QStringLiteral("Runs in its own process"));
    ASSERT_NE(layout->canvas(), nullptr);
    auto* slider = process->findChild<QSlider*>(QStringLiteral("anNativeParamDoubleSlider"));
    ASSERT_NE(slider, nullptr);
    EXPECT_TRUE(layout->bodyContent()->isAncestorOf(slider));
    EXPECT_NE(layout->footerButton(QDialogButtonBox::Apply), nullptr);
    EXPECT_NE(layout->footerButton(QDialogButtonBox::Reset), nullptr);

    process->close();
    settle();
    EXPECT_TRUE(process.isNull());
}

TEST_F(HostedTasks, AnExtensionWithNoPreviewIsAMirrorPage)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-mirror"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, false);
    ASSERT_NE(process, nullptr);

    ASSERT_TRUE(process->isPresentedAsPage());
    const Task* task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->surface, an::ui::ProcessSurface::MirrorPage);
    const an::ui::ProcessPageLayout* const layout = process->pageLayout();
    ASSERT_NE(layout, nullptr);
    EXPECT_FALSE(layout->toggles()->isVisibleTo(layout->column())) << "a mirror page has no toggles";
    // The target's own view is never taken into the page: the canvas shows a view of its image.
    EXPECT_FALSE(layout->page()->isAncestorOf(view));
    EXPECT_NE(process->interactionView(), view);

    process->close();
    settle();
}

TEST_F(HostedTasks, AHostedTaskFloatsAndAttachesLikeAnyOther)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-floating"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, true);
    ASSERT_NE(process, nullptr);
    const Task* task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    const an::ui::shell::TaskId id = task->id;

    ASSERT_TRUE(window().floatTask(id));
    settle();
    task = tasks().model().task(id);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->presentation, TaskPresentation::Window);
    ASSERT_NE(window().taskWindow(id), nullptr) << "its page floats whole in a window of its own";
    EXPECT_TRUE(process->hasPageLayout());

    ASSERT_TRUE(window().attachTask(id));
    settle();
    task = tasks().model().task(id);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->presentation, TaskPresentation::Page);
    EXPECT_TRUE(process->isPresentedAsPage());

    process->close();
    settle();
}

// An extension that hides its process window puts its task away: its page leaves the centre for the place shown before,
// or the window it floats in is minimized, and the task stays in the rail, shown again from there. One that closes its
// process window ends its session as one closed should, and its task closes.
TEST_F(HostedTasks, AnExtensionHidingItsWindowPutsItsTaskAwayAndClosingItClosesIt)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-hidden"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, true);
    ASSERT_NE(process, nullptr);
    const Task* task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    const an::ui::shell::TaskId id = task->id;
    ASSERT_TRUE(tasks().show(id));
    settle();
    ASSERT_TRUE(window().isTaskPageShown());
    ASSERT_EQ(window().shownTask(), id);

    an::ui::extensions::ExtensionHostManager manager;
    an::ui::extensions::ExtensionSessionController controller;
    controller.running_session.prepared_session.session_id = "observatory-hosted-hide";
    controller.running_session.hosted_panel = true;
    process->hostedSession()->bind(manager, controller);
    const auto hide = [&]() {
        an::ui::extensions::PanelHideMessage hidden;
        hidden.session_id = "observatory-hosted-hide";
        controller.running_session.panel_inbox.push_back(an::ui::extensions::toProtocolMessage(hidden));
        process->hostedSession()->route();
        settle();
    };

    // Its page leaves the centre; the task stays, and the rail shows it again.
    hide();
    EXPECT_FALSE(window().isTaskPageShown());
    ASSERT_FALSE(process.isNull());
    ASSERT_NE(tasks().model().task(id), nullptr) << "the task stays";
    ASSERT_TRUE(tasks().show(id));
    settle();
    EXPECT_TRUE(window().isTaskPageShown());
    EXPECT_EQ(window().shownTask(), id);

    // Floating, its window is minimized, and showing the task brings it back.
    ASSERT_TRUE(window().floatTask(id));
    settle();
    an::ui::observatory::TaskWindow* const floating = window().taskWindow(id);
    ASSERT_NE(floating, nullptr);
    ASSERT_NE(floating->window(), nullptr);
    hide();
    EXPECT_TRUE(floating->window()->isMinimized());
    ASSERT_NE(tasks().model().task(id), nullptr);
    ASSERT_TRUE(tasks().show(id));
    settle();
    EXPECT_FALSE(floating->window()->isMinimized());
    ASSERT_TRUE(window().attachTask(id));
    settle();

    // Closing its window ends its session, not failed, and the task closes.
    process->hostedSession()->unbind(
        an::ui::extensions::ExtensionSessionEnd{.sessionId = "observatory-hosted-hide", .failed = false, .reason = {}});
    settle();
    EXPECT_TRUE(process.isNull());
    EXPECT_EQ(tasks().model().task(id), nullptr);
}

TEST_F(HostedTasks, AHostThatFailedLeavesItsTaskFailedWithRestartAndClose)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-failing"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, true);
    ASSERT_NE(process, nullptr);
    const an::ui::ProcessPageLayout* const layout = process->pageLayout();
    ASSERT_NE(layout, nullptr);

    // Its host starts: the body says so over the parameters kept, which wait disabled.
    EXPECT_TRUE(process->isStarting());
    auto* const row = process->findChild<QWidget*>(QStringLiteral("hostedStartingRow"));
    ASSERT_NE(row, nullptr);
    EXPECT_TRUE(layout->bodyContent()->isAncestorOf(row));
    EXPECT_TRUE(row->isVisibleTo(layout->column()));
    auto* const slider = process->findChild<QSlider*>(QStringLiteral("anNativeParamDoubleSlider"));
    ASSERT_NE(slider, nullptr);
    EXPECT_FALSE(slider->isEnabled());

    int restarts = 0;
    ExtensionHostedProcess::Hooks hooks;
    hooks.restartSession = [&restarts](std::string* /*error*/) {
        ++restarts;
        return true;
    };
    process->setHooks(std::move(hooks));
    an::ui::extensions::ExtensionHostManager manager;
    an::ui::extensions::ExtensionSessionController controller;
    controller.running_session.prepared_session.session_id = "observatory-hosted";
    process->hostedSession()->bind(manager, controller);
    process->hostedSession()->unbind(an::ui::extensions::ExtensionSessionEnd{
        .sessionId = "observatory-hosted", .failed = true, .reason = QStringLiteral("The host ended unexpectedly.")});
    settle();

    // The task stays, failed with why; the banner says so with Restart and Close; the controls stay disabled.
    const Task* task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->run.phase, an::ui::ProcessRunState::Phase::Failed);
    EXPECT_TRUE(layout->message().contains(QStringLiteral("stopped responding"))) << layout->message().toStdString();
    EXPECT_EQ(layout->messageActions(), (QStringList{QStringLiteral("Restart"), QStringLiteral("Close")}));
    EXPECT_FALSE(row->isVisibleTo(layout->column()));
    EXPECT_FALSE(slider->isEnabled());
    QPushButton* restart = nullptr;
    for (QPushButton* button : layout->banner()->findChildren<QPushButton*>(QStringLiteral("anMessageAction")))
    {
        if (button->text() == QStringLiteral("Restart"))
        {
            restart = button;
        }
    }
    ASSERT_NE(restart, nullptr);
    EXPECT_TRUE(restart->isVisibleTo(layout->column()));

    // Restart starts it again: the failure goes and the body says the host starts.
    restart->click();
    settle();
    EXPECT_EQ(restarts, 1);
    EXPECT_TRUE(process->isStarting());
    EXPECT_TRUE(layout->messageActions().isEmpty());
    task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    EXPECT_NE(task->run.phase, an::ui::ProcessRunState::Phase::Failed);

    process->close();
    settle();
}

} // namespace

namespace
{

/// An extension's process the application draws, asking things of its view.
class HostedProcess : public HostedTasks
{
};

// For an extension drawn in a page, a display it asks for moves the page's canvas, as the page's looking actions do,
// and leaves the target's own view as it was; the shapes it draws and the selection area it marks lie on the canvas
// too, and the history is the target's.
} // namespace

TEST_F(HostedProcess, DisplayRequestMovesTheCanvas)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-display"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, false);
    ASSERT_NE(process, nullptr);
    const an::ui::ProcessPageLayout* const layout = process->pageLayout();
    ASSERT_NE(layout, nullptr);
    ImageViewControl* const canvas = layout->previewView();
    ASSERT_NE(canvas, nullptr);
    ASSERT_NE(canvas, view) << "a mirror page's canvas is a view of the target's image";

    an::ui::extensions::ExtensionSessionController session;
    session.running_session.prepared_session.session_id = "hosted-display-session";
    session.running_session.state = an::ui::extensions::ExtensionHostSessionState::Active;
    session.target_control = view;
    session.hosted_process = process.data();
    EXPECT_EQ(session.requestView(), canvas);

    const float targetZoom = view->getCurrentZoom();
    an::ui::extensions::ViewDisplayMessage display;
    display.zoom_percent = 300.0;
    QCborMap answer;
    std::string reason;
    ASSERT_TRUE(an::ui::extensions::answerViewRequest(session, display, &answer, &reason)) << reason;
    settle();
    EXPECT_NEAR(canvas->getCurrentZoom(), 300.0, 0.01) << "the display did not move the canvas";
    EXPECT_NEAR(view->getCurrentZoom(), targetZoom, 0.01) << "the display moved the target's own view";
    EXPECT_NEAR(answer.value(QStringLiteral("zoom")).toDouble(), 300.0, 0.01);

    an::ui::extensions::ViewOverlayMessage overlay;
    an::ui::extensions::ViewOverlayShape line;
    line.points = {{1.0, 1.0}, {5.0, 5.0}};
    overlay.add = {line};
    ASSERT_TRUE(an::ui::extensions::answerViewRequest(session, overlay, &answer, &reason)) << reason;
    EXPECT_NE(canvas->ownedShapes("hosted-display-session"), nullptr) << "the shapes are not on the canvas";
    EXPECT_EQ(view->ownedShapes("hosted-display-session"), nullptr);

    session.releaseViewRequests();
    EXPECT_EQ(canvas->ownedShapes("hosted-display-session"), nullptr);
    session.hosted_process.clear();
    process->close();
    settle();
}

// The selection area an extension drawn in a page marks lies on the page's canvas, where the person looks and where the
// page's own shapes and a mirror page's own crop are: marked on the target, behind the page, it was the one mark the
// person could not see until going back to the image. Its rectangle is in the target's pixels still, since the canvas
// is a view of the target's image; the target's own view is left as it was.
TEST_F(HostedProcess, ASelectionAreaIsMarkedOnTheCanvas)
{
    ImageViewControl* const view = openView(QStringLiteral("hosted-selection"));
    ASSERT_NE(view, nullptr);
    QPointer<ExtensionHostedProcess> process = openHosted(view, false);
    ASSERT_NE(process, nullptr);
    const an::ui::ProcessPageLayout* const layout = process->pageLayout();
    ASSERT_NE(layout, nullptr);
    ImageViewControl* const canvas = layout->previewView();
    ASSERT_NE(canvas, nullptr);
    ASSERT_NE(canvas, view);

    an::ui::extensions::ExtensionSessionController session;
    session.running_session.prepared_session.session_id = "hosted-selection-session";
    session.running_session.state = an::ui::extensions::ExtensionHostSessionState::Active;
    session.target_control = view;
    session.hosted_process = process.data();

    // A rectangle inside the image, a quarter in from its corner and half its size.
    const std::optional<an::ImageDescriptor> image = view->imageDescriptor();
    ASSERT_TRUE(image.has_value());
    const int width = static_cast<int>(image->extent().width());
    const int height = static_cast<int>(image->extent().height());
    const QRect marked(width / 4, height / 4, (std::max)(1, width / 2), (std::max)(1, height / 2));
    an::ui::extensions::ViewSelectionMessage selection;
    selection.enabled = true;
    selection.rect = an::ui::extensions::ViewSelectionRect{marked.x(), marked.y(), marked.width(), marked.height()};
    QCborMap answer;
    std::string reason;
    ASSERT_TRUE(an::ui::extensions::answerViewRequest(session, selection, &answer, &reason)) << reason;
    settle();
    ASSERT_NE(canvas->getViewWidget(), nullptr);
    EXPECT_TRUE(canvas->getViewWidget()->isSelectionAreaEnabled()) << "the area is not on the canvas";
    EXPECT_EQ(canvas->getViewWidget()->getCurrentSelectionArea(), marked);
    EXPECT_FALSE(view->getViewWidget()->isSelectionAreaEnabled())
        << "the area was marked on the target behind the page";
    EXPECT_TRUE(session.view_requests.holdsSelectionArea());

    session.releaseViewRequests();
    EXPECT_FALSE(canvas->getViewWidget()->isSelectionAreaEnabled()) << "the session's area stayed when it ended";
    session.hosted_process.clear();
    process->close();
    settle();
}

// An installed extension is launched through the shell into its own host: a package in the person's extensions folder
// is discovered at the start and registered, launched as the menus launch it - its environment prepared on its first
// start - it is a task page of the window over the active image, its host a process of its own, and its Apply runs the
// extension's own code in that host and lands as one step of the image's history.
TEST(ExtensionThroughTheShell, AnInstalledExtensionIsLaunchedIntoItsHostAndApplies)
{
    const std::filesystem::path appDir(QCoreApplication::applicationDirPath().toStdString());
    AN_APP_REQUIRE_FULL_EXTENSION_HOST(an::ui::extensions::bundled_extension_host_executable_for_app_dir(appDir));
    const std::string id = "afternight.tests.shell_invert";
    const std::filesystem::path package = an::ui::extensions::user_extensions_root() / "shell_invert";
    const std::filesystem::path environments = an::ui::extensions::user_extension_environments_root();
    const std::vector<std::string> environmentsBefore = entriesOf(environments);
    writeWhole(package / "extension.json", R"json({
  "id": "afternight.tests.shell_invert",
  "name": "Shell Invert",
  "version": "1.0.0",
  "summary": "Inverts the image, launched through the shell.",
  "description": "A package of the Observatory suite's, discovered as an installed one.",
  "author": "AfterNight Tests",
  "license": "GPL-3.0-or-later",
  "publisher_id": "afternight.tests",
  "type": "python",
  "entry_point": "shell_invert",
  "process_class": "ShellInvertExtension",
  "category": "filters",
  "launch_mode": "single_image",
  "sdk_backend": "runtime",
  "package_format_version": 1,
  "protocol_version": 1,
  "sdk_version": 1
})json");
    writeWhole(package / "shell_invert.py",
               "import afternight\n"
               "from afternight import ui\n"
               "\n"
               "\n"
               "class ShellInvertExtension(ui.ProcessWindow):\n"
               "    def get_params(self):\n"
               "        return [{\"id\": \"note\", \"type\": \"info\", \"text\": \"Inverts.\"}]\n"
               "\n"
               "    def execute(self, target, src_image, dst_image, params, progress,\n"
               "                masks=None, weights=None, output_masks=None):\n"
               "        progress.set_text(\"Inverting\")\n"
               "        afternight.core.apply_linear_transform(src_image, dst_image, -1.0, 1.0)\n");
    // The package and what its start prepared are gone however the case ends: every later start would discover them.
    const auto removed = qScopeGuard([package, environments, environmentsBefore]() {
        std::error_code ignored;
        std::filesystem::remove_all(package, ignored);
        for (const std::string& name : entriesOf(environments))
        {
            if (std::find(environmentsBefore.begin(), environmentsBefore.end(), name) == environmentsBefore.end())
            {
                std::filesystem::remove_all(environments / name, ignored);
            }
        }
    });

    std::unique_ptr<RunningObservatory> running = startObservatory();
    ASSERT_NE(running, nullptr);
    an::ui::observatory::ObservatoryWindow* const window = running->shell->window();
    const auto& registry = an::ui::process_registry::ProcessRegistry::instance();
    ASSERT_TRUE(an::tests::app::processEventsUntil([&registry, &id]() { return registry.find(id) != nullptr; }, 60000))
        << "the installed package was not registered at the start";

    std::optional<an::ui::ImageDocument> document =
        an::tests::app::filledDocument(running->session->engineSession(), QStringLiteral("inverted"), 0.25f);
    ASSERT_TRUE(document.has_value());
    ImageViewControl* const view = running->core->viewService().userViews().createNewImageViewControlFromImage(
        nullptr, std::move(*document), nullptr, "inverted");
    ASSERT_NE(view, nullptr);
    running->core->viewService().setActiveImageViewControl(view);
    settle();

    // Nothing is asked of the person between the launch and the Apply: a question shown is read, refused and named.
    auto asked = std::make_shared<QStringList>();
    const std::shared_ptr<an::tests::app::WindowPoll> questions = an::tests::app::answerWhenShown(
        [asked](QWidget* widget) {
            auto* const dialog = qobject_cast<QDialog*>(widget);
            if (dialog == nullptr || !dialog->isVisible())
            {
                return false;
            }
            QString text;
            if (auto* const box = qobject_cast<QMessageBox*>(dialog))
            {
                text = box->text();
            }
            asked->append(dialog->metaObject()->className() + QStringLiteral(": ") + dialog->windowTitle() +
                          QStringLiteral(" - ") + text);
            dialog->reject();
            return true;
        },
        true);
    ASSERT_TRUE(running->core->processLaunch().launch(id)) << "the shell refused to launch the extension";
    an::ui::observatory::TaskPresenter* const presenter = window->taskPresenter();
    ASSERT_NE(presenter, nullptr);
    QPointer<TopLevelProcessBaseControl> process;
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            for (const Task& task : presenter->model().tasks())
            {
                if (task.descriptorId == id && !task.process.isNull())
                {
                    process = task.process;
                }
            }
            return !process.isNull();
        },
        120000))
        << "the launch made no task of the window";
    const Task* const task = presenter->model().taskFor(process.data());
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->target.data(), view) << "the task is not over the active image";
    ASSERT_NE(window->taskPage(task->id), nullptr) << "the extension is not a page of the window";
    ASSERT_NE(process->pageLayout(), nullptr);
    EXPECT_EQ(process->pageLayout()->tag(), QStringLiteral("extension"));

    // The page's own Apply: a page that previews offers Apply, one that does not offers its OK under the same name.
    QAbstractButton* apply = nullptr;
    const auto offered = [&process]() -> QAbstractButton* {
        if (process.isNull() || process->pageLayout() == nullptr)
        {
            return nullptr;
        }
        QAbstractButton* const button = process->pageLayout()->footerButton(QDialogButtonBox::Apply);
        return button != nullptr ? button : process->pageLayout()->footerButton(QDialogButtonBox::Ok);
    };
    const auto hostSays = [&process, asked, presenter, &id]() {
        const auto* const hosted = dynamic_cast<const an::ui::extensions::ExtensionHostedProcess*>(process.data());
        if (hosted == nullptr)
        {
            std::string seen;
            for (const Task& each : presenter->model().tasks())
            {
                seen += each.descriptorId + "=" +
                        (each.process.isNull() ? std::string("gone") : each.process->metaObject()->className()) + " ";
            }
            return "the process is no hosted one (" +
                   (process.isNull() ? std::string("gone") : std::string(process->metaObject()->className())) +
                   "); tasks " + seen + "; asked " + asked->join(QStringLiteral(" | ")).toStdString() + "; run " +
                   (process.isNull() ? std::string() : process->runState().text.toStdString()) + "; id " + id;
        }
        return "ready " + std::to_string(hosted->hostReady()) + ", failed " + std::to_string(hosted->hostFailed()) +
               ", starting " + std::to_string(hosted->isStarting()) + ": " +
               hosted->startingText().join(QStringLiteral(" / ")).toStdString() + "; asked " +
               asked->join(QStringLiteral(" | ")).toStdString() + "; run " + process->runState().text.toStdString();
    };
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            apply = offered();
            return apply != nullptr && apply->isEnabled();
        },
        90000))
        << "the page never offered Apply: " << hostSays();
    apply->click();
    EXPECT_TRUE(an::tests::app::processEventsUntil([view]() { return view->viewHistory()->hasUndo(); }, 60000))
        << "the extension's Apply is not a step of the image's history";
    EXPECT_NEAR(an::tests::app::viewSample(*view), 0.75, 1e-4) << "the image is not the extension's answer";
    EXPECT_TRUE(asked->isEmpty()) << "the launch asked: " << asked->join(QStringLiteral(" | ")).toStdString();
    questions->ended = true;

    if (!process.isNull())
    {
        process->close();
    }
    settle();
    running->core->viewService().removeViewControl(view, true);
    settle();
    window->close();
    const an::Status shut = stopObservatory(std::move(running));
    EXPECT_TRUE(shut.ok()) << shut.message();
}

} // namespace an::tests::observatory

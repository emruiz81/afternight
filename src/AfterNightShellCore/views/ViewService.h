// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The application's views: the list of them, the view an action acts on, how a new one is made, and what the shell is
/// told of each.

#include "AfterNightShellCoreExport.h"

#include "controls/IAppContext.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class ImageViewControl;
class ImageViewControlManager;
class QContextMenuEvent;
class QRecursiveMutex;
class QWidget;

namespace an::ui::shell
{

class ApplicationCore;

/// The views the application holds, which it answers as the view factory, the view registry and the view control
/// manager of the application context; the shell is told of each through its `IViewHost` and shows the active view's
/// state through its `IStatusDisplay`.
///
/// **Who asked for a view.** A view made through the service as `IViewFactory` is a process's, a run's or an
/// extension's (`ViewOrigin::Process`): the shell keeps its place on screen. A view made through `userViews()` - the
/// factory the file workflows and the actions are handed - is the person's (`ViewOrigin::User`): the shell is asked to
/// show its views right after it is told of the view. A view the shell is told of outside a factory's call is a
/// process's.
///
/// **What an action acts on.** `subjectView()` is the image the image actions act on and `lookingView()` the view the
/// looking actions act on: both the active view, unless a shell showing a task named the task's target and canvas.
///
/// Used on the GUI thread; the list is changed under a lock, which a reader on another thread takes.
class AFTERNIGHTSHELLCORE_API ViewService final : public an::ui::IViewFactory,
                                                  public an::ui::IViewControlManager,
                                                  public an::ui::IViewRegistry
{
public:
    /// What a shell's window does around a view beyond what the shell contract asks: the views' list as the window
    /// shows it, what it shows of a view that changed, and the view's context menu. The state of the actions and the
    /// extension sessions follow the views through the core's own units.
    struct Hooks
    {
        /// The window's list of the views is made again from the service's.
        std::function<void()> refreshViewList;
        std::function<void(const ImageViewControl*)> viewUpdated;
        std::function<void(ImageViewControl*, QContextMenuEvent*)> contextMenu;
        /// Whether the application is closing: a view closed then is not logged.
        std::function<bool()> isTerminating;
    };

    explicit ViewService(ApplicationCore& core);
    ~ViewService() override;

    ViewService(const ViewService&) = delete;
    ViewService& operator=(const ViewService&) = delete;
    ViewService(ViewService&&) = delete;
    ViewService& operator=(ViewService&&) = delete;

    /// Replaces the hooks; an empty one does nothing.
    void setHooks(Hooks hooks);

    /// The list of views.
    [[nodiscard]] ImageViewControlManager& manager() noexcept;

    /// The lock the list is changed under, which a reader of another thread takes.
    [[nodiscard]] QRecursiveMutex& managerLock() noexcept;

    /// The factory of the views the person asks for: the file workflows' and the actions'.
    [[nodiscard]] an::ui::IViewFactory& userViews() noexcept;

    /// Makes the active view the one named; a name no view has changes nothing.
    void setActiveViewByName(const std::string& name);

    void updateActiveImageActions();
    void updateActiveImageHistory();
    void refreshViewList();

    // ---- What an action acts on

    /// The view the image actions act on.
    [[nodiscard]] ImageViewControl* subjectView();

    /// The view the looking actions act on.
    [[nodiscard]] ImageViewControl* lookingView();

    /// Names the target and the canvas of the task a shell shows; both stay the subject and the looking view until the
    /// shell clears them, or one of them goes. A task with no single target names none: the image actions act on no
    /// view while it is shown, and the looking actions on its canvas alone.
    ///
    /// @param cameFrom the view that was active when the task's page was shown, when it is not the target; null
    ///        otherwise. Showing the page makes the target the active view, so this is the view active beside it
    ///        (`getActiveViewBeside`) for as long as the target stays the active one.
    void setTaskSubject(ImageViewControl* target, ImageViewControl* canvas, ImageViewControl* cameFrom = nullptr);

    /// The subject and the looking view are the active view again.
    void clearTaskSubject();

    /// Whether a shell names a task's target and canvas, and one of them is still there. No task counts while a view's
    /// own menu is open (`setMenuSubject`): what a task's page withdraws for its target is offered for that view.
    [[nodiscard]] bool hasTaskSubject() const;

    /// Names the view a menu of its own acts on while the menu is open - its tab's menu, its context menu, its
    /// toolbar's More: the image and the looking actions act on that view whatever task's page is shown, and the
    /// actions' states follow. The catalogue's actions act on one subject, so without this a menu opened on an image in
    /// a window of its own, while a task's page was shown, renamed, duplicated and rotated the task's target. A task's
    /// own canvas and target stay the task's, and so does a view that is no listed image - a preview.
    ///
    /// @return what `endMenuSubject` is handed.
    std::uint64_t setMenuSubject(ImageViewControl* view);

    /// Gives the subject back once the menu has closed. A menu triggers the entry chosen after it has hidden, so the
    /// subject is given back later on the GUI thread, after that entry has run; a menu opened since keeps its own.
    void endMenuSubject(std::uint64_t token);

    // ---- IViewFactory: a process's views
    [[nodiscard]] ImageViewControl*
    createNewImageViewControlFromImage(ImageViewControl* customViewControl, an::ui::ImageDocument&& document,
                                       QWidget* parent, const std::string& historyDesc, ViewControlMode mode,
                                       ImageViewControl* neighbour, bool keepFocusedNeighbour,
                                       bool pendingChanges) override;
    [[nodiscard]] ImageViewControl*
    createNewImageViewControlFromSequence(ImageViewControl* customViewControl, an::ui::ImageDocument&& document,
                                          QWidget* parent, bool autoDebayer, const std::string& historyDesc,
                                          ViewControlMode mode, ImageViewControl* neighbour, bool keepFocusedNeighbour,
                                          bool pendingChanges) override;

    // ---- IViewRegistry
    [[nodiscard]] ImageViewControl* getActiveImageViewControl() override;
    void setActiveImageViewControl(ImageViewControl* view) override;
    /// `subjectView()`, as the handlers of the image actions reach it through the context.
    [[nodiscard]] ImageViewControl* getActionSubjectView() override;
    /// The active view when it is not `view`; else, for the target of the task shown, the view the person came to its
    /// page from.
    [[nodiscard]] ImageViewControl* getActiveViewBeside(const ImageViewControl* view) override;

    // ---- IViewControlManager
    void addViewControl(ImageViewControl* view) override;
    void removeViewControl(ImageViewControl* view, bool deleteObject) override;
    void renameViewControl(ImageViewControl* view) override;
    void maximizeViewControl(ImageViewControl* ctrl) override;
    void restoreViewControl(ImageViewControl* ctrl) override;
    void notifyViewControlUpdated(const ImageViewControl* ctrl) override;
    void createContextMenuForViewControl(ImageViewControl* view, QContextMenuEvent* event) override;
    [[nodiscard]] bool supportsDockWidgets() const override;
    [[nodiscard]] ImageViewControl* getViewControlByName(const std::string& name) override;
    [[nodiscard]] std::vector<ImageViewControl*> getListOfViewControls() override;
    [[nodiscard]] std::string createViewControlUniqueName(const std::string& name) override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace an::ui::shell

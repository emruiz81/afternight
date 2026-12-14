// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightControlsExport.h"
#include "controls/ProcessPresentation.h"

#include <QString>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

class ImageViewControl;

namespace an::ui
{
class IViewAttachment;
} // namespace an::ui

namespace an::ui::process_registry
{

enum class ProcessLaunchMode
{
    SingleImage,
    TopLevel,
    NonInteractive
};

enum class ProcessAvailability
{
    Available,
    Unavailable,
    Bootstrapping,
    InstallNeeded,
    RepairNeeded,
    ValidationFailed,
    Incompatible
};

struct ProcessDescriptor
{
    std::string id;
    std::string display_name;
    std::string category;
    std::string action_object_name;
    std::string icon_key; // Reserved for future use; an action's icon is the application's action catalogue's.
    std::string process_name;
    ProcessLaunchMode launch_mode = ProcessLaunchMode::SingleImage;
    bool requires_exclusive_access = false;
    /// One of it at a time: a launch while one is open shows that one (`IProcessPresenter::present`) instead of making
    /// another. Image Integration keeps one job and autosaves it, and two over the same job overwrite each other.
    bool single_instance = false;
    bool requires_still_image = false;
    std::vector<int> source_channel_filter;
    int sort_order = 100;
    std::function<void(ImageViewControl*)> launch_single_image;
    std::function<bool(ImageViewControl*, std::string* error)> launch_single_image_checked;
    std::function<bool(ImageViewControl*, std::string* error)> launch_single_image_transient_checked;
    std::function<void()> launch_top_level;
    std::function<void()> launch_non_interactive;
    ProcessAvailability availability = ProcessAvailability::Available;
    std::string availability_reason;
    bool is_extension_process = false;
    std::string extension_id;
    /// Whether an extension added the process while it ran rather than in its manifest: one it contributed.
    bool is_contributed_process = false;
    /// For a contributed process: the group of its family's menu it is listed in, and what it does in a line; empty for
    /// none.
    std::string extension_group;
    std::string summary;
    bool provides_starless_output = false;
    bool provides_star_mask_output = false;

    /// The user guide's page of the process, relative to the guide's root as the built guide names it
    /// (`processes/stretching/histogram-transformation.html`); empty for a process the guide has no page of, an
    /// extension's among them. Help opens it from a window of the process.
    std::string helpPath;

    /// The names of the processes the product retired whose work this one does now, as their menus named them: the
    /// command palette finds this process by them. Empty for a process that took over none.
    std::vector<std::string> retiredNames;

    /// Where the process is shown when a shell's presenter takes it: a window, until the process is given a page.
    ProcessSurface surface = ProcessSurface::Window;

    /// The width of its page's column.
    ProcessColumnWidth columnWidth = ProcessColumnWidth::Standard;

    [[nodiscard]] bool is_available() const noexcept
    {
        return availability == ProcessAvailability::Available;
    }
};

enum class LaunchGuardFailureReason
{
    None = 0,
    DescriptorUnavailable,
    MissingActiveImage,
    UnsupportedActiveImageChannels,
    UnsupportedSequence,
    DuplicateProcessAttached,
    ExclusiveProcessAttached,
    RequiresExclusiveAccessConflict
};

struct LaunchGuardInput
{
    bool has_active_image = false;
    bool active_image_is_sequence = false;
    int active_image_channels = 0;
    bool has_same_process_attached = false;
    bool has_process_with_exclusive_access_attached = false;
    int attached_process_count = 0;
};

struct LaunchGuardResult
{
    LaunchGuardFailureReason reason = LaunchGuardFailureReason::None;
    std::string title;
    std::string message;

    [[nodiscard]] bool ok() const noexcept
    {
        return reason == LaunchGuardFailureReason::None;
    }
};

AFTERNIGHTCONTROLS_API LaunchGuardResult evaluateSingleImageLaunchGuards(const ProcessDescriptor& descriptor,
                                                                         const LaunchGuardInput& input);
AFTERNIGHTCONTROLS_API LaunchGuardResult evaluateProcessAvailability(const ProcessDescriptor& descriptor);

/// The quiet tag an extension's process carries wherever it is listed - its page's header, the command palette, the
/// menus - "extension", and what the tag's tooltip says of it: that it runs in a process of its own.
[[nodiscard]] AFTERNIGHTCONTROLS_API QString extensionProcessTag();
[[nodiscard]] AFTERNIGHTCONTROLS_API QString extensionProcessTagToolTip();

/// Whether a launch of an unavailable descriptor prepares its process rather than refusing it: an extension's process
/// whose environment is still to be installed, refreshed or repaired, or is being prepared, is prepared - its
/// environment made ready - and then launched. A descriptor available, refused by validation or compatibility, or of
/// the application itself is not.
[[nodiscard]] AFTERNIGHTCONTROLS_API bool preparesBeforeLaunch(const ProcessDescriptor& descriptor);

/// What a descriptor's guards read of the view its process would open on: whether the view shows an image, its channel
/// count, whether it is a sequence, and the processes attached to it - the one the descriptor's process name names
/// among them. The menu's action state and the launcher read a view through this one function, so a descriptor's
/// guards decide alike wherever they are evaluated. The image's description is read without a lease, so an edit
/// holding the view's writer never makes the caller wait.
///
/// @param descriptor the process's descriptor; its process name, or its display name when it states none, is the name
///        the process attaches to a view under.
/// @param view the view, or null for none.
/// @return the guards' input; a null view, or one that shows no image, has no active image.
AFTERNIGHTCONTROLS_API LaunchGuardInput launchGuardInputFor(const ProcessDescriptor& descriptor,
                                                            const ImageViewControl* view);

/// What the guards read of a view for a launch that starts into a process already attached to it - the page an
/// extension's process showed over the image while its environment was prepared. That page is the launch's own
/// process, not another of its kind: it is left out of what is attached.
///
/// @param descriptor the process's descriptor.
/// @param view the view, or null for none.
/// @param startsInto the attached process the launch starts into, or null for none; one attached under another name,
///        or not attached to the view, changes nothing.
/// @return the guards' input, as the view stands without `startsInto`.
AFTERNIGHTCONTROLS_API LaunchGuardInput launchGuardInputFor(const ProcessDescriptor& descriptor,
                                                            const ImageViewControl* view,
                                                            const an::ui::IViewAttachment* startsInto);

class AFTERNIGHTCONTROLS_API ProcessRegistry
{
public:
    static ProcessRegistry& instance();

    bool registerProcess(ProcessDescriptor descriptor);
    std::size_t removeExtensionProcesses();
    void clear();

    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] const ProcessDescriptor* find(std::string_view id) const;
    [[nodiscard]] ProcessDescriptor* findMutable(std::string_view id);
    [[nodiscard]] const std::vector<ProcessDescriptor>& all() const noexcept;
    [[nodiscard]] std::vector<const ProcessDescriptor*> descriptorsByCategory(std::string_view category) const;

    [[nodiscard]] bool validateUniqueDescriptorIds() const noexcept;
    [[nodiscard]] bool validateCategoryIntegrity(std::string_view category, std::string* errorMessage = nullptr) const;

private:
    ProcessRegistry() = default;

    std::vector<ProcessDescriptor> descriptors_;
    std::map<std::string, std::size_t, std::less<>> index_by_id_;
};

} // namespace an::ui::process_registry

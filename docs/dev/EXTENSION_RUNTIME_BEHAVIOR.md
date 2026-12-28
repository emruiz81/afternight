# How AfterNight Runs an Extension

What AfterNight does with an extension package, for the authors of packages and for whoever works on the hosts: where it
finds packages, how it installs them, how it starts and ends a session, what an environment is, what a session is lent
and what it may ask for. How to write a package is in the [package author
guide](../extension-examples/PACKAGE_AUTHOR_GUIDE.md), the controls of a panel in [The kinds of an extension's
panel](EXTENSION_PANEL_KINDS.md), the licensing of the two hosts in [Extension host modes and
licensing](EXTENSION_HOST_MODES_AND_LICENSING.md), and how a person uses extensions on the user guide's page
[Extensions](../user-guide/docs/en/extensions/using-extensions.md).

## Where AfterNight finds packages

AfterNight's data folder is `%LOCALAPPDATA%\AfterNight` on Windows and `~/.local/share/AfterNight` on Linux.

| Source on the card | Folder | Put there by |
| --- | --- | --- |
| **Bundled** | `extensions` in the installation folder | The AfterNight installer |
| **Repository** | `extensions\_repository` in the data folder | **Install** on the **Browse** tab |
| **User-installed** | `extensions` in the data folder | **Install local package...**, or by hand |

- **Each package is a folder** directly inside one of these, holding its `extension.json`.
- **One package per identifier.** When two folders declare the same identifier, a user-installed copy wins over one from
  the repository, which wins over a bundled one. The other copy gets no card and no process. The order also ranks
  **Local package** between **User-installed** and **Repository**, but a package installed from a local archive lands
  among the user-installed ones.
- **A package for developers only** declares so in its `extension.json` and is left out, wherever it lies. The example
  packages for authors are of this kind: their presence among AfterNight's files does not make them tools for users.
- **A package AfterNight cannot read** is left out too, with no card and no process. So is one that declares a package
  format, protocol or SDK version other than 1, the versions both hosts and the SDK speak. Installing such a package
  fails with "Only package/protocol/sdk version 1 manifests are supported".
- **Each process a package declares** joins the **Process** menu, at the end of the category it names, its extension's
  menu under **Extensions** and the command palette, each tagged **extension**. A process of the category
  `non_interactive`, which runs with no window, is in its extension's menu and the palette only: the **Process** menu
  has no category of that name.
- **At start,** AfterNight fills the menus from the packages that were ready when it last ran, then looks at every
  package in the background and updates the menus. A process that is still loading is grayed, with "This extension
  action is still loading and cannot be launched yet." Adding or removing a package folder in the repository or user
  folder, and closing the Extensions window, make AfterNight look again.

## What each state means

| The card shows | Because | Its processes | What to do |
| --- | --- | --- | --- |
| **Available** | The package suits this AfterNight and its environment is ready. | Open when the image fits them. | Use them, or change the settings. |
| **Bootstrapping** | AfterNight is preparing the environment, or refreshing a ready one for this build: "Extension environment provisioning is in progress." | Available. A launch waits for the preparation. | Wait, or choose a process. |
| **Install Needed** | The environment does not exist yet: "Extension environment has not been provisioned yet." A changed list of requirements, or another minor version of Python, names a new environment, which starts here. | Available. Choosing one installs the environment first. | Choose a process, or **Install Environment**. |
| **Repair Needed** | The environment was prepared for another build of AfterNight or another revision of the package, or the package's dependencies changed: "Extension dependency fingerprint changed and the environment must be rebuilt." | Available. Choosing one refreshes or rebuilds it first. | Choose a process, or **Repair Environment**. |
| **Validation Failed** | Preparing the environment failed or was interrupted. The card keeps the reason. | Available. Choosing one prepares it again. | Read the reason, then repair or reinstall. |
| **Incompatible** | The package does not suit this AfterNight. | Grayed, with the reason as their tooltip. | Install a release that suits it. No setting overrides it. |
| **Unavailable** | No state of its environment was reported. | Grayed. | Choose **Refresh Status**. |

An environment out of date for this build reads "Extension environment was prepared for another build of AfterNight; it
is refreshed in place before its next launch, without installing anything again." One whose preparation stopped half-way
reads "Extension environment provisioning was interrupted and needs repair before launch.", and one whose install record
is lost reads "Extension install receipt is missing or invalid; repair is required."

The reasons a package is **Incompatible**, the first that applies:

- "Requires AfterNight 2.1.0 or newer. Current AfterNight version is 2.0.0.", with the versions of the case.
- "Extension is incompatible with the bundled Python runtime."
- "Extension does not support the current runtime target."
- "The rpc SDK backend (Lite hosted + RPC) is not available in this build. Lite hosted + RPC extensions require
  AfterNightExtensionHostLite and the deferred AfterNightSdkHost sidecar."
- "Extensions in shared_group '...' declare conflicting dependency fingerprints and cannot share one environment.", for
  every package of the group.

A process that fits its package can still be grayed for the active image: with no image, with "This process requires an
RGB image." or "This process requires a mono image.", or with "This process supports still images only, not sequences."

## The two hosts

A package's `extension.json` names its `sdk_backend`, which chooses the extension host that runs it. The card shows it
as **Host Mode**.

| Host Mode | `sdk_backend` | Runs in | What the package can use |
| --- | --- | --- | --- |
| **Full hosted** | `runtime` | `AfterNightExtensionHost` | AfterNight's image engine directly. AfterNight draws its controls as a task, or its host draws a window of its own with AfterNight's controls. A package of this kind must be GPL-compatible when it is distributed. |
| **Lite hosted** | `protocol` | `AfterNightExtensionHostLite` | Only the services AfterNight offers for its images and views. AfterNight draws its controls as a task when it describes them; otherwise it draws a window of its own toolkit, or none. It loads neither the engine nor AfterNight's controls. |
| **Lite hosted + RPC** | `rpc` | None | Nothing: the engine service it needs is not part of this AfterNight, so such a package is always **Incompatible**. Do not choose a release whose only kind is this one. |

A Full hosted package reaches the engine through a runtime module installed beside its host. The Lite host never loads
it. Either kind declares whether its processes work on one image, the active image when they open, or run a workflow
over files of their own. The **Browse** tab's details say the same in other words: **How It Runs** reads "With engine
access" for a Full hosted package and "Without engine access" for the others.

## Who draws a process

Each process of a package opens in one of three ways, which the **Browse** tab's details give as **Where It Opens** once
the package is installed:

| Its interface | Where It Opens | In the main window |
| --- | --- | --- |
| A panel | "In the main window" | A task AfterNight draws from the parameters the extension describes, while the extension's code runs in its host: the canvas, the column and its footer, as for any task. |
| A window | "In a window of its own" | The host's process window, or one the extension builds with a toolkit of its own. Its task in the rail brings it forward, and ends its session when closed. |
| None | "Nowhere, it has no interface" | Nothing is drawn: the extension does its work in its session, and its task in the rail shows its progress. |

- **Who decides.** The package's manifest states it. Where it does not, a Full hosted process is a panel when AfterNight
  read its parameters as it found the package, and a Lite hosted one when its parameters also state how its window
  looks; any other shows a window of its own.
- **Only a process of one image** is drawn as a panel. A process that runs a workflow over files of its own shows its
  window, or none.
- **Where the details differ,** each process is named with where it opens.
- **A first start.** The task of a Full hosted panel, or of a Lite hosted one whose manifest states it, opens at once,
  before an environment still to prepare is ready, and its starting row says what the preparation does. Any other
  process shows the **Preparing** window.
- **The preview's rate.** A Full host's window of its own keeps the rate of **Updates per second while dragging** it
  opened with. A task AfterNight draws reads the rate as every task does.

## A session, from launch to close

- **One host per task.** Each launch starts a host of its own, with a session of its own, and the session is a task of
  the main window: a page AfterNight draws, or an item in the rail for a window of its own. Reading a Lite hosted
  package's settings at a launch, or when AfterNight looks at the packages, can start a short host of its own too.
- **Its connection.** AfterNight hands each host a secret for its session. The host must greet it at protocol version 1
  and SDK version 1, with the backend its package declares, and prove the secret. A host that greets otherwise is
  refused before the session starts. What a host may then ask of AfterNight is limited to its own session and to the
  services of its kind of host.
- **Its start.** The host has 5 seconds to connect. It is checked before it starts Python and imports the extension, so
  the first start from a newly prepared environment, which can take far longer than later ones, does not fail the
  launch. The session is usable once the import ends, a task AfterNight draws once its host has told it the extension's
  parameters, and a Full hosted window once it has its first state. A start that fails reports the host's reason, and
  one that has not ended within 60 seconds is reported **Unresponsive**.
- **Its window.** An item in the rail for a window of its own asks the host to bring that window in front. A host is
  asked only once its runtime is ready, and only when it says in its greeting that it can; an extension with no window
  is never asked. A run in the window is told to AfterNight as it goes, for the ring around the item, and holds no lock
  on the image.
- **Its heartbeat.** Once the session runs, AfterNight asks the host for a heartbeat every 5 seconds. Three unanswered
  in a row mark it **Unresponsive**, with "Extension host missed heartbeat responses for 3 consecutive intervals", and
  AfterNight stops it.
- **Its cancel.** A host has 1 second to honor a cancel. After that it fails with "Extension host did not honor
  cooperative cancel within the configured grace period", and AfterNight ends it with the programs it started.
- **Its end.** A crash, a lost connection, a forced stop, an unanswered heartbeat, a failed launch and an unexpected
  exit are kept for the card's **Last Launch** and **Last Crash / Termination**. A task AfterNight draws whose host
  ended so stays, with **Restart** and **Close**, and an item in the rail for a window of its own stays, marked failed,
  until it is closed. A host of a task AfterNight draws that goes when neither you nor the extension closed it has
  failed, since it has no window you could close. When AfterNight closes, it stops every host.

## Environments

- **The Python of AfterNight.** An environment is made from the Python installed with AfterNight, never from another
  Python on the computer. AfterNight ignores `PYTHONHOME`, `PYTHONPATH` and your user's own Python packages when it runs
  it.
- **Kinds.** A package declares one. **Private**, the default: an environment for that package alone. **Shared group**:
  packages that declare the same group and the same dependencies share one, and a group whose packages differ is
  refused. **Shared host**: a set AfterNight keeps, to which a package adds no requirement and no package source. The
  one set, `scientific_core`, holds NumPy, SciPy and scikit-image with what scikit-image needs to import - lazy_loader,
  packaging, imageio, tifffile, Pillow and networkx - copied from AfterNight's own Python, not downloaded. PySide6 is
  copied into every environment.
- **Where they are.** `ExtensionEnvs` in the data folder. A private environment is `<identifier>\e-<16
  characters>\<platform>`; a shared one sits under `_shared` or `_host_shared` in a folder named by a 64-character
  fingerprint, which makes its path long.
- **What names one.** What it installs: the requirements and their hashes, where they come from, the package's kind of
  environment, the minor version of Python and the platform. A new build of AfterNight, a patch release of Python, a new
  version of the package, or new files of the package that install the same keep the environment.
- **Refreshed in place.** The environment records the build of AfterNight and, for a private one, the revision of the
  package it was last prepared for. When either differs, it is refreshed in place before its next launch: pointed at
  this build's Python, with the packages it copies from AfterNight copied again when AfterNight's copies changed, and
  their bytecode compiled. Nothing is installed again. A refresh that fails at a launch leaves the environment as it
  was, and is tried again at the next launch.
- **When it is prepared.** In the background after AfterNight starts, for every installed package whose environment is
  not ready, from a package index only while repository networking is allowed. When you choose a process whose
  environment is not ready: that preparation installs from the package's sources whatever the network setting. And with
  **Install Environment** or **Repair Environment**. A process's preview and **Apply** never install anything.
- **Where packages come from.** Only from what the package declares: its index addresses, its extra index addresses and
  its folders or addresses of packages. A package with a requirements file must declare their hashes. With no index
  declared, no index is read. A package that declares only extra indexes also reaches the default index of pip.
- **Bytecode.** Preparing an environment compiles its Python modules ahead of time, so the package's first start does
  not. A folder it cannot read is skipped and named in the log file, and every other module is still compiled. A
  dependency that cannot be compiled never fails the install, because the extension compiles what it imports when it
  first starts. The package's own modules must compile.
- **Removed.** At start, while **Automatically remove unused extension environments** on the **Browse** tab is checked,
  an environment that a ready one of the same package or shared set replaced goes at once. One no installed package uses
  goes once nobody has written to it for 24 hours. One awaiting repair or being prepared stays. **Clean unused
  environments** removes the unused ones without the wait. Uninstalling a package leaves its environment.
- **A package copied in by hand.** It has no install record, so its card offers neither **Install Environment** nor
  **Repair Environment**. Its processes still prepare its environment when you choose them. Install it from the
  Extensions window to get the buttons.

## What an extension receives

- **Images in shared memory.** An image crosses to the host through shared memory, not through the connection that
  carries requests. Each buffer states its size, its channels, its pixel type, its layout and steps, its role -
  **Source**, **Destination**, **Preview**, **Mask** or **Weight** - and whether the host may only read it or also write
  it. AfterNight checks the sizes and steps, and removes the buffers when the session ends.
- **What the image is.** A gray image is `grayscale`. A one-channel image that still carries its Bayer pattern is sent
  as that pattern, `bayer_rggb`, `bayer_bggr`, `bayer_grbg` or `bayer_gbrg`, as seen from the top-left pixel of the part
  lent, rather than as `mono`. A color image is `linear` while it is linear and `srgb` once it is stretched, once
  another process has recorded it as nonlinear, or when it was read from display values, such as a PNG or JPEG file.
- **What can be lent.** Gray and RGB images of 8 or 16-bit unsigned integers, or of 32 or 64-bit floating point. Any
  other image is refused, and the message names what the connection carries: "the shared-buffer protocol carries UInt8,
  UInt16, Float32 and Float64 samples, not ..." for signed and 32-bit integers, "the shared-buffer protocol names the
  four Bayer patterns and no X-Trans mosaic", and "the shared-buffer protocol carries mono and RGB images, not ..." for
  an image with alpha or in another color model.
- **The image's record.** Every lent buffer comes with a record of the image, even one that came from no file, so the
  cards an extension sets on a result reach the image. It lists each header card with the card as written, and each EXIF
  field whole, with its tag number, count, name, label and description: a field longer than one card, such as an
  embedded profile or a thumbnail, is one entry, and comes back whole from a result.
- **The plate solution.** The record's `astrometry` entry gives the center of the field as the engine computes it, the
  rotation as the position angle of celestial north, the scale as the geometric mean of the two axes' scales, and the
  solver, read from `PLTSOLVR`, then `PLTSLVR`.
- **The structural cards.** `SIMPLE`, `BITPIX`, `NAXIS`, `NAXIS1`, `NAXIS2`, `BZERO` and `BSCALE` describe the buffer,
  not the file the image came from: a one-plane buffer states `NAXIS = 2` and no `NAXIS3`, a three-plane buffer `NAXIS =
  3` and `NAXIS3 = 3`.
- **A preview area.** A preview area is lent as that area. Its record states the area's size and the solution moved onto
  it, written as the engine writes one: `RADESYS` without the `EQUINOX` an ICRS frame does not read, and `CUNIT1` and
  `CUNIT2`. A solution that cannot be moved is left out.
- **A mask.** The mask linked to the image is lent as it is, whatever its state.

## Results and previews

- **Only what the extension hands over.** AfterNight keeps the image and its history. It takes a result only when the
  extension commits it or asks for a new view, so writing into a buffer gives the extension no power over the image. A
  result may replace the image, as one step of its history, open as a new view beside it, or, for a workflow, add the
  files it lists. Its size, type, name, cards and history text are the package's to choose, within what AfterNight
  checks.
- **Copied before it shows.** A committed result is copied into AfterNight's own memory on another thread and shown once
  the copy is complete, a moment after the commit. An `srgb` result becomes a display-encoded RGB image and a `linear`
  one a linear RGB image, so later processes that read what an image is, such as a color process that keeps lightness,
  treat it accordingly.
- **Nothing half-done.** A canceled run commits nothing and leaves its image as it was. A preview a newer one replaces
  shows nothing. A canceled workflow opens nothing. Closing a package's own dialog without committing commits nothing.
- **Waiting for the image.** A preview asked for while another process writes the image waits for that edit and is asked
  for again. An **Apply** asked for then waits too, and goes first once the edit ends, before the waiting preview. While
  you drag, a preview of the part shown at 1:1 while another process writes the image shows nothing, and the next one
  shows it.
- **What stays after a session.** The buffers and a workflow's temporary files go with the session. The package's
  settings and its environment stay. What AfterNight keeps about a package - its files, its install record, its
  environment, its settings, the list of ready packages and its recent launches - is kept apart from your images, and
  opening or refreshing the Extensions window changes no image.

## Processes an extension adds

An extension that keeps a catalog of its own can state, while it runs, processes it adds beside its package's. It states
its whole list each time, so an empty list takes every one of them away.

- **The list AfterNight takes.** At most 512 processes. Each has a name of at most 80 characters, and may have a group
  of at most 40 and a summary of at most 200, in plain text. It may name a category AfterNight has, and the package's
  process that runs it, each named in at most 64 characters, as its own identifier is. It may not take the identifier of
  one of its package's own processes. A list that breaks any of these is refused whole, with the reason, which the
  extension is told and the log file keeps, and the list kept before stays.
- **Kept by AfterNight.** AfterNight keeps the list in its settings database, apart from the extension's own settings,
  so the menus hold the processes at the next start without starting the extension. An update of the package, or a
  package that cannot be read, keeps the list. Uninstalling the package forgets it.
- **How one runs.** In the host, the environment and with the capabilities of the package's process it names, under its
  own name: its task, its item in the rail and the recent processes name it. It is available exactly when its package
  is.
- **Where it is listed.** In its extension's menu under **Extensions**, in the **Process** menu of its category when it
  states one, and in the palette. Its summary is its tooltip in the menus, and the palette finds it by its name, its
  extension, its group and its summary. One the extension takes away leaves the menus at once, and the recent and
  favorite processes the next time they are read.

## What an extension may do to its view

An extension's session reads the image it is bound to and hands back results. Four more requests reach its view, and
each is refused whole, with its reason told to the extension, when any part of it breaks a rule below. A request names
no view: it acts on the one the session is bound to.

- **Shapes.** Lines, and closed outlines filled or not, given in the image's pixels, each in a color of its own and with
  a label of at most 120 characters when it has one. A session keeps at most 4,096 shapes, holding at most 262,144
  points together. A label is drawn beside its shape in the size of the view's other labels. The shapes follow the
  view's zoom and scroll, take no click, and under Night are drawn red as every color is. In a task AfterNight draws
  they lie on the canvas, and otherwise on the target's view. They are in no saved image, no project and no annotated
  picture.
- **The selection area.** The target view's one rectangle, the one Crop and a preview's part use. The extension sets it
  to a rectangle, which is cut to the image when larger and moved inside it when it lies across an edge, or lets your
  next drag draw it. You move and size it as always, and the extension is told the rectangle once you let go, never at
  each move. While another process holds the area, such as Crop, the request is refused. An extension whose own preview
  runs over a part moves that part instead.
- **How the view is shown.** A zoom from 1 % to 6,400 %, a point to center, fit to window, and **Linear** or
  **Autostretch**, all checked before any is done. A zoom with no center keeps the middle of the view where it is. In a
  task AfterNight draws, this acts on the canvas.
- **Undo and Redo.** The target's own Undo or Redo, as its buttons do. Refused with nothing to undo or redo, while a run
  holds the image, and while the extension's own result is still on its way to the view. No request clears a history.
- **What goes with the session.** When the session ends, when its host dies and when the view closes, the shapes go and
  an area the extension turned on is turned off. An area it did not turn on is left.

## The look an extension is given

A Full host starts in AfterNight's look and is told every choice in force - the theme, its contrast, the accent, the
surface tint and its strength, the preset, the density and Night - with the colors, surfaces, sizes, spacing, corners
and type they give. Each change is told again, so its window follows at once. A Lite host keeps the same and answers it
to an extension that draws its own window.

## Notes on the SDK

- **Who draws a process.** `"interface"` in a process's `capabilities` is `"panel"`, `"window"` or `"none"`, as [Who
  draws a process](#who-draws-a-process) describes. A Lite hosted extension states how its window looks with
  `afternight.ui_protocol.process_window_meta()`; `hide_process_window()` puts its task away and
  `close_process_window()` ends its session.
- **Processes it adds.** `afternight.contribute_processes(entries)` sends the whole list, and
  `current_session().contributed_process` says which entry a session was started for.
- **Requests of the view.** `afternight.ui_protocol` carries them on either host: `overlay_add`, `overlay_remove` and
  `overlay_clear` for the shapes, `set_selection`, `set_display`, `undo` and `redo`.
- **What a preview runs over while you drag.** A process states it in the `capabilities` of its `extension.json`, for a
  task AfterNight draws and for a Full host's window alike. `"preview_scaling": "full_only"`, the default, hands
  `execute_preview` the whole image every time. `"decimated"` is for a preview that changes every pixel by a rule that
  depends neither on where the pixel lies nor on the image's size: it hands it the image reduced to what the preview
  view shows. `"native_region"`, with `"preview_region_margin"` from 0 to 4096 pixels, is for a preview whose answer at
  a pixel reads nothing farther than that margin: it hands it the part of the image the view shows, at full scale, grown
  by the margin.
- **What it reads.** A preview handed a reduction or a part reads its width and height and, for a part, `offset_x`,
  `offset_y`, `source_width` and `source_height` in the image's `properties`. The preview after a drag ends, and every
  **Apply**, get the whole image. The real-time preview example among the example packages, and the authors' template of
  it, declare `decimated`.
- **The record in Python.** An image the Full host lends carries its record's entries `fits_header`, `fits_cards`,
  `exif_header`, `exif_entries` and `astrometry` in its metadata beside its header cards. `ImageHandle.clone`,
  `afternight.core.from_numpy` given that metadata, and the runtime operations that take a lent image keep the header
  cards and leave those entries out, so they work on the image of a file with any number of header cards.
- **Conversions of the runtime.** A conversion to 8 or 16-bit integers rounds to the nearest code and saturates: in
  `convert_pixel_type`, in the conversion `apply_linear_transform` makes before it transforms, and when a 32-bit
  floating-point image is written to PNG. A signed integer is read and written as a fraction counted from its smallest
  code. A conversion to a 32-bit integer saturates: a full-scale sample becomes the largest code and one below zero the
  smallest.
- **Metadata and errors of the runtime.** The metadata dictionary leaves out `SIMPLE`, `BITPIX`, `NAXIS` and the
  `NAXISn` cards, `EXTEND`, `BZERO` and `BSCALE`, which describe a file rather than an image. A refused read raises
  `RuntimeError`, as `load_image() could not read '<path>': <reason>`, with the engine's reason. Detected stars come
  from the engine's detector, each with its `snr`, and a frame that fails to register says why, as `Native registration
  failed for <path>: <reason>`.

## What it costs

- **Processor.** A host starts Python and, for a Full hosted package, AfterNight's controls and its runtime module. That
  module runs the package's image work in an engine session of the host, which may use every processor thread and has no
  memory budget: the limits of **Settings > Processing** do not apply to it.
- **Memory.** The source, destination and preview buffers, with a mask and a weight when a process takes them, take most
  of it, and a large image can need several buffers of its size at once. Use a smaller preview area, and avoid running
  several extensions on large images at once, when memory or disk is short.
- **Disk.** Each package, its environment, its compiled bytecode and its caches. Cleaning unused environments recovers
  space but never removes one in use. Do not delete a shared-buffer or environment folder by hand while AfterNight runs.
- **Waiting.** Looking for packages, reading their status, preparing environments and a settings window's actions run in
  the background. The Installed tab shows the cards it had while it looks again, and runs one operation at a time.

## Where the repository's list comes from

- **One repository.** The tab reads one list, AfterNight's official repository, at
  `https://api.github.com/repos/emruiz81/afternight-extensions/contents/index.json?ref=live`, and the list must say that
  it is the official one. No setting and no environment variable names another. The tab has no ratings, no payments and
  no catalog of other publishers, and installing a package file adds no repository.
- **The saved list.** A list read in full is saved as `repository_snapshot.json`, in the `extension_manager` folder of
  AfterNight's cache folder, and again after each install. The environment variable
  `AFTERNIGHT_EXTENSION_MANAGER_CACHE_DIR` moves it. The next time the tab opens, it shows the saved list at once and
  reads the repository again in the background, with the card buttons and **Refresh** disabled meanwhile. Until that
  reading ends, the cards show what was installed when the list was saved.
- **What the saved list holds.** The descriptions of the packages, not the packages. Nothing can be installed from it
  without the network.
- **Time limits.** Reading the list stops after 10 seconds, at **Refresh** as at the check at start. Downloading a
  package stops after 120 seconds for the whole file, with "Package asset download timed out."
- **With the network turned off.** `AFTERNIGHT_DISABLE_EXTENSION_REPOSITORY_NETWORK` or
  `AFTERNIGHT_EXTENSION_REPOSITORY_OFFLINE`, set to `1`, `true`, `yes` or `on` in any case, turns off every request to
  the repository. With a saved list, the cards show, nothing reads the repository again, and **Install**, **Update** and
  **Refresh** are disabled. Without one, the summary reads "Extension repository unavailable: Repository network
  features are disabled by policy." **Uninstall**, the **Installed** tab and the installed processes work either way.
- **The check at start.** A few seconds after AfterNight starts, while **Check for extension updates on startup** is
  checked, it reads the list in the background and compares it with the installed packages. It writes its steps in the
  log file, shows a message only when it read the list and found an update, and never changes a package. With the
  network turned off it only writes "Extension repository network features are disabled by policy." in the log.

## Which release a card offers

- **The latest release, for this platform.** A card offers the release whose version is the package's latest in the
  list, and the first file of it made for this platform, `windows-msvc-x86_64` or `linux-clang-x86_64`. It falls back on
  no older release.
- **What the card checks.** A release that needs a newer AfterNight, or offers no file for this platform, makes the card
  **Incompatible**. The Python, the host and the launch mode that a package needs are checked on its own
  `extension.json` while it installs.
- **Versions 1 only.** Every release must declare package format, protocol and SDK version 1, the versions both hosts
  and the SDK speak. One release that declares another makes the whole list unreadable, as "repository releases must
  declare package/protocol/sdk version 1 for this host", rather than leaving that release out.
- **Updates.** A card offers **Update to** only when your copy came from the repository, its version is older than the
  latest, and the latest suits this AfterNight. A copy you installed from a file, copied in by hand or that came with
  AfterNight reads **Installed**, and the list never replaces it on its own.

## How a package runs and where it opens

Three rows of a card's details say what runs a package and where its processes show, before you use them. The first
reads the installed package's manifest, or the release's when the package is not installed; the other two read the
installed package alone.

| Row | Reads | Because |
| --- | --- | --- |
| **How It Runs** | "With engine access" | The package runs in the full extension host, with AfterNight's image engine. |
| | "Without engine access" | It runs in the Lite host, or needs a host this AfterNight does not have. |
| | "Not declared" | Neither the package nor the release says. |
| **Where It Opens** | "In the main window" | AfterNight draws its processes as tasks of the main window. |
| | "In a window of its own" | Its processes show a window of their own, with an item in the rail. |
| | "Nowhere, it has no interface" | Its processes draw nothing and show their progress in the rail. |
| | "Known once it is installed" | The package is not installed yet. |
| **Processes It Added** | "1 process", "3 processes" | The extension added processes while it ran, and AfterNight lists them now. The row is left out for one that added none. |

When a package's processes open in different places, **Where It Opens** names each process with its place, as
"<process>: in the main window; <process>: in a window of its own".

## Signatures and hashes

| Signature | Install | What to decide |
| --- | --- | --- |
| **Signed** | Allowed when the release gives its whole signature - the Ed25519 method, the key and the signature - the key is one this AfterNight trusts, and the signature matches the downloaded file's hash and the release's description. | Read the publisher, the license, the provenance, the links and what the code is for all the same. |
| **Unsigned** | Refused while **Allow unsigned extensions** is off. Otherwise it asks "Install Unsigned Extension?" each time. | Make sure of the author and of the exact file yourself: AfterNight cannot. |
| **Unknown** | Refused: "Package signature state is unknown, so installation is blocked." | Wait for a corrected release. |
| **Signature failed** | Refused, even with unsigned packages allowed. | Do not install it, and tell the repository's or the package's maintainer. |

- **One trusted key.** This AfterNight trusts one key, `afternight-official-ed25519-v1`, built into it. Nothing adds
  another. A release signed with another key, or with a malformed signature, makes the whole list unreadable.
- **Refused before the install starts.** "Package signature metadata is incomplete, so installation is blocked." and
  "Package signature key is not trusted by this build, so installation is blocked." appear in the summary. A failed or
  unknown signature also opens a message titled "Extension Cannot Be Installed".
- **A hash for every file.** The list gives each package file's SHA-256. A file without one is refused with "Package
  asset is missing the required SHA-256 hash." The downloaded file is hashed before anything else is done with it, and
  one that differs is refused with "Package archive SHA-256 does not match the expected hash".
- **What they prove.** A matching hash says that the file is the one the list names. A matching signature says that the
  holder of the trusted key published it. Neither says what the code does, nor that it is safe, correct or private.
  **Official Extensions** in **Filter** is a convenience of the same kind. The descriptions in the list are the
  publishers', and can be wrong in a list that is well formed.

## How an install runs

1. **The file.** The package is downloaded to a temporary folder, or a package file is copied there.
2. **Its hash and signature,** as above. A package file has neither and skips this step.
3. **Unpacking,** into a new staging folder, within the limits below.
4. **Its `extension.json`.** The file must hold one, whose identifier and version are the ones the list gives. It must
   suit this AfterNight's version, Python, platform, launch mode and host, and the files it declares must be there. A
   package from the repository must also give its summary, author, license and publisher, and keep to the rules of its
   license and host on what it may import.
5. **Its record,** `extension_package_receipt.json` in the package's folder.
6. **Its environment.** AfterNight prepares the environment, reads and keeps the package's settings and what it needs to
   start - among them the parameters from which it draws a process as a task of the main window - and compiles the
   package's Python modules. A dependency that cannot be compiled fails nothing; the package's own modules must compile,
   or the install fails with "Extension package bytecode precompilation failed".
7. **In place.** A copy of the same identifier is renamed aside, the new package is moved in and checked again, and the
   old copy is removed.

A failure or a cancel before step 7 removes the staging folder and an environment the install created for the package
alone. A failure while the package is put in place, or at the check after, puts the old copy back. Extension settings
are never part of the install, so an update keeps them. When the package is in place, the card reads installed at once,
the saved list is updated, the tab reads the repository again, the **Installed** tab reads the packages again, and the
menus and the command palette follow.

## What a package file may hold

A package is a `.tar` or `.tar.zst` file: any other is refused with "Unsupported package archive format; supported
formats are .tar and .tar.zst".

| Limit | Value |
| --- | --- |
| Folder depth | 32 |
| Entries | 10,000 |
| One entry, unpacked | 768 MiB |
| All entries, unpacked | 2 GiB |

An entry with an empty name, a backslash or a colon in its path, an absolute path or `..`, an entry twice, a link, a
device or any other entry that is neither a file nor a folder, and an entry that would leave or overwrite the staging
folder are refused, and so is a staging folder that is not empty.

## What an install writes

- **The package's folder,** in `extensions\_repository` of AfterNight's data folder for a package from the list, in
  `extensions` for a package file.
- **The install record,** `extension_package_receipt.json`: the identifier and version, the source, the list's address
  or the package file's path, the time of the install, the file's hash, the file chosen from the release, the
  signature's state, method, key and detail, and a fingerprint of this build's hosts and Python. The signature itself is
  not kept.
- **The environment and the caches** the package starts from, which the **Installed** tab reads.
- **The settings of the tab,** `extensions/allowUnsignedPackages`, `extensions/lastLocalPackageDirectory` and
  `extensions/automaticEnvironmentCleanup`, and the check at start, `general/checkExtensionUpdatesOnStartup`, in
  AfterNight's settings database. The search, **Filter** and **Sort** are not kept.

**Uninstall** removes the package's folder and nothing else: its settings and its environment stay. Browsing, searching,
reading a card's details and checking for updates change no image, no image's cards and no image's history.

## Safety and privacy

- **No sandbox.** A host runs with your account's rights to your files and the network. AfterNight asks no permission
  for an extension and grants none: the separate program and its private connection protect AfterNight from a crash,
  nothing more. On Windows, every host ends when AfterNight ends.
- **A signature names the author.** A package that checks out against its signature comes from its publisher. That says
  nothing of whether its code is safe, correct or private, or suits your data.
- **Each package is its own.** Its settings, its results, the data it accepts, its license, the tools it calls and the
  quality of its work follow its own documentation, beyond what AfterNight's connection fixes.
- **Tools and models.** A package that uses a program or a model of its own needs it in place, at the path the package
  asks for, before its first run.
- **Paths and data.** **Reveal Package**, the card's details, the log file and a crash dump can show your user name,
  your folders, file names and the package's data. A secret or sensitive field of a package is written as `[redacted]`
  in its messages. Keep secrets and private paths out of pictures, reports and logs you share.

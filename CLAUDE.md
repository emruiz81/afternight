# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Source of truth

[AGENTS.md](AGENTS.md) is the canonical, tool-agnostic contributor guide (build order, platform shells, coding standards,
theming rules, test-isolation policy, TDD policy, definition of done, and the rules the engine and the product keep).
Read it before non-trivial work; when this file and AGENTS.md disagree, AGENTS.md wins. This file is the quick
operational summary and the map.

Before changing an area, read its section of
[docs/dev/guides/PRODUCT_ARCHITECTURE.md](docs/dev/guides/PRODUCT_ARCHITECTURE.md) (the product) or the
engine guides in [docs/dev/guides/](docs/dev/guides/README.md). A design's reasons are written in the guide for its
area; there are no decision records. [docs/dev/README.md](docs/dev/README.md) indexes the developer documents.

This repository is public and its `main` is the development line; work is tracked as GitHub issues. Validation is
local ([docs/dev/LOCAL_VALIDATION.md](docs/dev/LOCAL_VALIDATION.md)): run what this Windows host can run, name
what is owed to the Linux host, and report what ran with its counts. A document that compares AfterNight with
another product, measures it against one or plans to exceed one is never written here - it belongs to the
maintainer's private notes, kept outside this repository; attribution of derived code stays here (AGENTS.md,
"Workflow").

## Build system

The build is CMake with Ninja, driven by the presets of `CMakePresets.json`
([docs/dev/guides/BUILD.md](docs/dev/guides/BUILD.md) describes it). `CMakeLists.txt` at the root, the modules under
`cmake/` and a `CMakeLists.txt` beside each module make the platform library, the engine's side - the engine, its
adapters, the benchmark layer, the engine's suites and its fuzz targets - and every library and program of the product,
KDDockWidgets built in the tree, with everything they load deployed beside them (the target `runtime`, which `all`
includes: Qt, the Python runtime, the extensions, the Visual C++ runtime), and every suite under CTest.

- `build/scripts/tools/bootstrap.py` installs every dependency, once per machine and again after a version moves:
  vcpkg's manifests - `vcpkg.json` at the root into `vcpkg_installed/<triplet>`, the private RAW stack's
  `build/vcpkg/raw/vcpkg.json` into the tree beside it - Qt into `Qt6/` and the bundled Python, every version outside
  vcpkg from `build/versions.json`. A configure installs nothing.
- `build/scripts/tools/consumer_targets.txt` is the target registry: a **new target needs a record there** or the
  configure stops, and an opt-in target is made only when its option asks for it (`-DAFTERNIGHT_OPENCL=ON`).
- A preset's build tree is `build/cmake/<preset>`; its binaries land in its runnable tree, `bin/<tag>/<config>`.
- Sources are globbed, so the next build picks up a **new file**, configuring the tree again by itself - except in an
  isolated test executable, which compiles only its list in `build/scripts/tools/isolated_sources.txt`, so a new file
  there needs its entry too.
- Every configure removes the staged outputs of a target the registry records as retired
  (`active_targets.py invalidate`).

## Commands

### Windows (this repo's primary dev platform)

clang-cl builds the product on Windows: the presets `clang-cl-release` and `clang-cl-debug` build into
`bin\clang-cl\<config>`, with lld-link, through Visual Studio 2026's own LLVM - the "C++ Clang tools for Windows"
components (clang-cl, lld-link and the ClangCL toolset) are required. `msvc-release` and `msvc-debug` build with the
Microsoft compiler into `bin\msvc\<config>`, kept buildable beside it; `AFTERNIGHT_TOOLCHAIN=msvc` makes the tools
read that tree. The address sanitizer's tree is the Microsoft compiler's too (`msvc-asan`, into `bin\msvc-asan`). The
dependencies - vcpkg's ports, Qt, KDDockWidgets - are the Microsoft-built binaries under either.

Visual Studio and VS Code read the presets themselves; from a plain shell, `build\scripts\vsenv.cmd` runs one command
in Visual Studio's developer environment with its own CMake, Ninja and LLVM first on the path:

```cmd
python build\scripts\tools\bootstrap.py                                       REM once: vcpkg from source, an hour or more
build\scripts\vsenv.cmd cmake --workflow --preset clang-cl-release            REM configure, build, deploy, run every suite
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release               REM the usual iterate-on-C++ step
build\scripts\vsenv.cmd ctest --preset clang-cl-release                       REM every suite, four at a time
```

Debug binaries carry a `_d` suffix. CTest runs each suite through `build/scripts/tools/run_suite.py`, which sets
`AFTERNIGHT_TEST_REQUIRE_EXTENSION_HOST=1`, so a case that starts the full extension host fails rather than skips when
the host is not deployed beside the suites.

Build some targets without the whole tree - Ninja builds every target named:

```cmd
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release --target AfterNightPlatform Test_ControlsServices
```

The engine has a shorter loop of its own — it builds the engine, its adapters, the benchmark layer and the engine's
suites, deploys what they load, and runs those suites:

```cmd
build\scripts\vsenv.cmd cmake --workflow --preset engine-clang-cl-release
build\scripts\vsenv.cmd ctest --preset clang-cl-release-engine
```

`cmake --workflow --preset engine-linux-release` is the Linux equivalent. An engine-only change does not need a
full-product build: the isolation invariants keep the product graph unaffected and `check_build_graph.py` fails the
change when they stop holding. Debug is a build/ABI/layout tool here, not a per-change one.

### Linux (Clang)

```bash
python3 build/scripts/tools/bootstrap.py
cmake --workflow --preset linux-release
ctest --preset linux-release
```

### Running

Binaries land in `bin/<toolchain>/<config>/` where toolchain is `clang-cl` on Windows (`msvc` for the `msvc-*` presets)
and `clang` on Linux (**not** `bin/gcc/`).

- `bin\clang-cl\release\AfterNight.exe`, or `./bin/clang/release/run_AfterNight.sh` on Linux (sets lib paths)
- `bin/<toolchain>/<config>/AfterNightCLI[.exe] [options] <input> <output>` - the command-line tool;
  `--help` prints its options and exit codes

### Running a single test

```cmd
build\scripts\vsenv.cmd ctest --preset clang-cl-release -R Test_ImageIntegration
bin\clang-cl\release\Test_ImageIntegration.exe --gtest_filter=*Manifest*
bin\clang-cl\release\Test_EngineImage.exe --gtest_list_tests
```

`GTEST_FILTER` in the environment narrows a suite's cases under CTest. Set `AFTERNIGHT_TEST_STORAGE_ROOT` to a
throwaway directory before running a test executable by hand — CTest's launcher creates a unique one per executable,
and without it Qt-based suites can write into the production `%LOCALAPPDATA%\AfterNight\` tree, which the
test-isolation policy forbids.

### Checks

The common check list is in [docs/dev/LOCAL_VALIDATION.md](docs/dev/LOCAL_VALIDATION.md); run the ones a
change could affect, and the `*_test.py` paired with every changed script under `build/scripts/tools/`.
`check_build_graph.py` and `consumer_targets.py check` read every configured tree, and refuse to answer when none is
current - configure the preset again, or build it, first. `ctest --preset clang-cl-release-checks` runs the common list
but the compile-time budgets, and `ctest --preset clang-cl-release-tools` every tool's test.

### Formatting (mandatory before handing off any C/C++ change)

```text
python build/scripts/tools/format_changed.py origin/main
python build/scripts/tools/format_changed.py --apply origin/main
```

The tool checks, or with `--apply` formats, every C/C++ file under `src/` the change adds, copies, modifies or renames,
and every untracked one, each whole - as CI checks them - keeping each file's line endings. It runs the clang-format
of the major `build/versions.json` pins (22): `CLANG_FORMAT_BIN`, else `clang-format-22` or `clang-format` on the
path, else the `clang-format.exe` Visual Studio 2026 bundles. Majors are **not** interchangeable — clang-format 18 and
22 break lines differently, so a file formatted by one can fail the other's check. A pass under another major is
reported as one and is a valid local result, but does not claim CI's; CI is authoritative if versions disagree. On
Linux, `bootstrap.py --tools` installs clang-format 22 where it is missing.

## Architecture

### Module layering (link order is the dependency order)

```
AfterNightPlatform (shared lib, an::platform)        <- logger, logging config, crash handler; no engine, no Qt
AfterNightEngine (shared lib, an)                    <- the image engine; no Qt
AfterNightConsumerRuntime (shared lib, an::consumer) <- Engine + Platform: session, operation scope, image asset; no Qt or Python
AfterNightExtensionProtocol (shared lib)             <- engine-free, Apache-2.0 boundary
AfterNightControls (shared lib, an::ui)              <- ConsumerRuntime + Engine + Platform + Protocol + Qt + KDDockWidgets
AfterNightProcesses (shared lib, an::ui::processes)  <- Controls + ConsumerRuntime + Engine + Platform + Protocol
AfterNightShellCore (shared lib, an::ui::shell)      <- Processes + Controls + ConsumerRuntime + Engine + Platform + Protocol
AfterNightShellObservatory (shared lib, an::ui::observatory) <- ShellCore + Processes + Controls + ConsumerRuntime + Engine + Platform + Protocol
AfterNightApp (exe)                                  <- ShellObservatory + ShellCore + Processes + Controls + ConsumerRuntime + Engine + Platform + Protocol
```

`AfterNightCLI` links ConsumerRuntime, the engine and Platform. `AfterNightExtensionHost` links the processes and
Controls libraries, ConsumerRuntime, the engine and the interpreter (GPL, full engine access) and loads
`AfterNightExtensionRuntimeBackend` by name, borrowing the session it owns; `AfterNightExtensionHostLite` links
**only** the Protocol library and must never pull in Engine/Controls/Processes/KDDockWidgets/Platform headers — that
separation is the licensing boundary described in `docs/dev/EXTENSION_HOST_MODES_AND_LICENSING.md`, selected per
extension by `sdk_backend` in `extension.json` (`runtime` → full host, `protocol`/`rpc` → lite host).

### AfterNightEngine (`src/AfterNightEngine/`)

The engine every product target links, in `namespace an`, PascalCase. Public headers live under
`include/AfterNightEngine/<Area>/` and are included as `<AfterNightEngine/Area/Name.h>` (areas `Core`, `Image`,
`Interop`, `Runtime`, `Algorithms`, `IO`); implementation headers under `src/<layer>/` as `"layer/Name.h"`. Expected
failures are returned as `Status`/`Result<T>`; the engine owns no globals (a caller owns an `EngineContext`); every
non-trivial algorithm takes an `ExecutionContext`; parallel work goes only through `Runtime/TaskScheduler.h`; memory
comes from the context; an image's meaning is stated in its `ImageDescriptor` and metadata, never inferred from a C++
type. `src/AfterNightEnginePythonAdapter/` is a separate optional library (`-DAFTERNIGHT_PYTHON=OFF` builds it
absent). Its version started at 1.0.0 and its ABI
generation at 1 (`Core/Version.h`). The rules are AGENTS.md's "The engine"; the guides
start at `docs/dev/PUBLIC_API_CONTRACT.md` and `docs/dev/guides/ARCHITECTURE.md`; the API reference is
generated by `python build/scripts/tools/check_public_documentation.py --output-dir <dir>`.

### AfterNightPlatform and AfterNightConsumerRuntime

`src/AfterNightPlatform/` (`an::platform`, `<AfterNightPlatform/Name.h>`) holds the logger and its `LOG_*` macros, the
logging configuration, the Crashpad handler, `Sha256.h` and the text, path and memory helpers; it links no engine and
no Qt. `src/AfterNightConsumerRuntime/` (`an::consumer`, `<AfterNightConsumerRuntime/Name.h>`) is what a consumer of the
engine owns: `EngineSession` (the one engine context, admission of every operation), `OperationScope`, `ImageAsset`
under read and write leases with an `AssetRevision`, and `ConsumerMemory`; it is Qt-free and Python-free.

### AfterNightCLI (`src/AfterNightCLI/`)

One image read, stretched by the display presentation and written with an explicit `OutputIntent`, every step an
admitted `OperationScope`; `CommandLine.h`'s `kOptions` declares every option. `Test_AfterNightCLI` runs its units and
its binary.

### AfterNightControls (`src/AfterNightControls/`)

Reusable Qt layer, `namespace an::ui`:

- `session/` — the engine bridge: `IEngineSessionProvider`, `ImageDocument`, `RequestTracker`/`CommitTicket`,
  `ExecutionScope`, `ImageReads`
- `theme/` — `AnDesignTokens` singleton, `AnProxyStyle` (all standard Qt widget painting),
  `KddwProxyStyle`, `AnimationUtils`
- `controls/` — `ImageViewControl`, `ImageProcessControl` → `ImageRTPreviewControl` →
  `TypedProcessControl<ParamsT>`, the history, sequences, drawing tools, dockable controls, display modules
  (astrometry overlays, grids)
- `app/` — application services and coordinators that the app and processes reach through the
  `controls/IAppContext.h` interfaces (`IDialogService`, `IViewFactory`, `IIconProvider`,
  `IGlobalSettingsProvider`, `ITempFileService`, `IEngineSessionProvider`, `IRawOpenPolicyService`, …), plus
  `ProcessRegistry`, `ExtensionManager`, `ExtensionHostManager`, `PlateSolveService`, `ThemeManager`,
  `ApplicationStorage.h`, and the file workflows (`FileWorkflowRunner`)
- `components/`, `widgets/`, `dialogs/` — reusable UI (`AnCardWidget`, `AnInfoBanner`, …)

### AfterNightProcesses (`src/AfterNightProcesses/`)

Every user-facing process. The repeating pattern per process is three files:
`XProcess.h/.cpp` (control logic, derives from `an::ui::TypedProcessControl<XParams>`) and
`XProcessUiBuilder.h` (an `an::ui::processes::XProcessUiElements` struct with `setupUi()` — the
hand-maintained replacement for `.ui` files). `TypedProcessControl` is required for any process with
execution parameters; a body - `executeTypedProcessImpl(source, destination, run, params, scope)` - reads a
`ProcessSource`, writes a `ProcessDestination` and reads no widget. `app/ProcessRegistryBuiltins.cpp` registers
descriptors into `ProcessRegistry`, and `app/ProcessLauncher` opens them. Each process family has its suite,
`Test_Processes<Family>`.

`processes/ImageIntegration/` is the large multi-stage stacking workflow: `model/` (frames, grouping, calibration
matching, `IntegrationError`), `workflow/` (manifest build/diff/hash, `ExecutionPlanner`, `WorkflowExecutor`,
progress, artifacts, cancellation) with `workflow/stages/` (Bias, Dark, Flat, LightsCalibration, LightsRegistration,
LightsAlignment, LightsNormalization, LightsStacking, LightsDrizzle), `persistence/` (SQLite project state, autosave,
presets), `reporting/` (the report model, `buildReportModel`, and the document written from it; read
`docs/dev/IMAGE_INTEGRATION_REPORT.md` first), and `tabs/`, `widgets/`, `controls/`, `dialogs/` for UI. `lite/` and
`ImageIntegrationLiteProcess.*` are the simplified front end only — shared behavior belongs in the full
model/workflow helpers and should be reused by Lite. Every generated image goes through `publishWorkflowImage`
(`workflow/WorkflowArtifactStamp.h`), and reuse is decided from the identity stamped in its header, never by re-reading
a payload: read `docs/dev/IMAGE_INTEGRATION_ARTIFACT_VALIDATION.md` before touching artifact validation or output
writing.

### AfterNightShellCore (`src/AfterNightShellCore/`)

The application without a window, `namespace an::ui::shell`: what every shell (a main window) needs and none owns.
`core/IShell.h` is the contract a shell implements, `core/ShellRegistry` the shells a run can make and
`core/ShellSelection` the one it makes (`--shell=<id>`, then `AFTERNIGHT_SHELL`, then the setting `interface/shell`,
then the default). `core/ApplicationCore` is what the application holds that is not a window - the persistence stores
(`openStores()` makes no widget), the folder last opened, the temporary and thumbnail folders, `services/` (the
listeners, the open process windows, the recent files and processes, the favourites; `DialogService`,
`FileDialogService`, `ProcessLaunchService`, `ExtensionService` - the installed extensions and their host sessions),
`views/ViewService` (the views and what the shell is told of them), `actions/` (`ActionCatalogue`, the 176 actions by
the ids of `ActionIds.h`, which a shell's window hosts while it lives; `ActionBindings`, what they do;
`ActionStateCoordinator`; `ProcessMenuModel`; `MenuTree`, the menu bar as data; `ViewMenuBuilder`, the view's and the
tab's menus), `commands/` (`CommandIndex`, every command the palette searches, with no widget, and its
providers), `readout/ReadoutController` (what the readout column and a task's compact readout show, measured on the
thread pool as a preview that never waits, never on the GUI thread), `projects/` (`ProjectDocument`, a project folder's
`project.anproj` read and written whole, `ProjectService`, the project that is open, its lock, the ones used
last and the guard asked before it is left, `ProjectHistoryBinder`, which keeps the undo history of a project's images
in its folder, `JobProjects`, which answers a job that asks for a project - an integration run with none open is
given one in its output folder - and `ProjectLayoutStore`, which keeps a project's workspaces and the images open in them and puts them
back when it is opened again: no dialog), `views/DockHooks` (the only setter of the dock library's process-wide
configuration and hooks, and where a saved layout is taken and applied) and
`views/DockLayoutOperations` (group, split, fit, lock, on a workspace or the only dock area), `views/WorkspaceModel`
(a shell's workspaces, no widget), `views/ViewChromeBinder` (a floating toolbar and a history strip
bound to a view whose toolbar is outside it), `services/WindowGeometryStore` and `services/FileDropHandler` -
and the receiver of the work threads
hand the GUI thread (`core/ApplicationEvents.h`); a unit of Controls is handed the actions as an `ActionLookup`
(`app/ActionLookup.h`) and never names the catalogue. `core/ApplicationSession` is the engine session the application
owns, and `shutDownApplication` the order it shuts down in. `main` makes the core before the shell and the shell over
it, and the shell is what the core's services answer through (`setShell`). It sits above Processes and below the
shell and the application; Controls and Processes never include it, it never includes a shell, the application or a
host, and no extension host links it (`check_consumer_layering.py`, `check_build_graph.py`). A case about one of its
classes lives in `Test_ShellCore`.

### AfterNightShellObservatory (`src/AfterNightShellObservatory/`)

The application's shell, `namespace an::ui::observatory`, drawn in the Observatory style profile: `ObservatoryWindow`
(QMainWindow) of regions sized from the density's metrics - `chrome/TopBar`, the rail (`AnIconRail`), the centre's
pages (`pages/HomePage`, Home, of Controls' Home parts; a `pages/WorkspacePage` each over the dock areas of the workspaces
`workspaces/WorkspaceHost` makes; `pages/IntegrationHubPage`, the Integration place, over Processes'
`IntegrationJobsModel`), the
column and `chrome/StatusLine` - implementing `IViewHost` and `IStatusDisplay`; `ObservatoryShell` behind `IShell`, and
`observatoryShellDescriptor()` how the application registers it (`observatory`; `--shell=observatory`). The rail selects
the places, the readout column follows the active view (`ReadoutController`), the status line writes the image's facts
(`widgets/ImageStatusTexts.h`) and the menu bar shows on Alt (`chrome/MenuBarOnAlt`, `interface/alwaysShowMenuBar`)
while every catalogue action is the window's own. It composes Controls' coordinators (`DialogOrchestrationCoordinator`,
`PersistenceCoordinator`, `AppLifecycleCoordinator`, …); every process opens as a task, a page of the centre
(`tasks/TaskPresenter`, `pages/TaskPage`). `projects/ProjectFlows` is what the window does about projects: the shell's
project actions, the top bar's switcher and its menu, what a project that cannot be opened is said as and the images
of one that were not found. A project's images close with it, and what it was left with is back when it is opened
again (`ProjectLayoutStore`). Nothing below the shell includes it (`SourceGuards.ShellsDoNotReachEachOther`), and
no source names the Classic style profile or includes a header that went with the classic shell of AfterNight 1.1
(`SourceGuards.NoClassicProfileIsLeft`). Its cases are in `Test_ShellObservatory`, over `ObservatoryWindowCase`, beside
the records of the interface (`data/*.txt`) and the cases of the settings pages and dialogs it opens; one of them,
`ShellUiInventory.MatchesTheRecord`, holds the user guide's record of the window's own controls
(`docs/user-guide/data/ui/shell/`, written by the case with `AFTERNIGHT_WRITE_SHELL_INVENTORY`).

### AfterNightApp (`src/AfterNightApp/`)

The executable: `main.cpp` calls `app/ApplicationMain`'s `runApplication`, which owns the `ApplicationSession` and the
`ApplicationCore`, registers the shells it can make (`registerApplicationShells`: `observatory`; a later shell registers
there) and runs them in `app/ApplicationStart`'s order - the stores, the shell chosen, the style, the core initialized and started (the context,
the session, the interface's settings, the extensions), the shell made and built (`startApplication`), shown
(`showApplication`), and
at the end its geometry kept and the application shut down (`stopApplication`). Put new logic in a coordinator or a
service, not in a shell's window.

### The extension hosts and the runtime backend

`src/AfterNightExtensionRuntimeBackend/` is the module the full host loads by name for a `runtime` extension: it owns
the session the host borrows through a capsule. `src/AfterNightExtensionHost/` opens no session of its own and is
heartbeat-supervised by the application; `src/AfterNightExtensionHostLite/` links only `src/AfterNightExtensionProtocol/`.

### Tests (`src/AfterNightTests/`)

One directory and one `Test_*` executable per area: the engine's direct suites (`Test_EngineCore`, `Test_EngineImage`,
`Test_EngineRuntime`, …), the consumer suites (`Test_Platform`, `Test_ConsumerRuntime`, `Test_AfterNightCLI`, the
`Test_Controls*` suites, the `Test_Processes*` families, `Test_ImageIntegration`, `Test_ProcessFramework`,
`Test_ShellCore`, `Test_ShellObservatory`, `Test_ShellParity`, `Test_AfterNightApp`, `Test_ExtensionHostNative`,
`Test_ExtensionRuntimeBackend`, `Test_ThemeSystem`, `Test_Persistence`, …), the `Fuzz_*` targets and the fixture
executables. `Test_ShellParity` runs what a person does in every registered shell (`ShellScenario.<Case>/observatory`,
over a `ShellDriver` per shell), and its `Capabilities.txt` names the cases that prove each capability of the interface,
held by `check_shell_capabilities.py`. Test inputs come from the fixture layers
under `src/AfterNightTests/fixtures/` (`common/`, `harness/`, `engine/`, held by `Test_FixtureNeutral` and
`Test_FixtureEngine`); the expectations under `fixtures/common/expectations/` are recorded reference expectations
that cannot be captured again, and a checked-in record is never regenerated ("The fixture layers" in
[docs/dev/guides/TESTING.md](docs/dev/guides/TESTING.md)).

## Conventions that bite

- **`(std::max)(a, b)` / `(std::min)(a, b)`** with parentheses around the name, everywhere under
  `src/` — otherwise the Windows SDK `min`/`max` macros expand the call. `SourceGuards.NoRawStdMinMaxCallsInSrc`
  in `Test_ImageIntegration` reads every C/C++ file under `src/`, so run it for a change anywhere there.
- **A number is read and spelled the same under every locale.** Qt sets the C library's locale from the
  environment on Unix: no source but the cases and the bench converts a floating number through it (`std::stod`,
  `strtod`, `atof`, a `printf`/`scanf` floating conversion, `std::to_string` of a double). A card's number goes through
  `parseNumericCard`, any other through `std::from_chars`; spell one with `std::to_chars`
  (`SourceGuards.NoNumberGoesThroughTheCLibrarysLocaleInSrc`).
- **The Windows build's warnings are clang-cl's `-Wall`.** Its `/W3` means `-Wall` under `-Werror`, a stricter set than
  the Linux build's: an unused function, variable or lambda capture fails the Windows build. A constant a lambda
  reads without capturing is made `static constexpr` rather than dropped from the capture list (MSVC refuses the
  bare use, C3493).
- **Verdigris, not moc**: use `W_OBJECT`, `W_SIGNAL`, `W_SLOT` instead of `Q_OBJECT`.
- **State what new samples start as.** An `ImageStorage` is created with a stated `StorageInitialization`, never an
  assumed one: ask for zeroed storage when a buffer is accumulated into or only partly covered. Uninitialised pixels
  once produced a comet stack wrong in ~50% of runs with a bit-identical wrong value, reproducible only with the heap
  deliberately poisoned.
- **A FITS header is complete before its payload.** The engine's FITS writer
  (`src/AfterNightEngine/src/io/fits/FitsWrite.cpp`) hands OpenFITS the whole header - the scaling cards among the
  structural ones the library writes from the image's description - before the first sample, so the payload is
  written once, in order, and never moved; a card added after the data would move the entire payload (258 ms per
  178 MB frame, measured when CFITSIO wrote the files). No card is ever written late, and a test that truncates a
  FITS file to its header must locate the `END` card instead of assuming one 2880-byte block.
- **Work runs on the thread pool and lands on the GUI thread.** The GUI thread never waits for a worker, an admission
  or the history; a result is shown only when its `CommitTicket` still commits; a run's other images are leased before
  it is admitted. See AGENTS.md, "Threads, requests and publication".
- **Record an edit before the view shows it, and never wait for the history on the GUI thread.** A history step is
  a copy taken under a lease when it is registered, admitted against the session's pending-snapshot allowance and
  written as an image snapshot; a restore is a new asset. An edit of a view goes through `ImageViewControl::editImage`,
  whose worker runs the history's `editPreparation` (what it replaces written, its copy admitted) before the GUI thread
  records it with `registerEditBeforePublishing` and shows it only when that returns true - Apply Stretch
  (`controls/AutostretchApply.h`) is the model; `registerShownState` is for a state a process already showed. Never
  write the shown image in place: other threads read it.
- **No QSS.** `setStyleSheet()` is forbidden project-wide (`SourceGuards.NoStyleSheetsInSrc`). No hardcoded
  colors/spacing/radii/fonts —
  resolve through `an::ui::tokens()`, and call it *inside* `paintEvent()` (never cache it in the
  constructor) so theme switches apply; across the interface the guards
  `SourceGuards.NoLookLiteralsInShellsAndComponents` and `.TokensAreNotCachedInConstructors` hold both, but in the
  older sources each names as keeping 1.1's look - a new source is never one of them. Read
  `docs/dev/THEME_SYSTEM.md` before touching UI.
- **Naming**: PascalCase is the convention for all new code — PascalCase types and enumerators,
  camelCase methods/locals, `m_` members, `k`-prefixed constants, PascalCase files. Add no new snake_case public API
  anywhere. A library with its own `.clang-tidy` (the engine, its adapters, the platform and consumer runtime
  libraries, the CLI, the shell core, Controls' `session/`) enforces the table. New framework/control classes go in
  `namespace an::ui`, new process UI builders in `namespace an::ui::processes`, the shell core's classes in
  `namespace an::ui::shell`. The engine lives in `namespace an`. Do not retro-namespace existing classes.
- **No planning-artifact references in code.** No reference to a unit of *work* under `src/` or in
  the CMake files — comments and test failure messages included. That covers work-unit IDs of any
  shape (`Task 1.3`, `Phase 2`, `Step 3 of the redesign`, `Milestone 2`, `Iteration 5`, `Sprint 14`,
  `Wave 1`, `Epic`), document coordinates (`section 10.7`, `§8.13`,
  `Appendix C`, plan filenames), registry IDs (`C06`, `decision 3.5.18`, `ADR-12`, `REQ-7`), and
  tracker handles (issue/PR numbers, ticket keys, branch names). **The ban is on the reference, not
  the vocabulary**: `LightsStackingStage`, a "phase" of a pipeline, a loop "iteration", and
  `// Step 1:` narrating a function's own algorithm are all fine; "removed as part of Task 4.2" is
  not. Test: if archiving the plan would make the sentence meaningless, it does not belong in code.
  State the reason, not the citation, and for forward references say what is missing rather than
  which work unit will add it. Tooling that parses a plan document as input (`build/scripts/tools/`) is exempt.
  See AGENTS.md.
- **Logging**: the `LOG_*` macros of `<AfterNightPlatform/Logging.h>` (`LOG_ERROR`/`LOG_WARNING`/`LOG_INFO`/
  `LOG_DEBUG`/`LOG_TRACE`); never print to stdout/stderr. The logger's controls are `an::platform::`
  functions (`isLoggingInitialized`, `initializeLogging`, …).
- **Parallelism**: in the engine, through `Runtime/TaskScheduler.h` under the operation's grant
  (`tbb::global_control` is refused); in the product, heavy work runs as engine operations inside an admitted
  `OperationScope`. Never touch UI from workers.
- **Extension host**: `AfterNightExtensionHost` is heartbeat-supervised by the main app — never block
  its event loop (no `QDialog::exec()`, no static `QFileDialog::get*()`, no synchronous waits).
- **Line endings**: every AfterNight-owned text file uses CRLF, even when created or edited on Linux.
  Linux-exclusive files may use LF; shell scripts executed on Linux (`installer/linux_packager.sh`, the templates
  under `cmake/templates/`) must use LF. Preserve upstream endings under `3rdparty/**` and in Git submodules. Mixed
  line endings are forbidden. See the mandatory policy in `AGENTS.md` for the current Linux script paths.
- **Licence headers**: every `.h`, `.hpp`, `.cpp`, `.c`, `.inl` and `.py` AfterNight owns opens with
  `// SPDX-License-Identifier: GPL-3.0-or-later` and `// SPDX-FileCopyrightText: <year> <author>` (`#` in Python) -
  `Apache-2.0` on the protocol boundary (`src/AfterNightExtensionProtocol/`, `src/AfterNightExtensionHostLite/` and
  the protocol half of `python/modules/afternight/`), and after the upstream notice in a derived file.
  `check_license_headers.py` holds it; `--apply` inserts a missing header.
- **Generic controls**: app-side controls built to serve an extension's UI must stay generic — no
  class, file, or object names derived from a specific extension or process.
- **Tests must never write into the production storage tree** (`%LOCALAPPDATA%\AfterNight\` and the
  Linux equivalents). Own a `QTemporaryDir` / temp root, set `AFTERNIGHT_TEST_STORAGE_ROOT` before
  constructing `QApplication`, resolve paths via `app/ApplicationStorage.h`, and clean up on both
  success and failure.
- **Interface settings are a file, never the registry.** Product code reads and writes them through
  `an::ui::applicationSettings()` (`app/ApplicationStorage.h`), an INI file under the application's local data; a
  default `QSettings` or one named by organization and application is the native store - the registry on Windows -
  which no test storage root redirects. `SourceGuards.NoDefaultQSettingsInSrc` fails a `QSettings` made anywhere else.
- **A new static, namespace-scope object or singleton in product code** needs an entry in
  `build/scripts/tools/consumer_state.txt` (`check_consumer_state.py`); in the engine, one in
  `check_process_state.py`'s table.
- **Credit every derived work in the file itself.** Code copied, translated or ported from another project carries in
  its module comment, in the header *and* the implementation: the upstream work and version with a URL, the authors,
  the upstream copyright line verbatim, the licence and that the file is a derived work distributed under it, and
  what is upstream's versus AfterNight's. The notice travels with the logic when the code moves or is rewritten. Check
  compatibility first: no GPL-2.0-only, no source without a licence, nothing GPL behind the Apache-2.0 protocol
  boundary. Beside the file: a `docs/dev/*_PROVENANCE.md` note; for engine code a `ported` record in
  `build/scripts/tools/dependencies.txt` whose marker is the copyright line, which `check_dependency_provenance.py`
  enforces; and the About dialog's licence credit, held by `Test_ControlsDialogs`. Licence and copyright text is not a
  planning reference. See AGENTS.md, "Credit for derived code".
- **The interface's records are edited, never regenerated.** The actions, menus, shortcuts, process registry, the
  shape of every process window, the pages of Image Integration and the Session Console's toolbar are held to text
  records beside `Test_ShellObservatory`, `Test_ProcessFramework` and `Test_ImageIntegration` (`data/*.txt`). A change that
  means to move one edits its entry in the same diff; see "The interface's records" in
  [docs/dev/guides/TESTING.md](docs/dev/guides/TESTING.md).
- **TDD is mandatory** for new features (failing test first), and bug fixes need a regression test.

## Documentation

[docs/dev/README.md](docs/dev/README.md) indexes the developer notes in `docs/dev/` (theme system, crash
symbolication, extension host modes, ImageIntegration artifact validation, SPCC and catalog maintenance, provenance
notes, user-guide authoring). The engine's guides and the product guide are in
`docs/dev/guides/`, which also hold each area's design reasons. End-user docs live in
`docs/user-guide/` (MkDocs with the guide's own theme) and build with
`python build/scripts/tools/build_user_guide.py`.

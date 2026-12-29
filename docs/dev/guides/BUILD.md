# Building

How AfterNight - the engine, its adapters, the product and every suite - is built on Windows and Linux, what the
options change, and what the build graph is held to. The repository-wide instructions are in `AGENTS.md` and
`BUILD.md`; this page is the build's own description.

## Platforms, toolchains and trees

The build is CMake with Ninja. Every tree is configured and built through a preset of `CMakePresets.json`, one build
tree per preset under `build/cmake/<preset>` - its objects, import libraries and Ninja's files - and its binaries,
with everything they load at run time, in its runnable tree, `bin/<tag>/<config>`:

| Preset | Compiler | Runnable tree |
|---|---|---|
| `clang-cl-release`, `clang-cl-debug` | clang-cl, lld-link, llvm-lib (Visual Studio 2026's LLVM) | `bin/clang-cl/<config>` |
| `msvc-release`, `msvc-debug` | cl, link | `bin/msvc/<config>` |
| `linux-release`, `linux-debug` | clang, clang++ | `bin/clang/<config>` |
| `msvc-asan` | cl with the address sanitizer, Release | `bin/msvc-asan/release` |
| `linux-asan`, `linux-tsan`, `linux-fuzz` | clang with the address and undefined-behaviour sanitizers, ThreadSanitizer, or libFuzzer's coverage; Release | `bin/clang-asan/release`, `bin/clang-tsan/release`, `bin/clang-fuzz/release` |

clang-cl ships on Windows because it was measured faster - the engine's algorithm groups by about 11% in the geometric
mean, the Image Integration workflow by about 10%, a clean build of the product and its suites by 16% - and because one
compiler family on both platforms keeps one set of diagnostics. The dependencies are the Microsoft-built binaries under
either Windows toolchain. The clang-cl tree states what Visual Studio's ClangCL toolset leaves out: Release link-time
optimization of the engine (`-flto=thin`, which lld-link completes), no floating-point contraction in any target, and
precompiled headers built without instantiating templates into them, which a clang-cl defect with Microsoft's
`<future>` needs.

The Microsoft compiler's trees are the optional toolchain's, kept buildable beside the shipping one so that a change
only one Windows compiler refuses is found: `cmake --workflow --preset msvc-release` builds the whole product with
`cl` and `link` - without a warning under `/W3 /WX` and the conformance mode Qt's package asks of that compiler alone
(`/permissive-`) - and runs every suite with the clang-cl tree's cases. Two cases skip there alone, by design: they
compare a kernel's AVX-512 row with its other rows (`StretchTest.MidtonesTransferCompiledRowIsTheSameOnEveryInstructionSet`,
`DemosaicConformanceTest.Avx512SkylakeExecutesEveryEstimateWhenBuildAndHostOfferIt`), and the vector library compiles
its AVX-512 targets under clang-cl and not under the Microsoft compiler.

```text
build\scripts\vsenv.cmd cmake --preset clang-cl-release
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release
build\scripts\vsenv.cmd cmake --workflow --preset clang-cl-release
```

The workflow of a configure preset - `clang-cl-release`, `clang-cl-debug`, `msvc-release`, `linux-release` and
`linux-debug` - configures its tree, builds everything with its deployment and runs every suite, in one command.
`vsenv.cmd` runs one command in Visual Studio's developer environment with Visual Studio's own CMake (4.2 or later),
Ninja and LLVM first on the path; Visual Studio and VS Code open the folder and read the presets themselves. On Linux
the presets are run as they are, with Clang and a CMake of 4.2 or later first on the path: Ubuntu 26.04's own package,
4.2.3, is enough, and a distribution with an older one needs Kitware's release ahead of it. 4.2 is the minimum because
it is the first release whose File API states the libraries a target links itself, not only the ones it ends up with,
which the isolation checks read. On Linux the debug information of a Release binary the product ships, a record of the
registry's `main` workspace, is split into `<binary>.debug` beside it; a suite, a fuzz target and the benchmark layer
keep theirs.

Pull requests to `main` run `.github/workflows/ci.yml`: the format check over the complete changed C/C++ files under
`src/`, and the Windows and Linux builds with every `Test_*` suite, the checks and the tools' tests. A change to
documentation alone, the user guide's check and the script that takes its pictures with it, builds nothing. The
campaigns in [TESTING.md](TESTING.md) run locally.

## The short loop

The engine loop is one command, or two:

```text
build\scripts\vsenv.cmd cmake --workflow --preset engine-clang-cl-release
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release-engine
build\scripts\vsenv.cmd ctest --preset clang-cl-release-engine
```

```text
cmake --workflow --preset engine-linux-release
```

The build preset builds the engine, its adapters, the benchmark layer, the engine's suites and fuzz targets, and
deploys what they load (the target `runtime-engine`); the test preset runs the suites labelled `engine`.
`GTEST_FILTER` in the environment narrows a suite's cases. Ninja builds every target it is asked for and only what is
out of date, and it schedules every target's units at once. A change to the engine alone does not need a full product
build: the isolation invariants below keep the product graph unaffected, and the whole tree's workflow is what a change
that touches the product builds. Sources are globbed, so the next build picks up a new file by configuring the tree
again by itself - except in an isolated suite, which compiles only its list in
`build/scripts/tools/isolated_sources.txt`.

Release is the per-change configuration. Debug is built for a change to a public layout, the ABI or the build itself.

## Options

Each is a cache variable a configure reads: `-D<option>=ON` or `OFF` on the configure's command line, kept in the tree
until a configure changes it.

| Option | Default | Effect |
|---|---|---|
| `AFTERNIGHT_PYTHON` | `ON` | `OFF` builds the Python adapter without Python: it reports itself absent and refuses every call |
| `AFTERNIGHT_RAWSPEED` | `ON` | `OFF` builds without the private RawSpeed decoder, leaving LibRaw's own, and deploys none of the private RAW stack |
| `AFTERNIGHT_OPENCL` | `OFF` | `ON` adds the opt-in device backend and its one suite, on Windows alone; needs `bootstrap.py --opencl` first |
| `AFTERNIGHT_REQUIRE_DOCS` | `OFF` | `ON`, a release's, makes the installers refuse to be made without the user guide's site |
| `AFTERNIGHT_SANITIZE`, `AFTERNIGHT_FUZZ` | none | The instrumentation of a tree, which the instrumented presets set: `address`, `thread`, or the libFuzzer generation |

Switching a tree in or out of an option needs a configure and a build; an instrumented tree is a preset of its own,
with build and runnable trees of its own, so an ordinary build cannot mix with it.

## Environment switches

These are read when a tool or a suite runs.

| Switch | Effect |
|---|---|
| `AFTERNIGHT_COMPILER_LAUNCHER=<program>` | A compiler cache every preset puts in front of the compiler (sccache, ccache); continuous integration names one |
| `AFTERNIGHT_TOOLCHAIN=msvc` | The tools that read a Windows runnable tree read `bin/msvc` rather than `bin/clang-cl` |
| `AFTERNIGHT_TEST_RESULTS_DIR=<directory>` | Where the suites' launcher writes each executable's gtest JSON report |
| `AFTERNIGHT_SKIP_RECORDS=<ids>` | Behaviour records `Test_ProcessesSpatial` leaves out, by id and separated by spaces, each noted in its report |

A sweep leaves suites out with CTest's own `-E <regex>`.

## How the build is made

- **The registry stays the authority.** `cmake/AfterNightRegistry.cmake` reads `consumer_targets.txt` and
  `isolated_sources.txt`, and `an_library` makes a target from its record: its kind
  (refused when it differs), its binary's name, and the targets its record depends on, linked privately - a library
  passes another on to its consumers only when one of its published headers exposes it. A target with no record, an
  opt-in record made without its option, `AFTERNIGHT_PRODUCT_ENGINE` and an instrumentation no tree can be made for are
  refused; both files are configure dependencies. `build/scripts/tools/cmake_registry_test.py` holds the module.
- **The compile contract is stated, not inherited.** `cmake/AfterNightFlagsInit.cmake` empties CMake's own flag
  strings, and `cmake/AfterNightToolchain.cmake` states every option per toolchain and configuration - including what a Windows toolchain is given
  without asking - because a flag lost or gained changes rounding, layout or
  inlining in ways no suite may cover. Release embeds debug information in the objects (`/Z7`), so no compile shares a
  program database.
- **A dependency is an imported target.** `cmake/AfterNightDependencies.cmake` is the only file that names where a
  dependency lives or what its library file is called, and a third-party library's headers are system include
  directories, so a warning inside another project's header fails no build.
- **The ports come from vcpkg manifests.** `vcpkg.json` at the root declares every port the build links, for both
  platforms - OpenFITS and OpenXISF among them, as overlay ports of their published releases - and
  `vcpkg-configuration.json` pins the registry to the vcpkg submodule's commit and names the repository's overlay ports
  and triplets. Its tree is
  `vcpkg_installed/<triplet>`. The private RAW stack has a manifest of its own, `build/vcpkg/raw/vcpkg.json`, for its own
  static triplet, and the OpenCL proof backend's SDK one more, `build/vcpkg/opencl/vcpkg.json`, which no default
  install reads; each is installed into the tree beside it, because vcpkg installs one manifest into one triplet and a
  second manifest installed into a tree removes what the first put there. Configure installs nothing:
  `build/scripts/tools/bootstrap.py` fills the trees (below). `check_dependency_provenance.py` holds the register to the manifests: a port a
  manifest names is recorded, or declared outside the register's scope (an `outside` record), and the feature set a
  manifest asks of a port is one a record names.
- **One command makes a machine ready to configure.** `python build/scripts/tools/bootstrap.py` installs every
  dependency the CMake build reads where it reads it, and checks the tools it runs; `--dry-run` prints what it would
  run. Its steps, each of which can be named alone: `--system` (Linux: the distribution packages), `--vcpkg` (the
  vcpkg tool when it is not the release the submodule names, then the root manifest for the host's triplet or the one
  `--triplet` names), `--raw` (the RAW manifest, with Visual Studio's clang-cl on Windows and clang-21 on Linux),
  `--opencl` (Windows, never by default), `--qt` (Qt with a pinned aqtinstall), `--python` (the bundled runtime from
  python-build-standalone, its archive refused unless its SHA-256 is the pinned one, with the pinned packages and
  PySide6; on Windows the standard library packed as `python/python<version>.zip`), `--tsan-onetbb` (Linux, never by
  default: the oneTBB the installed headers declare, built with ThreadSanitizer into `build/tsan-onetbb`) and `--tools`
  (CMake at the presets' minimum, Ninja, the compilers, clang-format of the pinned major and Inno Setup on Windows; on
  Linux it installs clang-format, clang-tidy and Doxygen where they are missing, and the pinned appimagetool and
  AppImage runtime where either is missing or its SHA-256 is not the pinned one's, as an appimagetool an earlier
  packager downloaded is not). With none named it runs all but `--opencl` and `--tsan-onetbb`, and a step whose
  result is there at its versions does nothing. Every version outside vcpkg is written once, in `build/versions.json`,
  which the bootstrap, the CMake build (Qt's) and `product_measurement.py` read.
- **Qt through its own package; the docking framework in the tree.** Qt's modules are the targets of Qt's CMake
  package, found in the repository's Qt alone at the version `build/versions.json` names, so a target takes Qt's
  include directories, its definitions - `QT_NO_DEBUG` outside Debug among them, so `Q_ASSERT` is compiled out of
  Release as Qt intends - and what Qt asks of a compiler from them, the Microsoft compiler's conformance mode
  (`/permissive-`) among it, and on Linux position-independent code. One thing of the package is taken back: on Linux
  Qt Gui names the system's OpenGL libraries, libOpenGL and libGLX, in its link interface (`WrapOpenGL::WrapOpenGL`)
  for a program that calls OpenGL itself; the product calls none and `libQt6Gui` needs neither, so a binary that linked
  them would need two libraries of the system Qt does not. `an_qt_resources` compiles a resource collection into its
  target, and `an_precompiled_header` gives a library its precompiled header, which the resource compiler's unit is
  compiled through as well. KDDockWidgets is built in the tree from its submodule by its own CMake definition
  (`cmake/third_party/kddockwidgets.cmake`, its options pinned there), as `an::kddockwidgets`, with the compiler of the
  tree; a consumer includes its headers by the paths of its source tree (`kddockwidgets/qtwidgets/views/View.h`), which
  its installed tree keeps as well. On Windows its library goes beside the first-party binaries. On Linux it is built
  into a folder of the build tree that holds it alone and deployed, with its links, into the runnable tree's
  `bin/<toolchain>/<configuration>/lib/`: CMake orders the folders a link searches for what a linked library needs by the files each folder holds, and lib/
  holds the deployment's copies, so a link that read the library from there would be written one way before the first
  deployment and another after it. Its target is in the folder `third-party`, by which the checks read it as an
  external library rather than a target of the registry.
- **An isolated suite is made from its list alone.** `an_isolated_suite` makes a test executable whose record names a
  list in `isolated_sources.txt` from that list and nothing else: its units of the platform and its stubs, each
  compiled once; its include directories, then the published headers of the class's engine; its definitions after
  `AFTERNIGHT_TESTS`; and what it names - a registry library for its binary alone (`$<LINK_ONLY:...>`), so nothing a
  library hands its consumers reaches the suite unnamed, an external library and a Qt module through their imported
  targets - then the test framework. `consumer_targets.py` refuses a unit a list names twice.
- **Objects are linked in one order.** `an_order_sources` orders every target's sources - on Windows by their paths,
  byte by byte, a resource script first; on Linux by the objects' names - the units Qt's resource compiler writes
  among them. A program's static objects are made in the order its objects are linked, and a test framework registers
  its cases and runs them in that order, so a different order runs the same cases differently.
- **What a suite runs, it builds.** A suite names with `RUNS` the programs and modules it starts or loads at run time,
  which are built before it: both extension hosts, the runtime backend and the style plugin for the process framework's
  and the Observatory shell's suites, which start a host; the runtime backend for its driver and the full host's native
  suite; the style plugin for the widgets' and the theme's; the command-line tool for its suite; the benchmark runner
  for the fixture bridge; and the external tools' suite, the stand-in the Observatory shell's suite points the product
  at. A stale host or plugin can no longer be tested by accident.
- **An instrumented tree is a preset of its own.** `msvc-asan`, `linux-asan`, `linux-tsan` and `linux-fuzz` set
  `AFTERNIGHT_SANITIZE` (`address`, `thread`) or `AFTERNIGHT_FUZZ`, and `cmake/AfterNightSanitizers.cmake` instruments
  every first-party target the tree makes but the OpenCL proof backend, since an instrumented suite in front of an
  ordinary library would cover none of it; third-party code is not instrumented. Each has its own build and runnable
  trees (`bin/msvc-asan`, `bin/clang-asan`, `bin/clang-tsan`, `bin/clang-fuzz`), so nothing goes stale between
  instrumentations, and the configure records the
  instrumentation beside the binaries (`.engine-instrumentation`), which the deployment check and the campaign runners
  read. The Windows address sanitizer is the Microsoft compiler's, the build the sanitizer matrix's Windows rows were
  proved with, whose runtime the campaign runner finds beside the tree's compiler and puts on the binaries' path (the
  deployment leaves it to the run, the manifest's `provided`), and a clang-cl tree refuses it. Link-time code generation
  is off; the Microsoft compiler's tree writes the larger object format (`/bigobj`), since the instrumentation adds
  sections to every object and a unit of the process framework's suite passes what the default holds; and its platform
  library leaves its containers unannotated, because it links Crashpad's static libraries, built without the sanitizer.
  A thread tree finds the oneTBB `bootstrap.py --tsan-onetbb` instruments (`AN_TSAN_ONETBB_DIR`,
  `build/tsan-onetbb` in the preset) and refuses to configure without it. The libFuzzer tree counts coverage in every
  library and suite and links each fuzz target with libFuzzer's main in place of the standalone driver
  (`an_libfuzzer_target`). Each has a build preset, an `-engine` one, and a `-checks` test preset, and no sweep: its
  suites are run by `run_sanitizer_campaign.py`, which reads the tree that builds into the configuration's
  instrumented runnable tree, and `run_fuzz_campaign.py --libfuzzer --cmake build/cmake/linux-fuzz`; both apply the
  matrix's options and refuse a binary that carries no instrumentation.
- **The options are the build's switches.** `AFTERNIGHT_OPENCL` is off unless a configure asks for it:
  `-DAFTERNIGHT_OPENCL=ON` makes the OpenCL proof backend and its suite, on Windows alone, and nothing else.
  `check_gpu_backend_optionality.py` holds it: the root `CMakeLists.txt` declares the option `OFF`, the registry records
  the two as `opt-in`, the bootstrap installs the SDK by no default step, and every configured tree makes both when its
  cache says it was configured with the option and neither otherwise. The RAW qualification's tools
  (`build/scripts/tools/rawspeed/`) have presets of their own beside their project, one per platform, configuration and
  decoder - `windows-release`, `windows-native-debug`, `linux-release`, ... - each built against the engine of the tree
  of its configuration and installed into that tree's runnable directory, and a `linux-asan` preset for the boundary's
  regression under the sanitizers, which `build/scripts/tools/rawspeed/sanitize.py` builds over the instrumented private
  packages and runs; its README says how.
- **Every suite is a CTest test.** `cmake/AfterNightTesting.cmake` registers each test executable from its record, run
  through `build/scripts/tools/run_suite.py` with the labels `product`, `engine` and `slow`; "CTest" in
  [TESTING.md](TESTING.md) says what the launcher does around a suite and which presets run which suites.
- **The checks and the tools' tests are CTest tests.** `cmake/AfterNightChecks.cmake` registers every check of
  [LOCAL_VALIDATION.md](../LOCAL_VALIDATION.md)'s common list that answers in seconds, labelled `checks`, with the
  list's arguments and this tree's runnable directory where the list names one, and every `*_test.py` under
  `build/scripts/tools`, labelled `tools` - one that imports NumPy under the bundled interpreter where the one on the
  path has none; `build\scripts\vsenv.cmd ctest --preset clang-cl-release-checks` and
  `ctest --preset clang-cl-release-tools` run them, and the test preset of every suite runs neither.
- **One formatter, as continuous integration checks.** `python build/scripts/tools/format_changed.py [--apply] [<base>]`
  checks, or with `--apply` formats, every C and C++ file under `src/` the working tree adds, copies, modifies or renames
  against the base (`CLANG_FORMAT_BASE`, else `origin/main`), and every untracked one, each whole - the hosted check's
  rule: a check of the changed lines alone passes a change the hosted check fails on lines nobody touched.
  A file keeps its line endings: the check compares lines whatever their endings, as a checkout writes every source with
  CRLF, and `--apply` writes CRLF where the file had them and LF otherwise. It runs the clang-format of the major
  `build/versions.json` pins where it finds one, and says when it runs another. CTest runs it as the test
  `format.changed`, labelled `format` and in no preset, since it reads the change rather than the tree:
  `ctest --test-dir build/cmake/<preset> -L format`.
- **Continuous integration runs the presets.** The hosted workflows build, test, check and package through presets of
  their own: `ci-windows`, `ci-linux` and `ci-msvc` are `clang-cl-release`, `linux-release` and `msvc-release` with
  the release-only vcpkg triplet (`x64-windows-release`, `x64-linux-release`) and, for the two that ship, a compiler
  cache in front of the compiler - sccache on Windows, ccache on Linux, each in a directory the workflow keeps in the
  Actions cache, which the objects' embedded debug information (`/Z7`) lets it serve. Their test presets run the
  suites two at a time, as a runner's four processors and the suites' own thread pools allow, with a JUnit report
  beside the tree, and the checks and the tools' tests; the workflow presets of the same names chain them, and the
  workflows run their steps one at a time, so a dispatch can leave suites out (`ctest -E`). `ci-msvc` builds the
  Microsoft compiler's whole tree and runs the engine's suites in a workflow of its own, `build-windows-msvc.yml`,
  once a week on `main` and on request: nothing that ships comes from it, so a change only that compiler refuses may
  wait a week to be found, and it keeps no compiler cache, whose 1.4 GB a run the repository's 10 GB of caches have no
  room for. The dependencies come from `bootstrap.py` alone - its `--vcpkg --raw` with the release-only triplet,
  `--qt`, `--python` and, on Linux, `--system` - each tree cached under a key of what installs it, and
  `bootstrap.py --tools` checks the toolchain before a build. Locally a compiler cache is optional:
  `AFTERNIGHT_COMPILER_LAUNCHER` in the environment names one for every preset.

## What the build graph is held to

`build/scripts/tools/check_build_graph.py` reads every configured tree and fails when:

- a target the target registry (`build/scripts/tools/consumer_targets.txt`) declares is not made, or one is made that
  it does not declare;
- a target reaches the engine, through its libraries, its headers or its sources, when its registry
  class excludes it - the engine-neutral benchmark and fixture layers, the Lite host, the protocol and
  platform libraries among them - or reaches more of the product than its rules allow;
- anything but `Test_EnginePythonAdapter` links the optional adapter, or the engine links the adapter or
  the library it adapts;
- a target other than the opt-in backend and its suite reaches a GPU SDK;
- two targets, or two trees, write the same binary, symbol file or object directory;
- a target is compiled at an instruction set above the packaged floor, or leaves implicit fused
  multiply-add on;
- any target on the engine's side of the workspace compiles through a precompiled header or a forced
  include.

Its companions read what a graph cannot see: `check_include_layers.py` (which layer may include which library),
`check_header_architecture.py` (header size and the empty explicit-instantiation register) and `check_budgets.py`
(include counts, compile time and per-instruction-set object size per unit, per host, against
`docs/dev/budgets.json`).

- **The checks read every configured tree.** `build/scripts/tools/build_graph.py` reads a tree under `build/cmake`
  into the model the checks hold a build to - from its File API reply, which every configure writes
  because `cmake/AfterNightChecks.cmake` asks for it with `cmake_file_api(QUERY)`, and from its compile database, for
  what each unit is really compiled with - so `check_build_graph.py`, `consumer_targets.py check`,
  `check_deployed_runtimes.py`, `check_dependency_provenance.py` and the campaign runners' `--check` read every
  configured tree. A tree has no workspaces: each target is in the one its registry record names, and
  each workspace expects the active records of it but those still pending. A tree configured before an input of its
  configure changed - a definition, a module, the registry - is stale, and is skipped and named with its preset until
  it is configured again, which its next build does. No first-party target passes a first-party library on to what links it,
  since a `PUBLIC` link would put that library on every consumer's command lines without a line of theirs saying so.
  The registry's runner rule reads what CTest lists for the tree: every suite it builds is one test, run through the
  launcher beside its binary, labelled as its record says.

The model these checks read is `build/scripts/tools/build_graph.py`'s: a target per target of the tree - what it
links, includes, defines and compiles, what it builds after, what it writes - read from the tree's File API reply and
its compile database, and the rule that tells a current tree from a stale one.

## Deployment and packaging

- **One step deploys what a tree loads.** `runtime`, which `all` includes, and `runtime-engine` run
  `build/scripts/tools/deploy_runtime.py` over a manifest the configure writes (`cmake/AfterNightRuntime.cmake`):
  - the run-time libraries of the imported targets the binaries link, the private RAW runtime through
    `deploy_raw_deps.py`'s checked walk, and on Windows every library a binary imports from vcpkg's, OpenFITS's or
    OpenXISF's folders, read from the import tables - an import that nothing holds fails the step;
  - what a target declares it loads (`an_runtime_files`): Crashpad's handler, the extensions (`extensions/`), and the
    bundled Python runtime (`an_python_runtime`, on every target that embeds or starts the interpreter) - its libraries
    and interpreters beside the binaries and `PythonLib`, its extension modules and packages with the extension SDK;
  - Qt: on Windows by `windeployqt`, run once over the binaries that import it, with the `qminimal` and `qoffscreen`
    platforms the suites start on - a Qt library a target links but no binary imports is not deployed - and on Linux its
    libraries (Qt Test among them) into lib/, its plugins into the runnable tree's plugins folder, and `qt.conf`;
  - on Windows the Visual C++ runtime from the toolset's redistributable (`VCToolsRedistDir`), the release runtime's
    six libraries, or in a Debug tree the three the bundled Python loads;
  - on Linux the libraries the loader resolves for the application, the engine, the platform and protocol libraries,
    Crashpad's handler, the plugins and what lib/ holds, found through the build's Qt first and copied into lib/
    (not the C runtime's own), the launcher written from `cmake/templates/run_AfterNight.sh.in`, the desktop entry and
    the icons; and nothing at all while a program of the runnable tree runs.

  A folder a deployment owns - `PythonLib`, `extensions`, and on Linux lib/ and the plugins folder - is replaced
  whole: what its sources no longer hold is removed, while a folder the engine loop's deployment copies into is never
  swept, since the whole tree's owns it. Only what changed is copied, and a copy that fails fails the step; a library
  the tree builds is held where it is built, whether a record of the registry made it or a third-party project built in
  the tree did. A program a binary starts is declared as one (`an_runtime_files(... PROGRAMS ...)`) and deployed
  executable whatever its installed copy's mode: vcpkg installs Crashpad's Linux handler without its execute bit.
- **The installers are a target.** `installers` (`cmake/AfterNightPackaging.cmake`), which `all` leaves out, first runs
  `check_installer_payload.py` and `render_installer_artwork.py --check`, then makes the packages from the tree's
  deployed runnable directory into `installer/`: on Windows both installers, by Inno Setup's compiler over
  `installer/win_installer.iss`, the one for an account and, with `/DADMIN`, the one for every account; on Linux the
  AppImage, by `installer/linux_packager.sh`. `cmake --workflow --preset clang-cl-release-installers` (or
  `linux-release-installers`) configures, builds, runs every suite and then packages. Neither packager states the
  product's version or the tree it packages: the target hands each the project's version, which the root
  `CMakeLists.txt` reads from `kProductVersion`, the one place the application states it, and the runnable tree - so the
  window, the log, the crash reports and the package that installs them cannot name different releases - and the
  AppImage is made by the appimagetool the bootstrap pins, with the runtime it pins beside it (`--runtime-file`;
  handed none, appimagetool downloads the newest of the day unchecked). Only a Release tree that carries no
  instrumentation ships; without Inno Setup at the minimum `build/versions.json` names, the target says what to
  install. A release configures with `-DAFTERNIGHT_REQUIRE_DOCS=ON`, under which a missing user guide stops both
  packagers. `user-guide` builds the guide they carry with `build/scripts/tools/build_user_guide.py`: MkDocs,
  strictly, in `docs/user-guide/.venv` with the guide's hashed requirements, into `docs/user-guide/site`.

Every configure removes what a target the registry no longer builds left in the runnable trees
(`active_targets.py invalidate`): left in place, its binary would pass for current. `check_deployed_runtimes.py
--binaries <dir>` reads a runnable directory against the configured tree that builds into it: every binary the graph
places there is present with the symbol file its configuration produces, no two names differ only in case, and no
binary of this product is left there that no target makes any more. On Linux a binary that links Qt finds it through
one run path, lib/ beside it, so the check also holds every Qt library a binary there needs to be in lib/ - Qt
Test among them, which the deployment places there for the suites alone - and every library a binary the product ships
needs, and what that loads, to resolve in the deployment or the system.

Nothing ships because it was built beside the product. Both installers copy the deployed directory minus patterns, and
`check_installer_payload.py` holds those patterns to everything that lands there that is not the product: the Python
adapter, the opt-in backend, the benchmark runners, the fuzz registry, the build record, the RAW qualification tools,
the library parity suite's reference libraries and, on Linux, Qt Test.

## Formatting and warnings

The engine builds with zero warnings under clang-cl's `-Wall` and `/WX` on Windows, under the Microsoft compiler's
`/W3 /WX` when that tree is built, and under `-Werror` on Linux, in both configurations. clang-format 22 is the pinned
formatter, and `python build/scripts/tools/format_changed.py [--apply] [<base>]` checks or formats the changed files
whole. Every file this engine owns uses CRLF line endings, except shell scripts that run on Linux.

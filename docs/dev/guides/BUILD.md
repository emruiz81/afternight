# Building

How the engine, its adapters and its suites are built on Windows and Linux, what the generation
switches change, and the invariants the build graph is held to. The repository-wide instructions -
dependency installation, the numbered scripts, the product - are in `AGENTS.md` and `CLAUDE.md`; this
page is the engine's part of them.

## Platforms and toolchains

| Platform | Toolchain | Project tree | Binaries |
|---|---|---|---|
| Windows 11, x86-64 | clang-cl and lld-link (Visual Studio 2026's LLVM) | `build/vs2026-clang` | `bin/clang-cl/<config>` |
| Ubuntu, x86-64 | Clang | `build/make-linux` | `bin/clang/<config>` |

A second Windows tree, `build/vs2026-msvc`, builds the same sources with the Microsoft compiler into
`bin/msvc/<config>` when `AFTERNIGHT_TOOLCHAIN=msvc` asks for it; every run of `01` generates both. clang-cl ships
because it was measured faster - the engine's algorithm groups by about 11% in the geometric mean, the Image
Integration workflow by about 10%, a clean build of the product and its suites by 16% - and because one compiler
family on both platforms keeps one set of diagnostics. The dependencies are the Microsoft-built binaries under
either toolchain. The clang-cl tree states what the ClangCL toolset leaves out: Release link-time optimization of
the engine (`-flto=thin`, which lld-link completes), no floating-point contraction in any project, and precompiled
headers built without instantiating templates into them, which a clang-cl defect with Microsoft's `<future>` needs.

Pull requests to `main` run `.github/workflows/ci.yml`: the Linux format check over the complete
changed C/C++ files under `src/`, and the Windows and Linux builds with every `Test_*` suite. The
checks and campaigns in [TESTING.md](TESTING.md) run locally.

## The short loop

Premake generates the projects of the build of record (a CMake build is being written beside it, below).
Sources are globbed, so a new file needs the
project generation step again and nothing else:

```text
build\scripts\msvc\01-create_project_files.bat
build\scripts\msvc\build_afternightengine.bat release --with-tests
```

```text
build/scripts/linux/01-create_project_files.sh
build/scripts/linux/build_afternightengine.sh release --with-tests
```

The target-select script builds the engine, both adapters and - with `--with-tests` - the direct
suites, out of the generated graph and nothing else in the workspace. `--toolchain clang` selects the
clang-cl tree on Windows. A change to the engine alone does not need a full product build: the
isolation invariants below keep the product graph unaffected, and the full-product numbered chain
is what a change that touches the product builds.

Release is the per-change configuration. Debug is built for a change to a public layout, the ABI or
the build itself.

**After an interrupted build**, run `build\scripts\msvc\check_msbuild_dependency_tracking.bat
--fix` before trusting the next one. An object compiled against an older revision of a header links
silently beside the current one, and the symptom - a crash that appears when a struct grows and
vanishes when it shrinks - looks like a memory defect and is not one. The build scripts run the check
themselves.

## Generation switches

Each is an environment variable read when the projects are generated, not when they are built.

| Switch | Default | Effect |
|---|---|---|
| `AFTERNIGHT_PYTHON=0` | on | Builds the Python adapter without Python: it reports itself absent and refuses every call |
| `AFTERNIGHT_RAWSPEED=0` | on | Builds without the private RawSpeed decoder, leaving LibRaw's own |
| `AFTERNIGHT_OPENCL=1` | off | Adds the opt-in device backend and its one suite; needs the SDK installed first |
| `AFTERNIGHT_SANITIZE=address` | off | Instruments the engine, its suites, the benchmark layer and the product's libraries and suites into an object directory of their own, `obj/sanitize-<name>/`; on Windows the Microsoft compiler's tree alone, which the scripts and tools build and read while the switch is set, whatever `AFTERNIGHT_TOOLCHAIN` names |
| `AFTERNIGHT_SANITIZE=thread` | off | The thread sanitizer; a Clang arrangement that refuses to generate on Windows |
| `AFTERNIGHT_FUZZ=1` | off | On Clang, the libFuzzer generation: every library and suite instrumented with coverage counters and the address and undefined-behaviour sanitizers into `obj/sanitize-<name>/` as `fuzzer`, and the fuzz targets linked with libFuzzer; it refuses to be asked for beside `AFTERNIGHT_SANITIZE` |

An instrumented tree writes to its own object directory so an ordinary build cannot mix with it.
Switching a tree in or out of a sanitizer needs the projects generated again and a rebuild; a suite
binary left from the other configuration still runs and reports on code that is not the tree's.

## Install, deploy and test switches

These are read when the scripts run.

| Switch | Default | Effect |
|---|---|---|
| `AFTERNIGHT_VCPKG_TRIPLET=x64-windows-release` | `x64-windows` | The triplet `build/scripts/msvc/02-install_msvc_deps.bat` installs the ports into and `build/scripts/msvc/04a-deploy_deps_release.bat` and `build/scripts/msvc/09a-build_afternight_tests_release.bat` deploy from; continuous integration names the release-only one, which has no Debug libraries |
| `AFTERNIGHT_SKIP_TESTS=<names>` | none | Executables `build/scripts/msvc/run_tests.bat` and `build/scripts/linux/run_tests.sh` leave out, separated by spaces |
| `AFTERNIGHT_TEST_RESULTS_DIR=<directory>` | none | Where the two runners write each executable's gtest JSON report |
| `AFTERNIGHT_SKIP_RECORDS=<ids>` | none | Behaviour records `Test_ProcessesSpatial` leaves out, by id and separated by spaces, each noted in its report |

Each install script also runs one stage when asked: `02-install_msvc_deps.bat vcpkg` installs the vcpkg ports
and the private RAW packages and stops, and `02-install_linux_deps.sh system` installs the distribution packages
and `02-install_linux_deps.sh vcpkg` the ports and the private RAW packages. With no argument each installs
everything, and either fails at the first package or port it could not install.

## What the build graph is held to

`build/scripts/tools/check_build_graph.py` reads the generated projects - both the Microsoft ones and
the `make-linux` tree - and fails when:

- a project the target registry (`build/scripts/tools/consumer_targets.txt`) declares is not generated,
  or one is generated that it does not declare;
- a target reaches the engine, through its libraries, its headers or its sources, when its registry
  class excludes it - the engine-neutral benchmark and fixture layers, the Lite host, the protocol and
  platform libraries among them - or reaches more of the product than its rules allow;
- anything but `Test_EnginePythonAdapter` links the optional adapter, or the engine links the adapter or
  the library it adapts;
- a target other than the opt-in backend and its suite reaches a GPU SDK;
- two projects, or two generated trees, write the same binary, symbol file or object directory;
- a project is compiled at an instruction set above the packaged floor, or leaves implicit fused
  multiply-add on;
- any target on the engine's side of the workspace compiles through a precompiled header or a forced
  include.

Its companions read what a generated graph cannot see: `check_include_layers.py` (which layer may
include which library), `check_header_architecture.py` (header size and the empty
explicit-instantiation register) and `check_budgets.py` (include counts, compile time and
per-instruction-set object size per unit, per host, against `docs/dev/budgets.json`).

The model these checks read is `build/scripts/tools/build_graph.py`'s: a target per generated project - what it
links, includes, defines and compiles, what it builds after, what it writes - filled by one reader per generator,
and the rule that tells a current tree from a stale one. A reader for another generator gives every check its tree
without a change to any rule. `build_graph.py dump <tree> --output <file>` writes one tree's model as a JSON
document.

`build/scripts/tools/build_parity.py` compares two builds of one commit, so that one build definition can replace
another without a flag lost or gained on the way: a suite that passes does not show a changed rounding, layout or
inlining. It reads a built tree into a capture - the graph, every compile, link and archive command, what each
binary exports and imports, the runnable directory, and, when given them, the suites' reports and the timings - and
compares two captures level by level. One thing written two ways is one thing: a path from the root or from the
project, `-I` or `/I`, where an object or a program database is written, options in another order. Every other
difference is a row, and a difference made on purpose is entered in a register with its reason. The tool goes when
the build has moved.

## Deployment and packaging

The build deploys the engine, both adapters and their runtime libraries beside the product in
`bin/<toolchain>/<config>`. Generating the projects removes what a target the registry no longer
builds left there and in the generated trees (`active_targets.py invalidate`): left in place, its
binary would pass for current. `check_deployed_runtimes.py --binaries <dir>` reads a deployed
directory against the generated graph: every binary the graph places there is present with
the symbol file its configuration produces, no two names differ only in case, and no binary of this
product is left there that no project produces any more. On Linux a binary that links Qt finds it
through one run path, `lib/` beside it, so the check also holds every Qt library a binary there needs
to be in `lib/` - Qt Test among them, which the deployment places there for the suites alone - and
every library a binary the product ships needs, and what that loads, to resolve in the deployment or
the system. The deployment step finds what to copy through the build's Qt for the same reason.

Nothing ships because it was built beside the product. Both installers copy the deployed directory
minus patterns, and `check_installer_payload.py` holds those patterns to everything that lands there
from outside the two solutions: the Python adapter, the opt-in backend, the benchmark runners, the
fuzz registry, the build record, the RAW qualification tools, the library parity suite's reference
libraries and, on Linux, Qt Test.

## CMake (being introduced)

A CMake build is being written beside the Premake one, which stays the build of record until the CMake build replaces
it whole. While both exist, a target the CMake build makes is defined in both, in the same change. It is configured
and built through the presets of `CMakePresets.json`, with Ninja, one tree per preset under `build/cmake/<preset>`:

| Preset | Compiler | Runnable tree |
|---|---|---|
| `clang-cl-release`, `clang-cl-debug` | clang-cl, lld-link, llvm-lib | `bin/clang-cl-cmake/<config>` |
| `msvc-release`, `msvc-debug` | cl, link | `bin/msvc-cmake/<config>` |
| `linux-release`, `linux-debug` | clang, clang++ | `bin/clang-cmake/<config>` |
| `msvc-asan` | cl with the address sanitizer, Release | `bin/msvc-asan-cmake/release` |
| `linux-asan`, `linux-tsan`, `linux-fuzz` | clang with the address and undefined-behaviour sanitizers, ThreadSanitizer, or libFuzzer's coverage; Release | `bin/clang-asan-cmake/release`, `bin/clang-tsan-cmake/release`, `bin/clang-fuzz-cmake/release` |

```text
build\scripts\vsenv.cmd cmake --preset clang-cl-release
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release
build\scripts\vsenv.cmd cmake --workflow --preset clang-cl-release
```

The workflow of a configure preset - `clang-cl-release`, `clang-cl-debug`, `msvc-release`, `linux-release` and
`linux-debug` - configures its tree, builds everything with its deployment and runs every suite, in one command.

The Microsoft compiler's trees are the optional toolchain's, kept buildable beside the shipping one so that a change
only one Windows compiler refuses is found: `cmake --workflow --preset msvc-release` builds the whole product with
`cl` and `link` - without a warning under `/W3 /WX` and the conformance mode Qt's package asks of that compiler alone
(`/permissive-`) - and runs every suite with the clang-cl tree's cases. Two cases skip there alone, by design: they
compare a kernel's AVX-512 row with its other rows (`StretchTest.MidtonesTransferCompiledRowIsTheSameOnEveryInstructionSet`,
`DemosaicConformanceTest.Avx512SkylakeExecutesEveryEstimateWhenBuildAndHostOfferIt`), and the vector library compiles
its AVX-512 targets under clang-cl and not under the Microsoft compiler.

`vsenv.cmd` runs one command in Visual Studio's developer environment with Visual Studio's own CMake (4.3 or later),
Ninja and LLVM first on the path; Visual Studio and VS Code open the folder and read the presets themselves. On Linux
the presets are run as they are, with Clang and a CMake of 4.3 or later first on the path - Ubuntu 26.04 packages 4.2.3,
so Kitware's own release is installed ahead of it - and the engine loop is
`cmake --workflow --preset engine-linux-release`. A CMake runnable tree carries `-cmake` in its name so that neither
build overwrites the other's binaries. On Linux the debug information of a Release binary the product ships, a record of
the registry's `main` workspace, is split into `<binary>.debug` beside it, as the Premake build splits it; a suite, a
fuzz target and the benchmark layer keep theirs.

It makes the platform library, the engine's side - the engine, its Python adapter, the opt-in OpenCL backend
(`-DAFTERNIGHT_OPENCL=ON`), the benchmark layer, the engine's suites and fuzz targets, and the platform library's suite
- and every library and program of the product: the consumer runtime, the extension protocol, Controls with the
docking framework, the style plugin, the processes, the shell core, the Observatory shell, the extension runtime
backend, the application, the command-line tool and both extension hosts - and the product's suites: every record of
the registry. Configure refuses an active record no definition makes; `an_registry_verify` at the end of the root
`CMakeLists.txt` can name records still to be made (`PENDING`), and keeps that list in the tree's cache,
`AN_REGISTRY_PENDING`, where the checks read it.

The engine loop is one command, or two:

```text
build\scripts\vsenv.cmd cmake --workflow --preset engine-clang-cl-release
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release-engine
build\scripts\vsenv.cmd ctest --preset clang-cl-release-engine
```

The build preset builds the engine, its adapters, the benchmark layer, the engine's suites and fuzz targets, and
deploys what they load (the target `runtime-engine`); the test preset runs the suites labelled `engine`, the list
`build_afternightengine.bat --with-tests` builds for the Premake tree and LOCAL_VALIDATION.md has a person run by hand.
`GTEST_FILTER` in the environment narrows a suite's cases. Ninja builds every target it is asked for and only what is
out of date, and it schedules every target's units at once.

- **The registry stays the authority.** `cmake/AfterNightRegistry.cmake` reads `consumer_targets.txt` and
  `isolated_sources.txt` as the Premake definitions do, and `an_library` makes a target from its record: its kind
  (refused when it differs), its binary's name, and the targets its record depends on, linked privately - a library
  passes another on to its consumers only when one of its published headers exposes it. A target with no record, an
  opt-in record made without its option, `AFTERNIGHT_PRODUCT_ENGINE` and an instrumentation no tree can be made for are
  refused; both files are configure dependencies. `build/scripts/tools/cmake_registry_test.py` holds the module.
- **The compile contract is stated, not inherited.** `cmake/AfterNightFlagsInit.cmake` empties CMake's own flag
  strings, and `cmake/AfterNightToolchain.cmake` states every option per toolchain and configuration - the Premake
  build's, including what MSBuild adds without being asked - because a flag lost or gained changes rounding, layout or
  inlining in ways no suite may cover. Release embeds debug information in the objects (`/Z7`), so no compile shares a
  program database.
- **A dependency is an imported target.** `cmake/AfterNightDependencies.cmake` is the only file that names where a
  dependency lives or what its library file is called, and a third-party library's headers are system include
  directories, so a warning inside another project's header fails no build.
- **The ports come from vcpkg manifests.** `vcpkg.json` at the root declares every port the build links, for both
  platforms - OpenFITS and OpenXISF among them, as overlay ports of their published releases - and
  `vcpkg-configuration.json` pins the registry to the vcpkg submodule's commit and names the repository's overlay ports
  and triplets, so the manifest builds what the classic installs build, port for port. Its tree is
  `vcpkg_installed/<triplet>`. The private RAW stack has a manifest of its own, `build/vcpkg/raw/vcpkg.json`, for its own
  static triplet, and the OpenCL proof backend's SDK one more, `build/vcpkg/opencl/vcpkg.json`, which no default
  install reads; each is installed into the tree beside it, because vcpkg installs one manifest into one triplet and a
  second manifest installed into a tree removes what the first put there. Configure installs nothing:
  `build/scripts/tools/bootstrap.py` fills the trees (below). The Premake build's
  dependency scripts install into the classic tree, `vcpkg\installed`, with `--classic`, since vcpkg finds the root
  manifest above the folder they run in. `check_dependency_provenance.py` holds the register to the manifests: a port a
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
  Linux it installs clang-format, clang-tidy, Doxygen and the pinned appimagetool where they are missing). With none
  named it runs all but `--opencl` and `--tsan-onetbb`, and a step whose result is there at its versions does nothing.
  Every version outside vcpkg is written once, in `build/versions.json`, which the bootstrap, the CMake build (Qt's)
  and `product_measurement.py` read; while the Premake build exists its own copies - `QT_VERSION`, the Python setup
  scripts - are held to that file by `bootstrap_test.py`.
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
  into a folder of the build tree that holds it alone and deployed, with its links, into the runnable tree's `lib/`:
  CMake orders the folders a link searches for what a linked library needs by the files each folder holds, and `lib/`
  holds the deployment's copies, so a link that read the library from there would be written one way before the first
  deployment and another after it. Its target is in the folder `third-party`, by which the checks read it as an
  external library rather than a target of the registry.
- **One step deploys what a tree loads.** `runtime`, which `all` includes, and `runtime-engine` run
  `build/scripts/tools/deploy_runtime.py` over a manifest the configure writes (`cmake/AfterNightRuntime.cmake`), in
  place of the Premake build's deployment scripts, and the runnable tree it leaves is theirs:
  - the run-time libraries of the imported targets the binaries link, the private RAW runtime through
    `deploy_raw_deps.py`'s checked walk, and on Windows every library a binary imports from vcpkg's, OpenFITS's or
    OpenXISF's folders, read from the import tables - an import that nothing holds fails the step;
  - what a target declares it loads (`an_runtime_files`): Crashpad's handler, the extensions (`extensions/`), and the
    bundled Python runtime (`an_python_runtime`, on every target that embeds or starts the interpreter) - its libraries
    and interpreters beside the binaries and `PythonLib`, its extension modules and packages with the extension SDK;
  - Qt: on Windows by `windeployqt`, run once over the binaries that import it, with the `qminimal` and `qoffscreen`
    platforms the suites start on - a Qt library a target links but no binary imports is not deployed - and on Linux its
    libraries (Qt Test among them) into `lib/`, its plugins into the runnable tree's plugins folder, and `qt.conf`;
  - on Windows the Visual C++ runtime from the toolset's redistributable (`VCToolsRedistDir`), the release runtime's
    six libraries, or in a Debug tree the three the bundled Python loads;
  - on Linux the libraries the loader resolves for the application, the engine, the platform and protocol libraries,
    Crashpad's handler, the plugins and what `lib/` holds, found through the build's Qt first and copied into `lib/`
    (not the C runtime's own), the launcher written from `cmake/templates/run_AfterNight.sh.in`, the desktop entry and
    the icons; and nothing at all while a program of the runnable tree runs.

  A folder a deployment owns - `PythonLib`, `extensions`, and on Linux `lib/` and the plugins folder - is replaced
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
  AppImage is made by the appimagetool the bootstrap pins. Only a Release tree that carries no instrumentation ships;
  without Inno Setup at the minimum `build/versions.json` names, the target says what to install. A release configures
  with `-DAFTERNIGHT_REQUIRE_DOCS=ON`, under which a missing user guide stops both packagers. `user-guide` builds the
  guide they carry with `build/scripts/tools/build_user_guide.py`: MkDocs, strictly, in `docs/user-guide/.venv` with
  the guide's hashed requirements, into `docs/user-guide/site`.
- **Continuous integration runs the presets.** The hosted workflows build, test, check and package through presets of
  their own: `ci-windows`, `ci-linux` and `ci-msvc` are `clang-cl-release`, `linux-release` and `msvc-release` with the
  release-only vcpkg triplet (`x64-windows-release`, `x64-linux-release`) and a compiler cache in front of the compiler -
  sccache on Windows, ccache on Linux, each in a directory the workflow keeps in the Actions cache per preset, which
  the objects' embedded debug information (`/Z7`) lets it serve. Their test presets run the suites two at a time, as
  a runner's four processors and the suites' own thread pools allow, with a JUnit report beside the tree, and the
  checks and the tools' tests; the workflow presets of the same names chain them, and the workflows run their steps
  one at a time, so a dispatch can leave suites out (`ctest -E`). `ci-msvc` builds the Microsoft compiler's whole tree
  and runs the engine's suites beside every Windows build, so the optional toolchain cannot rot. The dependencies come
  from `bootstrap.py` alone - its `--vcpkg --raw` with the release-only triplet, `--qt`, `--python` and, on Linux,
  `--system` - each tree cached under a key of what installs it, and `bootstrap.py --tools` checks the toolchain before
  a build. Locally a compiler cache is optional: `AFTERNIGHT_COMPILER_LAUNCHER` in the environment names one for every
  preset.
- **One formatter, as continuous integration checks.** `python build/scripts/tools/format_changed.py [--apply] [<base>]`
  checks, or with `--apply` formats, every C and C++ file under `src/` the working tree adds, copies, modifies or renames
  against the base (`CLANG_FORMAT_BASE`, else `origin/main`), and every untracked one, each whole - the hosted check's
  rule, where the helpers above format and check the changed lines alone and so pass a change the hosted check fails.
  A file keeps its line endings: the check compares lines whatever their endings, as a checkout writes every source with
  CRLF, and `--apply` writes CRLF where the file had them and LF otherwise. It runs the clang-format of the major
  `build/versions.json` pins where it finds one, and says when it runs another. CTest runs it as the test
  `format.changed`, labelled `format` and in no preset, since it reads the change rather than the tree:
  `ctest --test-dir build/cmake/<preset> -L format`.
- **An isolated suite is made from its list alone.** `an_isolated_suite` makes a test executable whose record names a
  list in `isolated_sources.txt` from that list and nothing else: its units of the platform and its stubs, each
  compiled once; its include directories, then the published headers of the class's engine; its definitions after
  `AFTERNIGHT_TESTS`; and what it names - a registry library for its binary alone (`$<LINK_ONLY:...>`), so nothing a
  library hands its consumers reaches the suite unnamed, an external library and a Qt module through their imported
  targets - then the test framework. `consumer_targets.py` refuses a unit a list names twice.
- **Objects are linked in the build of record's order.** `an_order_sources` orders every target's sources as the
  Premake build links a project's objects - on Windows by their paths, byte by byte, a resource script first, as
  MSBuild links a project's items; on Linux by the objects' names, as its make files list them - the units Qt's
  resource compiler writes among them. A program's static objects are made in the order its objects are linked, and a
  test framework registers its cases and runs them in that order, so a different order runs the same cases
  differently; `build_parity.py` compares the order of the objects two links both hold.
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
  trees, so nothing is renamed and nothing goes stale between instrumentations, and the configure records the
  instrumentation beside the binaries (`.engine-instrumentation`), which the deployment check and the campaign runners
  read. The Windows address sanitizer is the Microsoft compiler's, the build the sanitizer matrix's Windows rows were
  proved with, whose runtime the campaign runner finds beside the tree's compiler and puts on the binaries' path (the
  deployment leaves it to the run, the manifest's `provided`), and a clang-cl tree refuses it. Link-time code generation
  is off; the Microsoft compiler's tree writes the larger object format (`/bigobj`), since the instrumentation adds
  sections to every object and a unit of the process framework's suite passes what the default holds; and its platform
  library leaves its containers unannotated, because it links Crashpad's static libraries, built without the sanitizer.
  A thread tree finds the oneTBB `build/scripts/linux/build_tsan_onetbb.sh` instruments (`AN_TSAN_ONETBB_DIR`,
  `build/tsan-onetbb` in the preset) and refuses to configure without it. The libFuzzer tree counts coverage in every
  library and suite and links each fuzz target with libFuzzer's main in place of the standalone driver
  (`an_libfuzzer_target`). Each has a build preset, an `-engine` one, and a `-checks` test preset, and no sweep: its
  suites are run by `run_sanitizer_campaign.py` and `run_fuzz_campaign.py` with `--cmake build/cmake/<preset>`, which
  apply the matrix's options and refuse a binary that carries no instrumentation.
- **The generation switches are options.** `AFTERNIGHT_RAWSPEED` and `AFTERNIGHT_PYTHON` are on unless a configure
  turns them off (`-DAFTERNIGHT_RAWSPEED=OFF` links the engine with vcpkg's LibRaw rather than the private RAW stack and
  deploys none of that stack; `-DAFTERNIGHT_PYTHON=OFF` builds the Python adapter without the runtime, where it reports
  itself absent), and `AFTERNIGHT_OPENCL` is off unless a configure asks for it: `-DAFTERNIGHT_OPENCL=ON` makes the
  OpenCL proof backend and its suite, on Windows alone, and nothing else. `check_gpu_backend_optionality.py` holds the
  last: the root `CMakeLists.txt` declares the option `OFF`, the registry records the two as `opt-in`, and every
  configured tree makes both when its cache says it was configured with the option and neither otherwise. The RAW
  qualification's tools (`build/scripts/tools/rawspeed/`) have presets of their own beside their project, one per
  platform, configuration and decoder - `windows-release`, `windows-native-debug`, `linux-release`, ... - each built
  against the engine of the CMake tree of its configuration and installed into that tree's runnable directory, and a
  `linux-asan` preset for the boundary's regression under the sanitizers, which
  `build/scripts/tools/rawspeed/sanitize.py` builds over the instrumented private packages and runs; its README says
  how.
- **Every suite is a CTest test.** `cmake/AfterNightTesting.cmake` registers each test executable from its record, run
  through `build/scripts/tools/run_suite.py` with the labels `product`, `engine` and `slow`; "CTest (being introduced)"
  in [TESTING.md](TESTING.md) says what the launcher does around a suite and which presets run which suites.
- **The two builds are compared.** `build/scripts/tools/build_parity.py capture --cmake build/cmake/<preset>` reads a
  built tree's commands from its compile database and from Ninja, and its binaries; `compare --target <name>`
  holds a target to a Premake capture of the same configuration, a difference either repaired or recorded as intended.
- **The checks read every configured tree.** `build/scripts/tools/build_graph.py` reads a tree under `build/cmake`
  into the model the checks hold the generated projects to - from its File API reply, which every configure writes
  because `cmake/AfterNightChecks.cmake` asks for it with `cmake_file_api(QUERY)`, and from its compile database, for
  what each unit is really compiled with - so `check_build_graph.py`, `consumer_targets.py check`,
  `check_deployed_runtimes.py`, `check_dependency_provenance.py` and the campaign runners' `--check` read the CMake
  trees beside the generated ones. A tree has no workspaces: each target is in the one its registry record names, and
  each workspace expects the active records of it but those still pending. A tree configured before an input of its
  configure changed - a definition, a module, the registry - is stale, and is skipped and named with its preset until
  it is configured again, which its next build does. Two rules have no meaning in a CMake tree and are not asked of
  one: build order across solutions, and make's relink prerequisites (Ninja relinks a program whose link inputs
  change). One rule is asked of nothing else: no first-party target passes a first-party library on to what links it,
  since a `PUBLIC` link would put that library on every consumer's command lines without a line of theirs saying so.
  The registry's runner rule reads what CTest lists for the tree: every suite it builds is one test, run through the
  launcher beside its binary, labelled as its record says.
- **The checks and the tools' tests are CTest tests.** `cmake/AfterNightChecks.cmake` registers every check of
  [LOCAL_VALIDATION.md](../LOCAL_VALIDATION.md)'s common list that answers in seconds, labelled `checks`, with the
  list's arguments and this tree's runnable directory where the list names one, and every `*_test.py` under
  `build/scripts/tools`, labelled `tools`; `build\scripts\vsenv.cmd ctest --preset clang-cl-release-checks` and
  `ctest --preset clang-cl-release-tools` run them, and the test preset of every suite runs neither.

## Formatting and warnings

The engine builds with zero warnings under clang-cl's `-Wall` and `/WX` on Windows, under the Microsoft compiler's
`/W3 /WX` when that tree is built, and under `-Werror` on Linux, in both configurations. clang-format 22 is the pinned formatter; `build\scripts\msvc\format_changed.bat` and
`build/scripts/format_changed.sh` format the changed lines, and the `check_clang_format` scripts check
them. Every file this engine owns uses CRLF line endings, except shell scripts that run on Linux.

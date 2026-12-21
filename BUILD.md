# Building AfterNight

How to build, run, test and package AfterNight from source on Windows and Linux. [AGENTS.md](AGENTS.md) is the
canonical statement of these rules; this page is the walk-through, and
[docs/dev/guides/BUILD.md](docs/dev/guides/BUILD.md) describes the build itself.

## Requirements

| Platform | Toolchain and shell | Notes |
| --- | --- | --- |
| Windows x64 | Visual Studio 2026 with the C++ desktop workload and the "C++ Clang tools for Windows" component | Visual Studio's own CMake and Ninja build it. Visual Studio and VS Code read the presets themselves; from a plain shell, prefix a command with `build\scripts\vsenv.cmd`, which loads the Visual Studio environment through `vswhere`. Qt's `msvc2022_64` package is used with the Visual Studio 2026 toolchain. |
| Linux x86-64 | An Ubuntu or Debian-style system with `sudo` | The bootstrap installs Clang, CMake, Ninja and the distribution packages, then Qt, Python and the vcpkg ports. Continuous integration builds on `ubuntu-26.04`. |

Both need Git with submodule support, Python 3 on `PATH` for the bootstrap and the repository's checks, and CMake 4.3
or later with Ninja; the bootstrap provisions the Python 3.14.7 that the product embeds. Packaging the Windows
installer needs Inno Setup 6.6 or later.

The first bootstrap downloads and compiles every dependency from source: expect several gigabytes on disk, and an hour
or more for the Windows dependencies alone. Do not interrupt it.

## Clone

```bash
git clone https://github.com/emruiz81/afternight.git
cd afternight
git submodule update --init --recursive
```

The submodules are `vcpkg` and `kddockwidgets`. OpenFITS and OpenXISF, the FITS and XISF libraries, are not
submodules: overlay ports under `build/vcpkg/overlay-ports/` fetch each one's published release, verify the commit and
build it as a shared library, until the vcpkg registry carries them. KDDockWidgets is built with AfterNight, in its
tree.

## The build order

The order is the same on both platforms:

1. Install the dependencies, once per machine and again after a version moves:
   `python build/scripts/tools/bootstrap.py`.
2. Configure, build, deploy and test with a preset: `cmake --workflow --preset clang-cl-release` on Windows,
   `cmake --workflow --preset linux-release` on Linux.

The bootstrap installs everything the configure then finds - vcpkg's manifests into `vcpkg_installed/<triplet>` and
`build/vcpkg/raw/vcpkg_installed/<triplet>`, Qt into `Qt6/`, the bundled Python into `python/python/` - and checks the
tools; every version outside vcpkg is written once, in `build/versions.json`. A configure never installs anything.

A preset's build tree is `build/cmake/<preset>`, and its binaries, with everything they load at run time, land in its
runnable tree, `bin/<tag>/<config>/`. Building deploys the runtime as well: the target `runtime`, which `all`
includes, copies Qt, the Python runtime, the extensions and the libraries the binaries import beside them. Sources are
globbed, so the next build picks up a new source file, configuring the tree again by itself - except in an isolated
suite, which compiles only its list in `build/scripts/tools/isolated_sources.txt`.

## Windows

clang-cl builds AfterNight on Windows, with lld-link, through Visual Studio 2026's own LLVM: install its "C++ Clang
tools for Windows" components (clang-cl, lld-link and the ClangCL toolset) with the C++ workload. The presets
`clang-cl-release` and `clang-cl-debug` build into `bin\clang-cl\<config>`; `msvc-release` and `msvc-debug` build with
the Microsoft compiler into `bin\msvc\<config>`. The dependencies - vcpkg's ports, Qt, KDDockWidgets - are the
Microsoft-built binaries under either.

```cmd
python build\scripts\tools\bootstrap.py
build\scripts\vsenv.cmd cmake --workflow --preset clang-cl-release
```

Run the application from the repository root:

```cmd
bin\clang-cl\release\AfterNight.exe
```

The debug configuration's binaries carry a `_d` suffix. To build without running the suites, or to build a few
targets:

```cmd
build\scripts\vsenv.cmd cmake --preset clang-cl-release
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release
build\scripts\vsenv.cmd cmake --build --preset clang-cl-release --target AfterNightControls Test_ControlsSession
```

## Linux (Clang)

```bash
python3 build/scripts/tools/bootstrap.py
cmake --workflow --preset linux-release
```

Run the application from the repository root; the script sets the library paths:

```bash
./bin/clang/release/run_AfterNight.sh
```

`linux-debug` builds the debug configuration. Linux binaries land in `bin/clang/`.

## The command-line tool

`bin/<toolchain>/<config>/AfterNightCLI [options] <input> <output>` reads an image, stretches it for display and
writes the result. `--help` prints its options and exit codes.

## Tests

Every `Test_*` executable under `src/AfterNightTests/` is a CTest test of its tree, and a workflow preset runs them
all after the build. To run them again, or some of them:

```cmd
ctest --preset clang-cl-release
ctest --preset clang-cl-release-engine
ctest --preset clang-cl-release -R Test_ControlsSession
```

`-engine`, `-product` and `-quick` narrow a sweep to the engine's suites, the product's, or all but the slow ones;
`GTEST_FILTER` in the environment narrows the cases of a suite. CTest gives every executable a throwaway storage
directory of its own. To run one executable by hand, set `AFTERNIGHT_TEST_STORAGE_ROOT` to an empty directory under
the system temporary directory first, so the suite never writes into the application's own data directory:

```cmd
set AFTERNIGHT_TEST_STORAGE_ROOT=%TEMP%\an_test_image_integration
bin\clang-cl\release\Test_ImageIntegration.exe --gtest_filter=*Manifest*
```

The engine has a shorter loop of its own, which builds the engine, its adapters and its direct suites and nothing
else, then runs those suites:

```cmd
build\scripts\vsenv.cmd cmake --workflow --preset engine-clang-cl-release
```

```bash
cmake --workflow --preset engine-linux-release
```

[docs/dev/LOCAL_VALIDATION.md](docs/dev/LOCAL_VALIDATION.md) lists the repository's checks and when each runs, and
[docs/dev/guides/TESTING.md](docs/dev/guides/TESTING.md) describes the suites, the fixtures and the campaigns.

## Formatting

Every change to C or C++ under `src/` is checked against the repository's `.clang-format` with clang-format 22, the
version Visual Studio 2026 bundles and continuous integration pins. The same command checks on both platforms, and
`--apply` writes what it finds:

```text
python build/scripts/tools/format_changed.py origin/main
python build/scripts/tools/format_changed.py --apply origin/main
```

On Linux, `python3 build/scripts/tools/bootstrap.py --tools` installs clang-format of that major where it is missing.

## The user guide

The user guide is MkDocs with the guide's own theme, under `docs/user-guide/`. One command builds it in a locked
environment, on either platform; the `user-guide` target of a configured tree runs the same:

```text
python build/scripts/tools/build_user_guide.py
```

The output is `docs/user-guide/site/`, which the installers bundle for **Help > User Guide**.

## Installers

The target `installers` packages a release tree's runnable directory, with the version the product states, and the
workflow presets build, test and package in one command:

```cmd
build\scripts\vsenv.cmd cmake --workflow --preset clang-cl-release-installers
```

```bash
cmake --workflow --preset linux-release-installers
```

On Windows it runs Inno Setup twice: the per-user installer, and the one that installs for all users. On Linux it
makes the AppImage with the pinned `appimagetool` and the AppImage runtime pinned beside it, both of which
`bootstrap.py --tools` installs. A tree configured with `-DAFTERNIGHT_REQUIRE_DOCS=ON`, as a release's is, refuses to
package without `docs/user-guide/site/` rather than ship without the offline guide; otherwise the guide is bundled when
the site exists. A Debug or instrumented tree has no installers.

## Crash dumps

Crashpad writes minidumps locally and uploads nothing.

| Platform | Location |
| --- | --- |
| Windows | `%LOCALAPPDATA%\AfterNight\CrashDumps\reports\` |
| Linux | `$XDG_DATA_HOME/AfterNight/CrashDumps/pending/`, or `~/.local/share/AfterNight/CrashDumps/pending/` when `XDG_DATA_HOME` is unset |

[docs/dev/CRASH_SYMBOLICATION.md](docs/dev/CRASH_SYMBOLICATION.md) explains how to read one.

## Dependencies

The bootstrap installs every dependency; `build/scripts/tools/dependencies.txt` is the register of what the engine
uses, with versions, sources and licences.

| Dependency | Used for |
| --- | --- |
| Qt 6.10.3 | The interface, SVG, SQL, networking, and the PySide6 version extensions see |
| KDDockWidgets | Docking |
| OpenFITS, OpenXISF, LibRaw with a RawSpeed build of AfterNight's own, libtiff, libpng, libjpeg-turbo, Exiv2 | FITS, XISF, camera RAW, TIFF, PNG and JPEG files and their metadata |
| FFmpeg | Video sequences |
| oneTBB, Highway | Parallelism and vectorized kernels |
| FFTW (single precision), GSL | Phase correlation, and one distribution function |
| SQLite, through Qt's driver | Project state and the application's databases |
| nlohmann-json, spdlog, libsodium | Documents, logging and extension package signatures |
| Crashpad | Local crash dumps |
| Google Test | The test suites |
| Python 3.14.7 | The extension hosts and runtime backend |

OpenCV, the public LibRaw and, on Windows, Eigen are linked only by the library parity suite, as reference libraries
the engine is compared with; none of them ships with the product. Besides KDDockWidgets, which is built in the tree,
the libraries are vcpkg packages built from source, some through the overlay ports in `build/vcpkg/overlay-ports/`.

## Continuous integration

The workflows under `.github/workflows/` run the bootstrap and the presets of their own - `ci-windows`, `ci-msvc` and
`ci-linux`, the release configurations with the release-only triplets (`x64-windows-release`, `x64-linux-release`) and,
for the two that ship, a compiler cache - so a change to the build reaches CI without a workflow edit. Linux builds and
tests on `ubuntu-26.04`, Windows on the Visual Studio 2026 runner. The Microsoft compiler's tree builds once a week and
on request (`build-windows-msvc.yml`), not with every change. `release.yml` builds both installers and the user guide
from a version tag.

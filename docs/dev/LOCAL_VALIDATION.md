# Local validation

How a change to AfterNight is validated on the two platforms it ships on: the checks common to both, the
Windows and Linux commands, and the campaigns.

## Where work lands

- `main` is the development line, and work is tracked as GitHub issues. A pull request to `main` runs
  `.github/workflows/ci.yml`; the build, test and sanitizer workflows there run on demand, and the Microsoft
  compiler's build once a week besides.
- Validation runs locally. An agent runs the checks and suites the Windows host can run; when Linux
  evidence is required, the maintainer runs the Linux commands below on the Linux machine and supplies the
  result.
- Say what ran - the commands, the configurations, the suites and their counts, the checks, and anything
  that could not run - in the commit message or the pull request.

## Checks common to both platforms

Run the checks applicable to the changed surface from the repository root:

```text
python build/scripts/tools/check_include_layers.py
python build/scripts/tools/check_forbidden_constructs.py
python build/scripts/tools/check_process_state.py
python build/scripts/tools/check_public_documentation.py
python build/scripts/tools/check_engine_documentation.py
python build/scripts/tools/check_budgets.py check
python build/scripts/tools/check_build_graph.py
python build/scripts/tools/check_header_architecture.py
python build/scripts/tools/check_public_api.py
python build/scripts/tools/check_public_api.py --binaries bin/<toolchain>/<configuration>
python build/scripts/tools/check_installer_payload.py
python build/scripts/tools/render_installer_artwork.py --check
python build/scripts/tools/check_deployed_runtimes.py --binaries bin/<toolchain>/<configuration>
python build/scripts/tools/check_gpu_backend_optionality.py
python build/scripts/tools/remove_gpu_proof.py
python build/scripts/tools/run_fuzz_campaign.py --check
python build/scripts/tools/run_sanitizer_campaign.py --check
python build/scripts/tools/run_fault_campaign.py --check
python build/scripts/tools/run_conformance_campaign.py --check
python build/scripts/tools/run_performance_campaign.py --check
python build/scripts/tools/check_dependency_provenance.py
python build/scripts/tools/check_safety_register.py
python build/scripts/tools/check_license_headers.py
python build/scripts/tools/check_markdown_links.py
python build/scripts/tools/check_case_references.py
python build/scripts/tools/check_signoff.py
python build/scripts/tools/panel_kinds_reference.py --check
python build/scripts/tools/generate_skimage_goldens.py check
python build/scripts/tools/check_consumer_state.py
python build/scripts/tools/check_consumer_layering.py
python build/scripts/tools/consumer_targets.py check
python build/scripts/tools/product_measurement.py check
python build/scripts/tools/check_shell_capabilities.py --require-shell observatory
```

Every check in that list but four answers from a checkout alone. `check_build_graph.py` and
`consumer_targets.py` read every configured tree, and refuse to answer when none is current: no tree newer than the
inputs of its configure - its definitions, the target registry and `isolated_sources.txt` - which the tree's next build
configures again. `check_deployed_runtimes.py` answers from a built and deployed tree instead, so it is run once per
configuration after the build and its counts are recorded; a directory that was never deployed is reported rather than
read as clean. `check_public_api.py --binaries` reads a built tree too: what the engine's libraries export against
what its headers declare exported, in both directions, through an `llvm-readobj` - `--binary-tool <path>` names
one that is not on `PATH`, as Ubuntu's versioned `llvm-readobj-<major>` is not. Run it after a change to a
published header; a declaration no symbol backs is a link error only in the first program outside the engine.

`check_budgets.py check` measures compile time with a C++ compiler and compares it with the host's recorded
baselines, so on a machine with none on `PATH` - this Windows host among them - it needs both
`--compiler <clang++>` (or `CXX`) and `--host-id bench-windows` or `--host-id bench-linux`, the host names
[the benchmarks guide](guides/BENCHMARKS.md) gives. Without a compiler it checks the include budgets alone and exits 1,
having measured nothing; without a host id it measures every unit and exits 0, but its last line says nothing was
compared, which is not a pass.

In a configured tree the list but `check_budgets.py` is one command, each check run with the list's arguments
and the tree's own runnable directory, and a second runs the test of every script under `build/scripts/tools`:

```text
build\scripts\vsenv.cmd ctest --preset clang-cl-release-checks
build\scripts\vsenv.cmd ctest --preset clang-cl-release-tools
```

`check_license_headers.py` holds every source file AfterNight owns - C and C++ (`.h`, `.hpp`, `.cpp`, `.c`, `.inl`)
and Python - to its licence header: an `SPDX-License-Identifier` line and an `SPDX-FileCopyrightText` line before
its first line of code, stating `GPL-3.0-or-later`, or `Apache-2.0` on the extension protocol boundary, or the
licence a derived file's upstream grants. `--apply` inserts the header a file lacks and changes nothing else in it.
`check_markdown_links.py` reads every link of the developer documents - `docs/dev/`, the contributor guides, the
README and the repository's other root documents - and fails the one that leads to no file; `check_case_references.py`
reads the same documents and fails a test case one names in a code span - `Suite.Case` - that its suite does not
declare. `check_signoff.py` reads
every commit of `origin/main..HEAD` (`--range` names another) and fails the one whose message holds no
`Signed-off-by` line of its author and that no later commit of its author signs off; a pull request runs it over its
own commits (`.github/workflows/signoff.yml`). `panel_kinds_reference.py --check` fails
`docs/dev/EXTENSION_PANEL_KINDS.md` when it is not what `Test_ControlsExtensionSeam/data/PanelKinds.txt` generates: a
change to the record writes the page again with `--write` in the same diff, and the documentation workflow runs the
check on every pull request.

Run the Python test file paired with every changed script under `build/scripts/tools/`, and with every script
that imports one. Run clang-format on changed C/C++
files and clang-tidy over every changed `AfterNightEngine` source and header, and over every changed
`AfterNightPlatform` and `AfterNightConsumerRuntime` source and header with that library's own `.clang-tidy`. A check that cannot
run is recorded as unavailable; it is never replaced with a hosted job or described as passing.

A change that adds or removes an engine, adapter or backend source also reads the process-state
answer out of the built objects rather than only out of the source, once per library tree. Use the
Debug objects: the engine's Release objects are link-time code generation input rather than object
files, and a symbol tool refuses them:

```text
python build/scripts/tools/check_process_state.py --objects build/cmake/clang-cl-debug/src/AfterNightEngine/CMakeFiles/AfterNightEngine.dir --symbol-tool <llvm-nm>
```

`llvm-nm.exe` ships beside `clang-format.exe` in the Visual Studio LLVM directory; on Linux the
toolchain's own `nm` reads `build/cmake/linux-debug/src/AfterNightEngine/CMakeFiles/AfterNightEngine.dir` the same
way. The two modes are
meant to agree; record that they did.

## Windows validation

Install the dependencies with the bootstrap before the first build, and again after a dependency is added:
`python build\scripts\tools\bootstrap.py`. The engine's vector kernels compile against the `highway[contrib]` port,
and a tree without it fails to compile one translation unit rather than quietly building a slower engine. The engine
loop builds the engine, its adapters, the benchmark layer and the engine's suites, and runs those suites; run both
configurations when an ABI, build or layout change requires them:

```text
build\scripts\vsenv.cmd cmake --workflow --preset engine-clang-cl-release
build\scripts\vsenv.cmd cmake --preset clang-cl-debug
build\scripts\vsenv.cmd cmake --build --preset clang-cl-debug-engine
build\scripts\vsenv.cmd ctest --preset clang-cl-debug-engine
```

The engine test preset runs every direct suite, `Test_EngineCore` to `Test_EnginePythonAdapter`, each with a storage
directory of its own. To run one by hand from `bin\clang-cl\release` or `bin\clang-cl\debug` (`bin\msvc\...` for the
Microsoft compiler's trees), set `AFTERNIGHT_TEST_STORAGE_ROOT` to a unique temporary directory outside the production
AfterNight tree first. A change to the product runs the whole tree's workflow,
`cmake --workflow --preset clang-cl-release`.

Run affected benchmark suites and the runner's dry-run in Release. Record the compiler version,
configuration, suite counts, checker results and benchmark bundle with the change.

The cases that hold that text fits - `SmallWindow.*`, `DisplaySizes.*`, `FullPages.*`, `Scaling.*`, the clipping halves
of `WindowLook.*` and `PageLayout.*`, the `NoControlIsClipped` cases - skip under the suites' platform on this host,
whose box font is no font a person sees, and Linux asserts them under `offscreen`. Run them under the native platform
after a change to what a window, a page or the readout holds, and at each gate, and record the counts:

```text
build\scripts\vsenv.cmd ctest --preset clang-cl-release-native-look
```

### The functional conformance campaign

A change to what the registry covers runs the whole campaign rather than the affected part:

```text
python build/scripts/tools/run_conformance_campaign.py --output <evidence-directory> --cmake build/cmake/clang-cl-release
```

It holds `build/scripts/tools/conformance_matrix.txt` - every direct suite, and the cases that must run and pass
in them - to the target registry in both directions, runs every registered suite from the tree's runnable directory,
and reads each one's own report rather than its exit code, because a suite that ran nothing exits zero. A suite
registered `optional` runs when the tree makes it and is reported as not made when it does not. `--check` needs nothing built and is in the
common list above.

The campaign runs each suite in the environment it was started in, and reports by name every case a
suite skipped. Six of them are the licensed-camera cases, which are pointed at their files
rather than searching for them, so a session that does not export these six variables records six
skips instead of six comparisons against the independent decoder:

```text
AFTERNIGHT_TEST_RAW_CANON, AFTERNIGHT_TEST_RAW_NIKON, AFTERNIGHT_TEST_RAW_XPRO1,
AFTERNIGHT_TEST_RAW_XT50, AFTERNIGHT_TEST_RAW_FOVEON, AFTERNIGHT_TEST_RAW_CANON_CHANNEL_BLACK
```

The last one needs a file whose per-channel black levels are not all equal; the RAW qualification
evidence names which of the local fixtures those are. The paths are host-local and are not recorded
here or in the registry, for the reason a skip is never registered either: an environmental fact
belongs to the session, and what the campaign owes is to say which cases it cost.

### The optional adapter's two configurations

The optional adapter has to be validated in both of the configurations it claims to have, because the
absent one is a code path rather than an absence. The default build links the Python runtime the
adapter adapts; `-DAFTERNIGHT_PYTHON=OFF` builds it without, and the adapter then reports itself absent and refuses
every call by name. A change that touches the adapter runs its suite in both. The absent configuration is a tree of
its own, configured from the ordinary preset with the option turned off and a runnable tree of its own, so nothing is
configured over the ordinary tree; its engine loop builds and deploys the adapter and its suite. No other run compiles
the absent configuration, and under clang-cl's `-Wall` a definition only the present one uses fails it, so a change to
the adapter builds it. Remove both of its trees afterwards: the checks read every tree under `build/cmake`.

```text
build\scripts\vsenv.cmd cmake --preset clang-cl-release -B build/cmake/python-off -DAFTERNIGHT_PYTHON=OFF -DAN_RUNNABLE_TAG=python-off
build\scripts\vsenv.cmd cmake --build build/cmake/python-off --target runtime-engine
build\scripts\vsenv.cmd ctest --test-dir build/cmake/python-off -R Test_EnginePythonAdapter
```

Both configurations pass with cases skipped rather than absent: the enabled build skips the
absent-path cases and the disabled build skips the interpreter cases, and in each one the passing
and skipped counts add up to the whole suite.

The interpreter cases need a Python installation and state where it is rather than searching for
one: `AFTERNIGHT_TEST_PYTHON_HOME` names it, and `PythonLib` beside the test executable is the
fallback,
which is where the deploy step puts one. A host with neither skips those cases and says so.

### Benchmarks and the performance campaign

How a measurement is taken and decided - the interleaving controller, the duration floor, the measurement hosts and
their thresholds, the performance and cancellation campaigns, and the reference dataset - is in
[the benchmarks guide](guides/BENCHMARKS.md). A change that claims an effect on speed or memory records there the
host, the controller's output and the decision; the performance registry's `--check` is in the common list above.

The derived inputs some rows read are prepared once, outside timing, and pinned by SHA-256 so both hosts time the same
bytes. The guided patch denoise's capture rows, for one, read a 512 x 512 crop at the centre of the Eagle and of the
Carina captures and both whole frames, every UInt16 code divided by `Float32(65535)`, from a manifest under the corpus
root that extends the raw-dump manifest:

```text
python build/scripts/tools/prepare_patch_denoise_inputs.py --corpus-root <corpus-root> --corpus-manifest <corpus-root>/RawDumps/corpus.json --out <corpus-root>/Prepared/patch-denoise-v1
```

### Transcendental providers and the backend conformance sweep

The vector transcendentals are compiled from the `highway[contrib]` port, so a tree whose
dependencies predate it fails to compile one translation unit rather than building a slower engine;
the dependency step above is what installs it.

`Test_EngineKernels` carries both halves of the evidence. `MathPrimitivesTest` measures the distance
between the compiled polynomials and the platform math library over a sweep that crosses the whole
Float32 exponent range and prints the worst distance it saw, in units in the last place, for the
exponential, the logarithm and two powers. Those printed numbers are the evidence a record of the run
quotes; a run that only says the case passed has recorded that the contract held and not what the
margin was.

`BackendConformanceTest` is the deterministic randomized differential sweep. It generates cases from
a fixed seed - shapes around every vector width, row padding, validity rules including a packed
mask, alias modes, thread counts and sample values including the exceptional ones - and runs each of
them on the reference backend and on every compiled backend this build contains and this host can
run. It reports how many backend runs it compared and how many cases both sides refused identically;
both numbers belong in the record of the run, because a sweep that compared nothing and a sweep that compared
everything print the same "OK" line otherwise. A failure names the subject, the case index and the
seed, and re-running the binary regenerates exactly that case.

The sweep is the same size on both hosts and the cases are identical, but what it covers is not:
`bench-linux` is the only measurement host whose build contains an AVX-512 rung, so it is the only
place where a compiled kernel above the packaged floor is compared with its oracle. A Windows run
that reports one candidate backend and a Linux run that reports two is the expected result rather
than a discrepancy.

### The Image Integration report in browsers

`Test_ImageIntegration` reads a report back as XML and proves its structure; what a reader sees is proved by
opening it. A change to the report's document, its stylesheet, its script or its charts
(`src/AfterNightProcesses/processes/ImageIntegration/reporting/`) writes the suite's sample reports and opens them
in Chrome and Firefox:

```text
set AFTERNIGHT_WRITE_REPORT_SAMPLES=<folder>
bin\clang-cl\release\Test_ImageIntegration.exe --gtest_filter=ReportSamples.*:ReportChartSamples.*
set NODE_PATH=%TEMP%\afternight-guide-render\node_modules
node build/scripts/render_integration_report.cjs --samples <folder> --shots <folder>
```

The two cases are skipped unless `AFTERNIGHT_WRITE_REPORT_SAMPLES` names a folder, so an ordinary run of the suite
writes nothing there; set `AFTERNIGHT_TEST_STORAGE_ROOT` for it as for any suite. The first writes every scenario's
report as the product's archiver stores it, in both forms; the second writes `report_charts.html`, a page of every
chart. The render tool opens each report from disk with the network blocked, at three widths and in both themes,
with axe-core and a print render, and exits 1 when a load fails. It uses the Node packages and the browsers of
`build/scripts/render_user_guide.cjs`, kept outside the repository; that script's header gives the setup. Record the
browsers' versions, the loads and how many failed, and attach the renders of what the change altered. Run it with
nothing else loading the host: a load is held to a time bound. A report a real run wrote is opened the same way -
`--samples` takes a folder that holds one output folder's `history/` per subfolder.
[The Image Integration report](IMAGE_INTEGRATION_REPORT.md) says what the tool fails a load on.

## Linux validation supplied by the maintainer

The agent provides the exact applicable command list. The maintainer runs it on the Linux machine and
returns the output. The bootstrap matters the same way it does on Windows and for one more reason:
`python3 build/scripts/tools/bootstrap.py` installs the `highway[contrib]` port the vector kernels compile against,
and this is the only measurement host whose build contains an AVX-512 rung, so a run here is the only place an
optimized kernel above the packaged floor is compared with its oracle. After the bootstrap, the engine's ordinary
commands are:

```text
cmake --workflow --preset engine-linux-release
cmake --preset linux-debug && cmake --build --preset linux-debug-engine && ctest --preset linux-debug-engine
```

A suite run by hand needs `AFTERNIGHT_TEST_STORAGE_ROOT` set to a unique `mktemp -d` directory and
`bin/clang/<configuration>` first in `LD_LIBRARY_PATH`, as the suites' launcher gives them. The adapter configurations
are the same two, with the `linux-release` preset in place of `clang-cl-release`. Also run this first-call case in a
process of its own and reject an empty filter:

```text
Test_EngineRuntime --gtest_filter=CpuCapabilitiesTest.DetectionIsSafeToRaceOn
```

## The sanitizer and fuzz campaigns

Each instrumentation is a preset of its own - `msvc-asan`, `linux-asan`, `linux-tsan`, `linux-fuzz` - with its own
build and runnable trees (`bin/msvc-asan`, `bin/clang-asan`, `bin/clang-tsan`, `bin/clang-fuzz`), so an ordinary tree
is never configured over and nothing is rebuilt afterwards. The sanitizer runner reads the tree that builds into its
configuration's instrumented runnable tree, or the one `--cmake` names: its runnable directory, its configuration,
and on Windows the sanitizer's runtime beside the compiler that built it, so no developer environment is needed to run
it. A runner refuses a tree configured for another instrumentation, and every binary that carries none:

```text
build\scripts\vsenv.cmd cmake --preset msvc-asan
build\scripts\vsenv.cmd cmake --build --preset msvc-asan
python build\scripts\tools\run_sanitizer_campaign.py --configuration address

cmake --preset linux-asan && cmake --build --preset linux-asan
python build/scripts/tools/run_sanitizer_campaign.py --configuration address
python build/scripts/tools/run_sanitizer_campaign.py --configuration leak

python3 build/scripts/tools/bootstrap.py --tsan-onetbb
cmake --preset linux-tsan && cmake --build --preset linux-tsan
python build/scripts/tools/run_sanitizer_campaign.py --configuration thread

python build/scripts/tools/run_fuzz_campaign.py --dump-corpus <scratch>/corpus --cmake build/cmake/linux-release
cmake --preset linux-fuzz && cmake --build --preset linux-fuzz
python build/scripts/tools/run_fuzz_campaign.py --libfuzzer --corpus <scratch>/corpus --cmake build/cmake/linux-fuzz
```

An `-engine` build preset (`msvc-asan-engine`, ...) builds the engine loop's targets alone, and `--ctest-label engine`
keeps the rows whose suite the tree's CTest labels `engine`. An instrumented tree has a `-checks` test preset and no
sweep: under CTest its suites would run without the matrix's options, and on Windows without the sanitizer's runtime.

The address tree applies `-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize=vptr` and
`-Wno-pass-failed`, and the matrix applies
`ASAN_OPTIONS=halt_on_error=1:print_stacktrace=1:detect_leaks=0:allocator_may_return_null=1` and
`UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1`. `allocator_may_return_null=1` is required because
`Test_EngineRuntime` deliberately asks the platform allocator for an impossible size and checks that the
engine returns an allocation-free failure; without the option the sanitizer runtime aborts that
`nothrow` request instead of returning null, so the suite never reaches the behavior it is testing.
That request prints `WARNING: AddressSanitizer failed to allocate 0x8000000000000046 bytes` in the
runtime suite's output, which is the case working rather than a finding. The `leak` configuration is
the same build run again with `detect_leaks=1` and `build/scripts/tools/leak_suppressions.txt`, which
names what CPython, NumPy, pybind11 and PySide6 keep past a finalized interpreter and nothing of
AfterNight's. It does not print the suppressions it used: an extension host the suites start inherits the
options, and the cases read the host's output.

On Windows the address configuration is the Microsoft compiler's instrumented build, the one the matrix's Windows
rows were proved with, whose runtime the runner finds in the toolset that built the tree. A clang-cl tree refuses the
sanitizer.

The thread tree applies `-fsanitize=thread -fno-omit-frame-pointer` and the matrix applies
`TSAN_OPTIONS=halt_on_error=1:second_deadlock_stack=1:allocator_may_return_null=1`. It refuses to configure until
`build/tsan-onetbb` holds the oneTBB instrumented with ThreadSanitizer, which `bootstrap.py --tsan-onetbb` builds, and
the runner puts that directory first on the library path itself, then the runnable tree and its `lib/`, as the suites'
launcher does: a sanitizer proves a happens-before edge by watching the code that establishes it and this engine's
edges are established inside that library. `Test_EngineCore` is skipped in that configuration because it
replaces global allocation functions and must still contain no thread-starting code, and the
adapter's suite and the library-parity suite are skipped because their concurrency crosses into
CPython and OpenCV, neither of which is instrumented here. The matrix at
`build/scripts/tools/sanitizer_matrix.txt` states every row and every reason, and
`run_sanitizer_campaign.py --check` fails a suite that has left it.

The libFuzzer tree is the third. Write each target's seeds from the ordinary tree first - the instrumented targets
have no `--dump-corpus` - then build and run the instrumented half, fifteen minutes per target. The tree builds every
library and suite with `-fsanitize=fuzzer-no-link,address,undefined`, the fuzz targets with
`-fsanitize=fuzzer,address,undefined`, and records `fuzzer+fuzzer` beside the binaries. The runner refuses to start
while a library of this product beside the targets carries no coverage counter or a target is not linked with
libFuzzer, and fails a target that crashed, that registered no module but its own, or that libFuzzer
reports blind. It starts each target with `UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1` unless the
environment gives its own, so an undefined-behaviour report is a crash with its input kept: the
tree's flags would let the sanitizer print it and go on, and the target come back clean. Each
target's output goes to `libfuzzer.log` beside its artifacts rather than into the runner, which a later
target would otherwise inherit the size of. Record each target's modules, executions and new units, and
any `crash-` or `timeout-` artifact; a finding is a defect of this engine or product unless the stack
says otherwise, and is repaired rather than suppressed.

## The private RAW dependencies

The private RAW dependencies - the RawSpeed build and the private LibRaw beside it - are a subtree of their
own. Run the bootstrap's `--raw` step and the tree's workflow after a change to them; the build deploys their runtime
with the rest. The commands, the fixture layout, the native-only
rollback, the cache proof, the timing and the sanitizer boundary recipe are maintained together in
[`build/scripts/tools/rawspeed/README.md`](../../build/scripts/tools/rawspeed/README.md). The budget
checker measures the RAW units with the private RAW headers and their enabled definition, never the
feature-disabled branch. Windows evidence does not qualify Linux Automatic: Linux Automatic keeps Sony ARW2
native, and `qualify` asserts each input's Automatic route per host. RAW qualification uses its isolated
native loader probe and does not inherit a Python interpreter's already-loaded dependency DLLs.

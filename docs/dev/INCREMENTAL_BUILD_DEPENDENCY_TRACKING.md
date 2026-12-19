# Incremental builds and stale objects

*Written 2026-08-18, when the Windows build was MSBuild's; rewritten 2026-12-18, when the build became CMake with
Ninja.*

## The short version

An incremental build can leave an object file compiled against an **older revision of a header**
while every other object in the same binary uses the current one. Nothing warns. If that header
declares a struct, the binary holds two different layouts of it, and code reads fields at the wrong
offsets: wrong values, or an access violation with no usable stack.

This is not theoretical. Under MSBuild it produced the `FrameQualityMetrics` "crash" that stood as an
open risk for three days and led to a real architectural workaround built around a bug that does
not exist. This page is the history of that failure, why the build AfterNight has now cannot
reproduce it, and what still can.

One guard remains, and it answers the route that is left: `FrameQuality.h` pins its struct layout in
a `#pragma detect_mismatch` tag, so a mixed-layout link fails with `LNK2038` rather than misbehaving
at runtime. The engine guards its own ABI differently: it states its generation in
`AfterNightEngine/Core/Version.h` (`kEngineAbiGeneration`) and reports a mismatched caller through
`engineCompatibility()` and `engineMatchesHeaders()`.

## What actually happened

`docs/dev/FRAME_WEIGHTING_INPUTS.md` and `FrameQuality.h` carried a rule: never add fields to
`FrameQualityMetrics`. Adding even 24 bytes of padding that nothing reads turned five (in fact
seven) `RegistrationTabTest` frame-exclusion tests into `0xC0000005`. Field order was irrelevant;
only the size mattered. The same padding on `RegistrationMetricRecord` was harmless. It looked
exactly like a latent memory bug sensitive to allocation layout.

It was reproduced, then falsified:

| Experiment | Result |
| --- | --- |
| Padding + incremental build | 6 access violations, 1 wrong value |
| Padding + ASan build (fresh obj dir) | all tests pass, no ASan report |
| Padding + plain build into a **fresh obj dir** | all tests pass |

The third row is the answer. Nothing about the padding is wrong; the incremental build was.

At the time `Test_ImageIntegration` compiled `RegistrationTab.cpp` itself (it now links
`AfterNightProcesses`), and that source includes `processes/ImageIntegration/model/FrameQuality.h`
on line 9. After editing the header, MSBuild
recompiled 169 objects — and not `RegistrationTab.obj`. The test executable therefore contained
`test_registration_tab.obj` and `IntegrationDataModel.obj` built with a 104-byte struct and
`RegistrationTab.obj` built with the 80-byte one. Every metrics field the tab read after `stars`
came from the wrong offset.

## Why MSBuild missed it

MSBuild did not parse includes. It replayed the read log that `FileTracker` recorded when the object
was last compiled, in `<IntDir>/<name>.tlog/CL.read.*.tlog`, and recompiled when any file in that
list was newer than the object.

`RegistrationTab.cpp`'s entry listed 618 files. A clean rebuild of the same source recorded 1118 —
and the 618 were an **exact ordered prefix** of the 1118. The log had been cut off mid-write while
the object survived, so from then on MSBuild compared the object against a dependency set that
stopped before any of the project's own headers. `stdafx.hpp` was the only file under `src/` it
still knew about.

Sixteen objects in that one intermediate directory were in this state, in two clusters seven
seconds wide (2026-08-15 21:09 and 23:14) — the set that was in flight when something cut a build
short, on a 32-thread machine building with `/m` and `/MP`. They stayed that way for three days.
Because the untracked set included the engine headers, every one of those objects had also missed the
changes to the stacking, registration, local normalization and drizzle headers of the engine of the
time — the entire no-data-contract work. `Test_ImageIntegration` was reporting green from a
binary that mixed three days of header revisions.

Until the build moved, a checker read every `.tlog` directory for logs shorter than the includes a
source cannot have skipped, and deleted the objects behind them; the build scripts ran it before
every build. It found 17 stale objects in this checkout on its first run.

## Why Ninja cannot leave it

Ninja records an object's dependencies itself, after the compile that wrote the object succeeds:
the compiler's own list of what it read (`/showIncludes` on Windows, a dependency file on Linux),
written into `.ninja_deps` beside the output's time. A compile that is cut short records nothing,
and an object whose time is newer than the record of its dependencies is rebuilt rather than
trusted. There is no log that can be left half-written while the object it describes survives, so
the condition above has no way in, and nothing needs to look for it.

## What still can happen


The tracking log is not the only way in. While verifying the layout tag, restoring
`FrameQuality.h` from a copy set its modification time *backwards* - older than objects already
built from a newer revision of it. MSBuild's dependency list was complete and correct; the
timestamp comparison simply said "up to date" and nothing recompiled. The binary ended up mixing an
80-byte and a 104-byte view of the struct exactly as before.

Anything that rewrites a source with an older timestamp does this: restoring from a backup,
`Copy-Item` or `robocopy` preserving the source's time, some archive extractions, checking out an
older revision of one file. No record of dependencies can see it - every recorded dependency is
present - which is why the layout tag is the guard rather than a second belt on the same trousers.
It caught this one at the link, unprompted:

```text
RegistrationTab.obj : error LNK2038: mismatch detected for 'FrameQualityMetricsLayout':
    value '80/8' doesn't match value '104/8' in ImageIntegrationProcess.obj
```

If you suspect it, `touch` the header - or rebuild from clean - rather than trusting the timestamps.

## What this means day to day

- **After restoring a source from anywhere other than an editor, check its timestamp.** A file
  written back with an older modification time is invisible to Ninja as it was to MSBuild.
- **A crash that appears when you change a struct, and disappears when you revert it, is a build
  artefact until proven otherwise.** Rebuild into a clean build tree before spending a day in a
  debugger — and before designing around it.
- **Do not use ASan to rule this class out.** Instrumenting requires a full rebuild, which
  silently repairs the very condition you are chasing. Here ASan came back clean and, read
  naively, would have said "no memory bug, cause unknown".

## Anti-regression

- The `RegistrationTabTest` frame-exclusion tests still double as the sensitive detector for a
  mixed-layout `FrameQualityMetrics`.
- `FrameQualityMetricsLayout.*` in `unit/test_frame_quality.cpp` pins the size, alignment and key
  field offsets that the linker tag is built from, so changing the struct without updating the tag
  fails both compilation and the suite.

The guard was verified end to end against a real build rather than reasoned about: growing the
struct without updating the tag stops at `error C2338` with the message telling you which two
numbers to change, and an object left behind at the old layout stops at the `LNK2038` quoted above
instead of reaching the test runner.

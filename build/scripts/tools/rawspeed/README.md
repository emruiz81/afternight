# RAW backend qualification

These repository-owned tools qualify the RawSpeed-accelerated RAW decoder against the native LibRaw
path: a hash-verified corpus gate, the runtime and fault checks, the native-only rollback and an
actual-engine benchmark. They use deployed engines and private packages, never local experimental
binaries or sources.
All inputs are read-only. RAW files stay outside Git. Missing files, hash mismatches, missing tools,
unexpected routes and incomplete output fail the gate instead of becoming skips.

## Inputs and independent comparisons

Supply `--root <corpus-root>` matching the manifest's relative paths or filenames, or `--paths
<local.json>`, a JSON object from manifest ID to literal path. The six established environment paths
are also recognized. `verify --download --root ...` can fetch the manifest's licensed public URLs;
it cannot supply the maintainer's six Canon/Nikon originals. All 37 identities must be available.
The manifest hash is canonical JSON, so Windows/Linux checkout line endings do not change identity.

`RawStockOracle` and `RawPrivateOracle` are separate executables linked to different libraries.
They compare complete uncropped mosaic rows and final visible samples, calibrated metadata and
CFA tables. `RawEngineBench` calls the real prepared codec through `decodeImage`. Neither oracle
uses the engine's extraction implementation. The corpus
gate checks the independent reference every time and also enforces checked-in semantic/sample
goldens. Updating packages, camera definitions, correction or numerical compiler flags requires
new qualification and a port revision change; do not regenerate goldens from the candidate alone.

RawSpeed is compiled in by default. `-DAFTERNIGHT_RAWSPEED=OFF` is only a dependency/rollback build
option. Runtime callers set `CodecReadRequest::rawDecoderPreference` to Automatic or NativeLibRaw
for each new read; an omitted override inherits the adapter default. Neither a rebuild nor context
replacement is needed. The engine owns no global setting; the application copies its synchronized
`enableRawSpeed` flag into the request.

The JSON-line `RawEngineBench` host accepts `enableRawSpeed: false/true` for runtime disable/enable,
or `preference: "native"/"automatic"/"required"` for the explicit read override. `adapterPreference`
separately sets the immutable default. `testRuntimeToggle: true` qualifies three reads in one
context while retaining their frames: on, off during the first unpack, then on again. The first
read finishes accelerated and the second uses native. The corpus gate runs this on every eligible
input, together with the ordinary independent sensor/metadata, failure and cancellation checks.

## Bootstrap and presets

`python build/scripts/tools/bootstrap.py` installs the private RAW stack with the rest of the dependencies (its `--raw`
step) into `build/vcpkg/raw/vcpkg_installed/<triplet>`. The project here has presets of its own (`CMakePresets.json`
beside it), which build the tools against the engine of the repository's tree of the same configuration -
`build/cmake/clang-cl-<config>` on Windows, the runnable tree `bin/clang/<config>` on Linux - and install them into
that tree's runnable directory (`bin/clang-cl/<config>`, `bin/clang/<config>`), from build trees under
`build/raw-qualification/`. Build the repository's tree first. A preset is run from this folder, where CMake reads the
presets; the native-only rollback has presets of its own (`windows-native-release`, `windows-native-debug`,
`linux-native-release`, `linux-native-debug`), built against a tree configured with `-DAFTERNIGHT_RAWSPEED=OFF`. The
checks run from the repository root.

## Windows

The `x64-windows-raw` triplet uses MSVC LibRaw and Visual Studio's clang-cl for RawSpeed. The repository tree's runtime
deployment validates the complete private PE import closure before copying. Build the `clang-cl-release` and
`clang-cl-debug` trees, then:

```text
cd build\scripts\tools\rawspeed && ..\..\vsenv.cmd cmake --workflow --preset windows-release
cd build\scripts\tools\rawspeed && ..\..\vsenv.cmd cmake --workflow --preset windows-debug
python build/scripts/tools/rawspeed/qualify.py qualify --bin bin/clang-cl/release --paths <local.json> --output <evidence>/release.json
python build/scripts/tools/rawspeed/qualify.py qualify --bin bin/clang-cl/debug --paths <local.json> --output <evidence>/debug.json
python build/scripts/tools/rawspeed/check_runtime.py --bin bin/clang-cl/release --config release --paths <local.json> --fault-library build/raw-qualification/windows-release/fault/afternight_rawspeed.dll --output <evidence>/runtime-release.json
python build/scripts/tools/rawspeed/check_runtime.py --bin bin/clang-cl/debug --config debug --paths <local.json> --fault-library build/raw-qualification/windows-debug/fault/afternight_rawspeedd.dll --output <evidence>/runtime-debug.json
python build/scripts/tools/rawspeed/check_cache.py
```

`check_cache.py` deliberately reinstalls only the two private packages, in the classic tree, with the clang-cl
`AN_RAW_CLANG_CL` names or else Visual Studio's own, which it finds itself. It proves clean source
builds, cache-only restore and cache misses after changing wrapper content or actual compiler bytes
at a fixed path. The compiler probe uses an isolated copy with an inert PE overlay; it never modifies
the installed VS compiler. It restores the checked-in wrapper and production package at completion.
Build the repository tree's `runtime` target again if package bytes changed. Its logs and hashes are
`build/campaigns/raw-cache-proof/`.

`check_runtime.py` copies the deployed dependency closure into an isolated temporary directory,
loads the engine with a native loader probe and checks independent stock/private symbols.
Its fault DLL exists only under `build/raw-qualification/.../fault`, is never installed/deployed, and replaces a DLL
only in the disposable directory. Seven typed faults exercise Automatic and Required: recoverable
failures reopen native once, whereas allocation/invalid/internal failures publish nothing and stop.

## Linux host

The private triplet pins `/usr/bin/clang-21` and `clang++-21`, which `bootstrap.py --system` installs. Build the
`linux-release` and `linux-debug` trees, then run these commands on the Linux benchmark host:

```text
cd build/scripts/tools/rawspeed && cmake --workflow --preset linux-release
cd build/scripts/tools/rawspeed && cmake --workflow --preset linux-debug
python3 build/scripts/tools/rawspeed/qualify.py qualify --bin bin/clang/release --root <corpus-root> --output <evidence>/release.json
python3 build/scripts/tools/rawspeed/qualify.py qualify --bin bin/clang/debug --root <corpus-root> --output <evidence>/debug.json
python3 build/scripts/tools/rawspeed/check_runtime.py --bin bin/clang/release --config release --output <evidence>/runtime-release.json
python3 build/scripts/tools/rawspeed/check_runtime.py --bin bin/clang/debug --config debug --output <evidence>/runtime-debug.json
python3 build/scripts/tools/rawspeed/sanitize.py --root <corpus-root>
```

The runtime check rejects exported private C/C++ RAW or JPEG/zlib symbols and unexpected shared
RAW/OpenMP dependencies; it loads the engine using `RTLD_GLOBAL`. The sanitizer run instruments the
two private packages into `build/raw-sanitizers/installed`, with ASan/UBSan and Debug assertions at
`-O1`, builds this folder's `linux-asan` preset against them, then runs the fixture-free native integer regression and complete independent boundary corpus and real decoder allocation injections. It does not edit a
package or vcpkg buildtree. Private package directories are pinned explicitly because vcpkg
prepends its ordinary install tree to CMake searches; an incomplete instrumented prefix is refused.
LeakSanitizer is disabled consistently with the engine host workflow;
this is not TSan evidence. Run the ordinary engine sanitizer and applicable TSan gates as documented
in `LOCAL_VALIDATION.md` as well. Keep the outputs with the evidence; Linux completion is not
inferred from a Windows run. Automatic routes every qualified mode on Windows and every one but Sony
ARW2 on Linux, where that mode did not meet the timing criterion; `qualify` asserts that route per host.

Prove the Linux source build and local cache restore before deployment. From the repository root,
retain the three install logs below. They install the private packages in vcpkg's classic tree, beside the build's own,
so removal touches only that tree's private RAW subtree. The Windows proof separately exercises wrapper and same-path
clang-cl byte invalidation, the mixed-compiler cache requirement. Linux's triplet also hashes both pinned compiler
executables.

```bash
set -euo pipefail
mkdir -p build/campaigns/raw-cache-linux
install=(./vcpkg/vcpkg install --classic afternight-libraw --triplet=x64-linux-raw
         --overlay-ports=build/vcpkg/overlay-ports --overlay-triplets=build/vcpkg/triplets --recurse)
./vcpkg/vcpkg remove --classic afternight-rawspeed:x64-linux-raw --recurse
"${install[@]}" --binarysource=clear > build/campaigns/raw-cache-linux/source.log 2>&1
./vcpkg/vcpkg remove --classic afternight-rawspeed:x64-linux-raw --recurse
"${install[@]}" > build/campaigns/raw-cache-linux/populate.log 2>&1
./vcpkg/vcpkg remove --classic afternight-rawspeed:x64-linux-raw --recurse
"${install[@]}" --only-binarycaching > build/campaigns/raw-cache-linux/restore.log 2>&1
```

## Actual-engine performance

Use the same deployed binaries as functional qualification, an otherwise idle host and the fixed
host power profile. The default is one thread per operation, two warmups, nine randomized rounds,
and width-two throughput through independent contexts. Reports retain each trial, median, range,
MAD, phase traces, actual decoder selection, engine bytes and fresh-process peak working set.
The Automatic criterion is exactness followed by at least 10% median improvement and a difference
greater than three times the sum of native/accelerated MADs. Unknown and marginal profiles stay native.

```text
python build/scripts/tools/rawspeed/qualify.py benchmark --bin bin/clang-cl/release --paths <local.json> --rounds 9 --output <evidence>/warm.json
python3 build/scripts/tools/rawspeed/qualify.py benchmark --bin bin/clang/release --root <corpus-root> --rounds 9 --output <evidence>/warm.json
python3 build/scripts/tools/rawspeed/qualify.py benchmark --bin bin/clang/release --root <corpus-root> --rounds 9 --cold-cache --output <evidence>/cold.json
```

Windows timings are warm OS-cache observations; a fresh process does not imply a cold file.
`--cold-cache` is Linux-only: it flushes/evicts just the fixture, then requires `mincore` to report
zero resident pages before every measured decode. It never purges the whole machine's cache and
fails if eviction cannot be proved. Eviction time is excluded; code pages remain warm. File hashing
is outside timing. `--only-qualified` labels a timing rerun of the 24 accelerated inputs while
still verifying all 37 inputs first; it cannot reduce a functional qualification set.

## Native-only rollback and common gates

Configure the repository's tree with `-DAFTERNIGHT_RAWSPEED=OFF`, build it with its engine preset
(`cmake --workflow --preset engine-clang-cl-release` after that configure) and build the qualification tools with
the native presets. Both omit private-package oracle targets in this mode. Keep the normal stock
dependency/deployment prerequisites. Run:

```text
python build/scripts/tools/rawspeed/native_only.py --bin bin/clang-cl/release --paths <local.json> --output <evidence>/native-only.json
```

Use the corresponding Linux paths/`python3` there. This compares all native/Automatic outputs to
the 37 goldens and requires unavailable-acceleration failures; Windows also checks the engine's
stock import identity. Configure the tree again with `-DAFTERNIGHT_RAWSPEED=ON` and build it, which deploys the
private dependency closure, to restore acceleration. Run Release/Debug RAW/image/public-header and broader affected
tests, the common checks of `LOCAL_VALIDATION.md`, deployment checker tests, include-layer and budget
tooling tests, clang-tidy and repository formatting. Record new compile units only for the host that
measured them, without replacing its existing records.

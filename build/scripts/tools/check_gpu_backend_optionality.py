# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Prove that the GPU backend stays opt-in and that the default toolchain installs no GPU SDK.

One property outranks the whole GPU proof: it must not leave a dependency behind. A contributor who
has never installed a GPU toolkit configures, builds, tests, deploys and packages the engine with every
check passing, and no GPU SDK becomes part of the documented toolchain.
That is a property of files nobody reads while it holds, so it is read here:

1. the bootstrap (`build/scripts/tools/bootstrap.py`) installs no GPU SDK by default: no platform's default steps
   include its `opencl` step, and the distribution packages its `--system` step installs on Linux name none;
2. its `opencl` step, which does install one, puts it in a vcpkg triplet of its own, where no default target's include
   or library directory can reach it;
3. the vcpkg manifests a default install reads - the root `vcpkg.json` and the private RAW stack's - name no GPU SDK,
   and the SDK the backend compiles against is installed from a manifest of its own, `build/vcpkg/opencl/vcpkg.json`,
   into a tree and a triplet of its own that no default target's include or library directory reaches; and
4. the CMake build makes it only when asked for: the root `CMakeLists.txt` declares the option `OFF`, the
   target registry records the backend and its suite as `opt-in` - made only when an option asks for them - and every
   configured tree under `build/cmake` makes the two when its cache says it was configured with the option, on
   Windows, and neither otherwise.

The configured graph's half of the same property - that no target but the backend reaches the SDK even
in an opted-in tree - is `check_build_graph.py`'s.

A GPU SDK is recognised by name, as a token rather than a substring, so a package that merely contains
the letters is not one.

Usage:
    python build/scripts/tools/check_gpu_backend_optionality.py [--repo-root <dir>]

Exits 0 when every rule holds, 1 otherwise, printing one line per problem.

Tests: build/scripts/tools/check_gpu_backend_optionality_test.py
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_graph as graph  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]

# The bootstrap, which installs every dependency; the step of it that installs the SDK, and the triplet it must install
# into. Read from the file's own constants rather than imported, so a planted repository is read as it is.
BOOTSTRAP = 'build/scripts/tools/bootstrap.py'
OPT_IN_STEP = 'opencl'
OPT_IN_TRIPLET = 'x64-windows-opencl'

# The manifests a default install reads, and the one that installs the SDK.
DEFAULT_MANIFESTS = ('vcpkg.json', 'build/vcpkg/raw/vcpkg.json')
OPT_IN_MANIFEST = 'build/vcpkg/opencl/vcpkg.json'

# The CMake build's half: the option the root definition declares, the registry that records the backend and its
# suite, and the two records' names, which a configured tree makes or does not.
CMAKE_DEFINITION = 'CMakeLists.txt'
OPTION = 'AFTERNIGHT_OPENCL'
_OPTION = re.compile(r'^\s*option\(\s*%s\s+"[^"]*"\s+(\S+)\s*\)' % OPTION, re.MULTILINE)
REGISTRY = 'build/scripts/tools/consumer_targets.txt'
BACKEND_RECORDS = ('AfterNightEngineOpenClBackend', 'Test_EngineOpenClBackend')
_RECORD = re.compile(r'^target[ \t]+(\S+)[ \t]*$')
_STATE = re.compile(r'^[ \t]+state[ \t]+(\S+)')

# The names a GPU compute SDK or its loader goes by in a vcpkg port, a distribution package or a
# toolkit: OpenCL and its distribution loader, CUDA and its compiler and libraries, SYCL and oneAPI's
# compiler, ROCm and HIP, and oneAPI Level Zero.
GPU_SDK_TOKENS = ('cuda', 'cudnn', 'dpcpp', 'hip-sdk', 'hipsdk', 'level-zero', 'nvcc', 'nvrtc', 'ocl-icd',
                  'opencl', 'rocm', 'sycl')

_TOKEN = re.compile(r'(?<![A-Za-z0-9])(%s)(?![A-Za-z0-9])'
                    % '|'.join(re.escape(token) for token in sorted(GPU_SDK_TOKENS, key=len, reverse=True)),
                    re.IGNORECASE)


def gpu_sdk_tokens(line):
    """The GPU SDK names one line uses, lowercased, sorted and without repeats."""
    return sorted({match.group(1).lower() for match in _TOKEN.finditer(line)})


def bootstrap_constants(path):
    """The literal constants the bootstrap assigns at its top level, by name."""
    import ast  # noqa: PLC0415 - read only here
    constants = {}
    for node in ast.parse(path.read_text(encoding='utf-8', errors='replace')).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                constants[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return constants


def check_bootstrap(repo_root):
    path = repo_root / BOOTSTRAP
    if not path.is_file():
        return ['%s: not found' % BOOTSTRAP]
    constants = bootstrap_constants(path)
    problems = []
    defaults = constants.get('DEFAULT_STEPS')
    if not isinstance(defaults, dict) or not defaults:
        problems.append('%s states no DEFAULT_STEPS, so nothing says what a default install installs' % BOOTSTRAP)
    else:
        for platform, steps in sorted(defaults.items()):
            if OPT_IN_STEP in steps:
                problems.append('%s installs the GPU SDK by default on %s (its %s step); the default toolchain '
                                'installs none' % (BOOTSTRAP, platform, OPT_IN_STEP))
    tokens = sorted({token for package in constants.get('SYSTEM_PACKAGES', ()) for token in gpu_sdk_tokens(package)})
    if tokens:
        problems.append('%s installs a GPU SDK from the distribution (%s); the default toolchain installs none'
                        % (BOOTSTRAP, ', '.join(tokens)))
    if OPT_IN_STEP not in constants.get('STEPS', ()):
        problems.append('%s has no %s step, so the opt-in backend has no SDK to compile against'
                        % (BOOTSTRAP, OPT_IN_STEP))
    triplet = constants.get('OPENCL_TRIPLET')
    if triplet != OPT_IN_TRIPLET:
        problems.append('%s installs the GPU SDK into %s rather than %s, where a default target could reach it'
                        % (BOOTSTRAP, triplet or 'no triplet of its own', OPT_IN_TRIPLET))
    return problems


def manifest_names(path):
    """Every port and feature name a manifest's dependency list holds, lowercased."""
    import json  # noqa: PLC0415 - read only here
    names = []
    for entry in json.loads(path.read_bytes().decode('utf-8')).get('dependencies', []):
        if isinstance(entry, str):
            entry = {'name': entry}
        names.append(entry.get('name', '').lower())
        names.extend(str(feature).lower() for feature in entry.get('features', []))
    return names


def check_manifests(repo_root):
    problems = []
    for relative in DEFAULT_MANIFESTS:
        path = repo_root / relative
        if not path.is_file():
            problems.append('%s: not found' % relative)
            continue
        tokens = sorted({token for name in manifest_names(path) for token in gpu_sdk_tokens(name)})
        if tokens:
            problems.append('%s names a GPU SDK (%s); a default install installs none' % (relative, ', '.join(tokens)))
    path = repo_root / OPT_IN_MANIFEST
    if not path.is_file():
        problems.append('%s: not found' % OPT_IN_MANIFEST)
    elif not any(gpu_sdk_tokens(name) for name in manifest_names(path)):
        problems.append('%s installs no GPU SDK, so the opt-in backend has nothing to compile against' % OPT_IN_MANIFEST)
    return problems


def check_cmake_option(repo_root):
    path = repo_root / CMAKE_DEFINITION
    if not path.is_file():
        return ['%s: not found' % CMAKE_DEFINITION]
    found = _OPTION.findall(path.read_text(encoding='utf-8', errors='replace'))
    if not found:
        return ['%s declares no %s option, so nothing states that the backend is made only when it is asked for'
                % (CMAKE_DEFINITION, OPTION)]
    if [value.upper() for value in found] != ['OFF']:
        return ['%s declares %s %s by default; the backend is made only when it is asked for'
                % (CMAKE_DEFINITION, OPTION, ', '.join(found))]
    return []


def record_states(text):
    """{name: state} of every record of the target registry."""
    states = {}
    current = None
    for line in text.splitlines():
        record = _RECORD.match(line)
        if record:
            current = record.group(1)
            states[current] = ''
            continue
        state = _STATE.match(line)
        if state and current is not None:
            states[current] = state.group(1)
    return states


def check_registry_records(repo_root):
    path = repo_root / REGISTRY
    if not path.is_file():
        return ['%s: not found' % REGISTRY]
    states = record_states(path.read_text(encoding='utf-8', errors='replace'))
    problems = []
    for name in BACKEND_RECORDS:
        if name not in states:
            problems.append('%s has no record of %s, so no option decides whether a tree makes it'
                            % (pathlib.PurePosixPath(REGISTRY).name, name))
        elif states[name] != 'opt-in':
            problems.append('%s records %s as %s, where every tree would make it; the backend and its suite are opt-in'
                            % (pathlib.PurePosixPath(REGISTRY).name, name, states[name] or 'no state'))
    return problems


def check_cmake_trees(repo_root):
    """Every configured tree makes the backend and its suite as the option it was configured with says.

    A tree configured with the option makes both on Windows and neither elsewhere, where the build makes the backend for
    no platform; one configured without it makes neither. Read from each tree's File API reply - its cache and the
    targets it makes - so a tree is judged by the configure that wrote it.
    """
    problems = []
    for label, directory in graph.cmake_tree_directories(str(repo_root)):
        try:
            reply = graph.read_cmake_reply(directory)
        except graph.CMakeReplyError as error:
            problems.append(str(error))
            continue
        if reply is None:
            continue
        made = [name for name in BACKEND_RECORDS if name in reply.targets]
        opted = graph.cmake_option_on(reply.cache.get(OPTION, ''))
        windows = graph.cmake_compiler(reply) in ('msvc', 'clang-cl')
        if not opted or not windows:
            if made:
                problems.append('%s is configured without %s%s and makes %s'
                                % (label, OPTION, '' if not opted else ' on Windows', ', '.join(made)))
        elif made and len(made) != len(BACKEND_RECORDS):
            left = [name for name in BACKEND_RECORDS if name not in made]
            problems.append('%s is configured with %s and makes %s without %s'
                            % (label, OPTION, ', '.join(made), ', '.join(left)))
        elif not made:
            problems.append('%s is configured with %s and makes neither %s' % (label, OPTION, ' nor '.join(BACKEND_RECORDS)))
    return problems


def check(repo_root):
    return (check_bootstrap(repo_root) + check_manifests(repo_root) + check_cmake_option(repo_root)
            + check_registry_records(repo_root) + check_cmake_trees(repo_root))


def main(argv=None, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--repo-root', default=str(REPO_ROOT),
                        help='repository root to check; defaults to the one containing this script')
    arguments = parser.parse_args(argv)
    out = stream if stream is not None else sys.stdout

    problems = check(pathlib.Path(arguments.repo_root).resolve())
    for problem in problems:
        print(problem, file=out)
    if problems:
        print('%d GPU backend optionality problem(s)' % len(problems), file=out)
        return 1
    print('GPU backend optionality holds: no GPU SDK in a default install, the bootstrap\'s %s step installs it into '
          '%s, and the build makes the backend only under %s' % (OPT_IN_STEP, OPT_IN_TRIPLET, OPTION), file=out)
    return 0


if __name__ == '__main__':
    sys.exit(main())

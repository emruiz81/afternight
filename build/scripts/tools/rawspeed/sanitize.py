# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Run the private RAW boundary under the address and undefined-behaviour sanitizers (Linux).

The private packages are instrumented from what their ports installed - the patched source and the recipe each keeps
under share/<port>/ - without editing a package or a vcpkg build tree:

1. afternight-rawspeed, then afternight-libraw, each configured again from its recipe with the sanitizers, Debug
   assertions at -O1 and static libraries, and installed into build/raw-sanitizers/installed. The wrapper is pinned to
   the instrumented engine package, because vcpkg puts its own installed tree first on every package search;
2. the qualification project's `linux-asan` preset builds the boundary's regression and corpus driver against them; and
3. RawNativeTests runs, the fixture-free native integer regression, then boundary.py over the corpus with the arguments
   given here (`--root <corpus-root>` or `--paths <local.json>`), its evidence written to
   build/raw-sanitizers/evidence.json.

LeakSanitizer is off, as in the engine's own sanitizer rows; this is no ThreadSanitizer evidence.

Usage:
    python3 build/scripts/tools/rawspeed/sanitize.py [--dry-run] [boundary.py arguments...]

Tests: build/scripts/tools/rawspeed/sanitize_test.py
"""

from __future__ import annotations

import argparse
import dataclasses
import os
import pathlib
import subprocess
import sys

REPO_ROOT = str(pathlib.Path(__file__).resolve().parents[4])

# The private RAW manifest's installed tree and its triplet's, whose share/<port>/ holds each package's source and
# recipe.
RAW_TREE = 'build/vcpkg/raw/vcpkg_installed'
RAW_PREFIX = RAW_TREE + '/x64-linux-raw'
PORTS = ('afternight-rawspeed', 'afternight-libraw')
FLAGS = '-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize=vptr'
PRESET = 'linux-asan'
ASAN_OPTIONS = 'detect_leaks=0:halt_on_error=1:print_stacktrace=1:allocator_may_return_null=1'
UBSAN_OPTIONS = 'print_stacktrace=1:halt_on_error=1'


@dataclasses.dataclass
class Step:
    argv: list
    cwd: str | None = None
    environment: dict = dataclasses.field(default_factory=dict)

    def text(self):
        prefix = ''.join('%s=%s ' % item for item in sorted(self.environment.items()))
        where = '(in %s) ' % self.cwd if self.cwd else ''
        return where + prefix + ' '.join(self.argv)


def _path(root, *parts):
    return os.path.join(root, *[piece for part in parts for piece in part.split('/')])


def commands(repo_root, boundary_arguments):
    """Every command of one run, in order."""
    raw = _path(repo_root, RAW_PREFIX)
    work = _path(repo_root, 'build/raw-sanitizers')
    installed = os.path.join(work, 'installed')
    common = ['-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Debug', '-DCMAKE_C_COMPILER=/usr/bin/clang-21',
              '-DCMAKE_CXX_COMPILER=/usr/bin/clang++-21', '-DCMAKE_C_FLAGS=' + FLAGS, '-DCMAKE_CXX_FLAGS=' + FLAGS,
              '-DCMAKE_EXE_LINKER_FLAGS=' + FLAGS, '-DBUILD_SHARED_LIBS=OFF',
              '-DCMAKE_PREFIX_PATH=%s;%s' % (installed, raw),
              '-DCMAKE_TOOLCHAIN_FILE=' + _path(repo_root, 'vcpkg/scripts/buildsystems/vcpkg.cmake'),
              '-DVCPKG_TARGET_TRIPLET=x64-linux-raw',
              '-DVCPKG_OVERLAY_TRIPLETS=' + _path(repo_root, 'build/vcpkg/triplets'), '-DVCPKG_MANIFEST_MODE=OFF',
              '-DVCPKG_INSTALLED_DIR=' + _path(repo_root, RAW_TREE)]
    steps = []
    for port in PORTS:
        build = os.path.join(work, port)
        pinned = []
        if port == 'afternight-libraw':
            pinned = ['-DAfterNightRawSpeed_DIR=' + os.path.join(installed, 'share', 'afternight-rawspeed')]
        steps.append(Step(['cmake', '--fresh', '-S', os.path.join(raw, 'share', port, 'recipe'), '-B', build]
                          + common + pinned + ['-DRAW_SOURCE=' + os.path.join(raw, 'share', port, 'source')]))
        steps.append(Step(['cmake', '--build', build, '--parallel', '4']))
        steps.append(Step(['cmake', '--install', build, '--prefix', installed]))
    project = _path(repo_root, 'build/scripts/tools/rawspeed')
    boundary = _path(repo_root, 'build/raw-qualification', PRESET)
    steps.append(Step(['cmake', '--preset', PRESET, '--fresh'], cwd=project))
    steps.append(Step(['cmake', '--build', '--preset', PRESET], cwd=project))
    environment = {'ASAN_OPTIONS': ASAN_OPTIONS, 'UBSAN_OPTIONS': UBSAN_OPTIONS}
    steps.append(Step([os.path.join(boundary, 'RawNativeTests')], environment=environment))
    steps.append(Step([sys.executable if sys.executable else 'python3', os.path.join(project, 'boundary.py'),
                       '--bin', boundary,
                       '--wrapper', os.path.join(installed, 'tools', 'afternight-rawspeed', 'AnRawSpeedTests'),
                       '--output', os.path.join(work, 'evidence.json')] + list(boundary_arguments),
                      environment=environment))
    return steps


def main(argv=None, stream=None, repo_root=REPO_ROOT, platform=sys.platform):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--dry-run', action='store_true', help='print the commands and run none')
    arguments, boundary_arguments = parser.parse_known_args(argv)
    out = stream if stream is not None else sys.stdout
    steps = commands(repo_root, boundary_arguments)
    if arguments.dry_run:
        for step in steps:
            print(step.text(), file=out)
        return 0
    if not platform.startswith('linux'):
        print('the private RAW boundary is run under the sanitizers on Linux alone, the host its triplet builds for',
              file=out)
        return 2
    for step in steps:
        print(step.text(), file=out, flush=True)
        environment = dict(os.environ)
        environment.update(step.environment)
        completed = subprocess.run(step.argv, cwd=step.cwd, env=environment, check=False)
        if completed.returncode != 0:
            print('%s exited %d' % (step.argv[0], completed.returncode), file=out)
            return completed.returncode
    return 0


if __name__ == '__main__':
    sys.exit(main())

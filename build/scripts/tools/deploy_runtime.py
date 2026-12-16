# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Puts beside a CMake tree's binaries what they load at run time.

    python build/scripts/tools/deploy_runtime.py --manifest <file>

The CMake build writes one manifest per deployment target into its tree (cmake/AfterNightRuntime.cmake), and the
target runs this over it once the binaries it names are built: `runtime` for everything the tree makes, which `all`
includes, and `runtime-engine` for the engine loop's targets alone. The manifest is JSON:

    {"format": 1, "system": "windows" | "linux", "configuration": "release" | "debug",
     "destination": <the runnable tree>,
     "binaries": [<every binary the tree built for the deployment>],
     "libraries": [<a run-time library, deployed by its own name>],
     "files": [{"source": <a file>, "destination": <its path in the runnable tree>, "program": true, if it is one}],
     "trees": [{"source": <a folder>, "destination": <its path in the runnable tree>}],
     "search": [<the folders the dependencies' run-time libraries are found in>],
     "raw": null | {"triplet": <the vcpkg triplet the tree links>}}

What it deploys, in order:

1. With `raw`, the private RAW runtime, through deploy_raw_deps.py's own checked walk of that closure.
2. Every file the manifest declares - the run-time libraries of the imported targets the binaries link, and what a
   target states it loads (a tool it starts, an interpreter's library) - and every folder, mirrored: a file its source
   no longer holds is removed from the copy, so a deployment never keeps what was dropped. A program, a tool a binary
   starts, is deployed executable outside Windows whatever its installed copy's mode: Crashpad's handler is installed
   without its execute bit on Linux.
3. On Windows, the libraries the binaries import that nothing above deployed: each image's import table is read, and an
   import is satisfied by a binary of the tree, by a declared file, by the RAW runtime, by the first search folder that
   holds it - copied, and its own imports read in turn - or by the system. An import none of them holds fails the
   step, naming the image that imports it. A library loaded on demand (a delay-load import) may be absent. The Visual
   C++ runtime is never taken from a search folder: it is the toolset's to deploy, never a dependency's private copy.

Every source is checked, and every import resolved, before anything is copied; a file is copied only when it is
missing or differs from its source in size or time, or is a program that cannot be run. Linux has no import walk here:
its suites find the system's and the distribution's libraries where they are installed.

Exits 0 when deployed, 1 when a source is missing, an import cannot be satisfied or the manifest cannot be read.

Tests: build/scripts/tools/deploy_runtime_test.py
"""

from __future__ import annotations

import argparse
import collections
import json
import os
import pathlib
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import deploy_raw_deps  # noqa: E402

MANIFEST_FORMAT = 1

# The images whose import tables are read: a program, a library and an extension module of an interpreter.
IMAGE_SUFFIXES = ('.dll', '.exe', '.pyd')

# The Visual C++ runtime's libraries, which only the toolset's own redistributable provides.
VISUAL_CPP_RUNTIME = ('msvcp140', 'vcruntime140', 'concrt140', 'vccorlib140')

Result = collections.namedtuple('Result', 'copied removed unchanged planned')


class DeployError(Exception):
    """A deployment that cannot be made as its manifest states."""


def windows_system_library(name):
    """Whether Windows itself provides a library: an API set, or a file of the system directory."""
    lowered = name.lower()
    if lowered.startswith(('api-ms-win-', 'ext-ms-win-')):
        return True
    system = os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32')
    return os.path.isfile(os.path.join(system, lowered))


def _raw_deployer(configuration, destination, triplet):
    return deploy_raw_deps.deploy(configuration, 'cmake', destination=pathlib.Path(destination),
                                  general_triplet=triplet)


# The execute bits a program is deployed with, for whoever may read it.
EXECUTE = 0o111


def _changed(source, target, program=False):
    if not target.is_file():
        return True
    left, right = source.stat(), target.stat()
    if program and right.st_mode & EXECUTE != EXECUTE:
        return True
    return left.st_size != right.st_size or int(left.st_mtime) != int(right.st_mtime)


def _make_executable(path):
    mode = path.stat().st_mode
    path.chmod(mode | ((mode & 0o444) >> 2))


def _image(path):
    return path.suffix.lower() in IMAGE_SUFFIXES


def _imports(path):
    try:
        return deploy_raw_deps.pe_import_tables(path)
    except (ValueError, IndexError, OSError) as error:
        raise DeployError('%s cannot be read as an x64 image: %s' % (path, error)) from error


def read_manifest(path):
    try:
        with open(path, encoding='utf-8') as handle:
            manifest = json.load(handle)
    except (OSError, ValueError) as error:
        raise DeployError('the manifest %s cannot be read: %s' % (path, error)) from error
    if manifest.get('format') != MANIFEST_FORMAT:
        raise DeployError('%s is a manifest of format %r; this tool reads format %d' % (path, manifest.get('format'),
                                                                                         MANIFEST_FORMAT))
    return manifest


def deploy(manifest, system_library=None, raw_deployer=None):
    """Deploys one manifest; returns what was copied and removed. Raises DeployError before copying anything when a
    source is missing or an import cannot be satisfied (the RAW runtime's own step aside, which checks its closure
    before it copies)."""
    destination = pathlib.Path(manifest['destination'])
    windows = manifest.get('system') == 'windows'
    system_library = system_library or windows_system_library
    raw_deployer = raw_deployer or _raw_deployer

    problems = []
    binaries = [pathlib.Path(path) for path in manifest.get('binaries', []) if path]
    files = []
    declared = set()
    for library in manifest.get('libraries', []):
        if not library:
            continue
        source = pathlib.Path(library)
        # A library the tree builds is where it is deployed already, and is a binary of the tree whether or not a record
        # of the registry made it: a third-party project built in the tree writes its library there too, and only the
        # run-time list of a target that links it names it.
        if os.path.normcase(os.path.abspath(source.parent)) == os.path.normcase(os.path.abspath(destination)):
            if os.path.normcase(os.path.abspath(source)) not in {os.path.normcase(os.path.abspath(binary))
                                                                for binary in binaries}:
                binaries.append(source)
            continue
        if not source.is_file():
            problems.append('%s does not exist; the dependency steps install it' % source)
        if os.path.normcase(source.name) not in declared:
            declared.add(os.path.normcase(source.name))
            files.append((source, destination / source.name, False))
    for entry in manifest.get('files', []):
        if not entry.get('source'):
            continue
        source = pathlib.Path(entry['source'])
        if not source.is_file():
            problems.append('%s does not exist; the dependency steps install it' % source)
        files.append((source, destination / entry['destination'], bool(entry.get('program'))))
    for binary in binaries:
        if not binary.is_file():
            problems.append('%s is not built; build the tree before deploying it' % binary)
    trees = []
    for entry in manifest.get('trees', []):
        source = pathlib.Path(entry['source'])
        if not source.is_dir():
            problems.append('the folder %s does not exist; the dependency steps install it' % source)
        trees.append((source, destination / entry['destination']))
    if problems:
        raise DeployError('\n'.join(problems))

    # Where each name a binary can import comes from, lower-cased as import tables state them.
    provided = {binary.name.lower(): binary for binary in binaries}
    for source, target, _program in files:
        provided.setdefault(target.name.lower(), source)
    raw = manifest.get('raw')
    if windows and raw:
        for library in raw_deployer(manifest.get('configuration', 'release'), destination, raw.get('triplet')):
            provided.setdefault(pathlib.Path(library).name.lower(), pathlib.Path(library))
    searched = {}
    for folder in manifest.get('search', []):
        if os.path.isdir(folder):
            for entry in sorted(os.listdir(folder)):
                searched.setdefault(entry.lower(), pathlib.Path(folder) / entry)

    copies = list(files)
    if windows:
        pending = collections.deque(path for path in binaries if _image(path))
        pending.extend(source for source, _target, _program in files if _image(source))
        read = set()
        while pending:
            image = pending.popleft()
            key = os.path.normcase(str(image))
            if key in read:
                continue
            read.add(key)
            imports, delayed = _imports(image)
            for name, required in sorted([(name, True) for name in imports] + [(name, False) for name in delayed]):
                if name in provided:
                    if provided[name] not in binaries and _image(provided[name]):
                        pending.append(provided[name])
                    continue
                if name in searched and not name.startswith(VISUAL_CPP_RUNTIME):
                    provided[name] = searched[name]
                    copies.append((searched[name], destination / searched[name].name, False))
                    pending.append(searched[name])
                    continue
                if system_library(name) or not required:
                    continue
                problems.append('%s imports %s, which no binary of the tree, no declared file, no search folder and '
                                'not the system holds' % (image, name))
        if problems:
            raise DeployError('\n'.join(problems))

    copied, removed, unchanged = [], [], 0
    for source, target, program in copies:
        program = program and not windows
        if _changed(source, target, program):
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, target)
            if program:
                _make_executable(target)
            copied.append(str(target))
        else:
            unchanged += 1
    for source, target in trees:
        kept = set()
        for path in sorted(source.rglob('*')):
            relative = path.relative_to(source)
            kept.add(os.path.normcase(str(relative)))
            if path.is_dir():
                continue
            copy = target / relative
            if _changed(path, copy):
                copy.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, copy)
                copied.append(str(copy))
            else:
                unchanged += 1
        if target.is_dir():
            for path in sorted(target.rglob('*'), key=lambda item: len(item.parts), reverse=True):
                if os.path.normcase(str(path.relative_to(target))) in kept:
                    continue
                if path.is_dir():
                    if not any(path.iterdir()):
                        path.rmdir()
                else:
                    path.unlink()
                    removed.append(str(path))
    return Result(copied, removed, unchanged, [(source, target) for source, target, _program in copies])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n\n', 1)[0])
    parser.add_argument('--manifest', required=True, help='the manifest the CMake build wrote for a deployment')
    options = parser.parse_args(argv)
    try:
        manifest = read_manifest(options.manifest)
        result = deploy(manifest)
    except (DeployError, FileNotFoundError, ValueError) as error:
        print('deploy_runtime: %s' % error, file=sys.stderr)
        return 1
    print('Deployed %d files into %s (%d unchanged, %d removed)' % (len(result.copied), manifest['destination'],
                                                                     result.unchanged, len(result.removed)))
    return 0


if __name__ == '__main__':
    sys.exit(main())

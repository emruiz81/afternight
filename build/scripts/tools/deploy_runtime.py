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
     "owned": [<a folder of the runnable tree the deployment replaces whole>],
     "folders": [<a folder the deployment makes, which may stay empty>],
     "required": [<a file or folder that must exist for the deployment to be made>],
     "search": [<the folders the dependencies' run-time libraries are found in>],
     "provided": [<a library a run puts on the binaries' path, which no deployment copies>],
     "raw": null | {"triplet": <the vcpkg triplet the tree links>, "private": <the private RAW triplet's installed tree>,
             "general": <the general triplet's installed tree>},
     "qt": null | {"deploy": <windeployqt>, "libraries": <Qt's folder of libraries>, "plugins": [<a plugin>]},
     "closure": null | {"roots": [<a binary>], "copies": [<a binary>], "into": <a folder of the runnable tree>,
                        "plugins": <a folder of the runnable tree>, "qt": <Qt's folder of libraries>},
     "launcher": null | {"template": <a file>, "destination": <its name>, "program": <the program it starts>}}

What it deploys, in order:

1. On Linux, nothing while a process of the runnable tree runs: a library replaced under a live process is the one it
   faults in next. A process is the tree's when its executable is there, deleted or not.
2. With `raw`, the private RAW runtime, through deploy_raw_deps.py's own checked walk of that closure.
3. Every file the manifest declares - the run-time libraries of the imported targets the binaries link, and what a
   target states it loads (a tool it starts, an interpreter's library and modules) - and every folder's files, a folder
   named twice merged, the later one winning a name both hold, and a placeholder (`.gitkeep`) never deployed. A program,
   a tool a binary starts, is deployed executable outside Windows whatever its installed copy's mode: Crashpad's handler
   is installed without its execute bit on Linux. A link in a folder is deployed as the same link outside Windows.
4. On Windows, the libraries the binaries import that nothing above deployed: each image's import table is read, and an
   import is satisfied by a binary of the tree, by a declared file, by the RAW runtime, by Qt, by the first search
   folder that holds it - copied, and its own imports read in turn - by the run, when `provided` names it (an
   instrumented tree's sanitizer runtime, which the campaign runner takes from the toolset that built the tree), or by
   the system. An import none of them holds
   fails the step, naming the image that imports it. A library loaded on demand (a delay-load import) may be absent. The
   Visual C++ runtime is never taken from a search folder: it is the toolset's to deploy, never a dependency's private
   copy.
5. With `qt` (Windows), Qt itself, by Qt's own tool: windeployqt runs once over every binary at the top of the tree that
   imports a library of Qt's folder, without translations and with the plugins `qt` names, and every Qt library a
   binary imports must be in the tree afterwards. A Qt library a target declares is left to it: Qt's package declares
   every module a target links, and windeployqt deploys what the binaries import (and the plugins, the graphics
   libraries and the redistributable it decides on from the environment it runs in, the build's).
6. With `closure` (Linux), the libraries the loader resolves for its roots, for every file below its `plugins` folder
   and for every file of its `into` folder, copied into that folder once by name - a Qt library from the build's Qt,
   which is searched first, and never the C runtime's own libraries the system carries; and each of its `copies`
   copied there by name too.
7. With `launcher` (Linux), the launcher written from its template, `@AFTERNIGHT_PROGRAM@` read as the program it
   starts, executable.
8. Every folder `folders` names, made; and in every folder `owned` names, whatever the deployment did not put there and
   is not a binary of the tree or a binary's symbols, removed - a package a source no longer holds, a library an
   earlier deployment needed. A folder no deployment owns is never swept: the engine loop's deployment and the whole
   tree's write the same runnable tree, and the whole tree's owns the folders both write.

Every source is checked, and every import resolved, before anything is copied; a file is copied only when it is
missing or differs from its source in size or time, or is a program that cannot be run, and a copy that fails fails the
step, naming the file.

Exits 0 when deployed, 1 when a source is missing, an import cannot be satisfied, a copy fails, a process of the tree
runs or the manifest cannot be read.

Tests: build/scripts/tools/deploy_runtime_test.py, build/scripts/tools/linux_deploy_guard_test.py
"""

from __future__ import annotations

import argparse
import collections
import json
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import deploy_raw_deps  # noqa: E402

MANIFEST_FORMAT = 1

# The images whose import tables are read: a program, a library and an extension module of an interpreter.
IMAGE_SUFFIXES = ('.dll', '.exe', '.pyd')

# The Visual C++ runtime's libraries, which only the toolset's own redistributable provides.
VISUAL_CPP_RUNTIME = ('msvcp140', 'vcruntime140', 'concrt140', 'vccorlib140')

# The libraries of the C runtime every Linux system carries, which a deployment never copies: the loader's own
# companions, by the start of their names.
LINUX_SYSTEM_LIBRARIES = ('libc.so', 'libpthread.so', 'libdl.so', 'librt.so', 'libm.so', 'libresolv.so', 'libgcc_s.so',
                          'libcrypt.so')

# A placeholder that keeps an empty folder in the repository, and nothing a deployment carries.
PLACEHOLDER = '.gitkeep'

# The symbol files a binary of the tree may have beside it.
SYMBOL_SUFFIXES = ('.pdb', '.debug')

# The name in a launcher's template that is the program it starts.
LAUNCHER_PROGRAM = '@AFTERNIGHT_PROGRAM@'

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


def _raw_deployer(configuration, destination, trees):
    return deploy_raw_deps.deploy(configuration, 'cmake', destination=pathlib.Path(destination),
                                  private_root=trees.get('private'), general_root=trees.get('general'),
                                  general_triplet=trees.get('triplet'))


def run_windeployqt(command):
    """Runs Qt's deployment tool; returns its exit status and what it printed."""
    try:
        completed = subprocess.run(command, capture_output=True, text=True, check=False)
    except OSError as error:
        return 1, str(error)
    return completed.returncode, completed.stdout + completed.stderr


def ldd_needed(path, library_path):
    """The libraries the loader resolves for one file, as `ldd` prints them: every one it found a file for.

    @param path the binary.
    @param library_path the folder searched first, as LD_LIBRARY_PATH: the build's Qt.
    @return the resolved files, absolute.
    """
    environment = dict(os.environ)
    environment['LD_LIBRARY_PATH'] = library_path + (':' + environment['LD_LIBRARY_PATH']
                                                     if environment.get('LD_LIBRARY_PATH') else '')
    completed = subprocess.run(['ldd', str(path)], capture_output=True, text=True, env=environment, check=False)
    resolved = []
    for line in completed.stdout.splitlines():
        fields = line.split()
        if len(fields) >= 3 and fields[1] == '=>' and fields[2].startswith('/'):
            resolved.append(fields[2])
    return resolved


def linux_processes(proc='/proc'):
    """Every process this host runs, with the executable it was started from, as (pid, path)."""
    found = []
    try:
        entries = os.listdir(proc)
    except OSError:
        return found
    for entry in entries:
        if not entry.isdigit():
            continue
        try:
            found.append((int(entry), os.readlink(os.path.join(proc, entry, 'exe'))))
        except OSError:
            continue
    return found


# The execute bits a program is deployed with, for whoever may read it.
EXECUTE = 0o111


def _runnable(path):
    """Whether a file can be run by whoever may read it; on Windows, where no mode says so, always."""
    return os.name == 'nt' or path.stat().st_mode & EXECUTE == EXECUTE


def _changed(source, target, program=False):
    if not target.is_file():
        return True
    left, right = source.stat(), target.stat()
    if program and not _runnable(target):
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


def _key(path):
    return os.path.normcase(os.path.abspath(path))


def _inside(path, folder):
    path, folder = _key(path), _key(folder)
    return path == folder or path.startswith(folder.rstrip(os.sep) + os.sep)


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


def refuse_while_the_tree_runs(destination, processes):
    running = []
    for pid, executable in processes():
        if executable.endswith(' (deleted)'):
            executable = executable[:-len(' (deleted)')]
        if _inside(executable, destination):
            running.append('%s (%d)' % (executable, pid))
    if running:
        raise DeployError('refusing to deploy into %s while a process of it runs - its libraries would be replaced under '
                          'it: %s; close it first' % (destination, ', '.join(sorted(running))))


def _tree_files(source):
    """The files and links of one folder, as {path in the folder: file}, a placeholder left out."""
    found = {}
    for base, directories, names in os.walk(source):
        directories.sort()
        for name in list(directories):
            path = pathlib.Path(base) / name
            if path.is_symlink():
                directories.remove(name)
                found[str(path.relative_to(source))] = path
        for name in sorted(names):
            if name == PLACEHOLDER:
                continue
            path = pathlib.Path(base) / name
            found[str(path.relative_to(source))] = path
    return found


def _copy(source, target, windows, program=False, link=False):
    """Copies one file - with `link`, outside Windows, a link is reproduced as one instead - and returns whether
    anything was written."""
    if link and not windows and source.is_symlink():
        link = os.readlink(source)
        if target.is_symlink() and os.readlink(target) == link:
            return False
        try:
            target.parent.mkdir(parents=True, exist_ok=True)
            if target.is_symlink() or target.is_file():
                target.unlink()
            os.symlink(link, target)
        except OSError as error:
            raise DeployError('%s could not be linked as %s: %s' % (target, link, error)) from error
        return True
    program = program and not windows
    if not _changed(source, target, program):
        return False
    try:
        target.parent.mkdir(parents=True, exist_ok=True)
        # The file itself, never into a folder of its name.
        shutil.copyfile(source, target)
        shutil.copystat(source, target)
        if program:
            _make_executable(target)
    except OSError as error:
        raise DeployError('%s could not be copied to %s: %s' % (source, target, error)) from error
    return True


def deploy(manifest, system_library=None, raw_deployer=None, run_qt=None, needed=None, processes=None):
    """Deploys one manifest; returns what was copied and removed. Raises DeployError before copying anything when a
    process of the tree runs, a source is missing or an import cannot be satisfied (the RAW runtime's own step aside,
    which checks its closure before it copies), and when a copy fails."""
    destination = pathlib.Path(manifest['destination'])
    windows = manifest.get('system') == 'windows'
    system_library = system_library or windows_system_library
    raw_deployer = raw_deployer or _raw_deployer
    run_qt = run_qt or run_windeployqt
    needed = needed or ldd_needed
    processes = processes or linux_processes

    if not windows:
        refuse_while_the_tree_runs(destination, processes)

    qt = manifest.get('qt') if windows else None
    qt_folder = _key(qt['libraries']) if qt else None
    qt_names = ({entry.lower(): entry for entry in os.listdir(qt['libraries'])}
                if qt and os.path.isdir(qt['libraries']) else {})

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
        if _key(source.parent) == _key(destination):
            if _key(source) not in {_key(binary) for binary in binaries}:
                binaries.append(source)
            continue
        # Qt's own libraries are its deployment tool's.
        if qt_folder and _key(source.parent) == qt_folder:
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
    trees = collections.OrderedDict()
    for entry in manifest.get('trees', []):
        source = pathlib.Path(entry['source'])
        if not source.is_dir():
            problems.append('the folder %s does not exist; the dependency steps install it' % source)
            continue
        for relative, path in _tree_files(source).items():
            target = destination / entry['destination'] / relative
            trees.pop(_key(target), None)
            trees[_key(target)] = (path, target)
    for required in manifest.get('required', []):
        if not os.path.exists(required):
            problems.append('%s does not exist; the dependency steps install it' % required)
    launcher = manifest.get('launcher') if not windows else None
    if launcher and not os.path.isfile(launcher['template']):
        problems.append('the launcher\'s template %s does not exist' % launcher['template'])
    if problems:
        raise DeployError('\n'.join(problems))

    # Where each name a binary can import comes from, lower-cased as import tables state them.
    provided = {binary.name.lower(): binary for binary in binaries}
    for source, target, _program in files:
        provided.setdefault(target.name.lower(), source)
    raw = manifest.get('raw')
    if windows and raw:
        for library in raw_deployer(manifest.get('configuration', 'release'), destination, raw):
            provided.setdefault(pathlib.Path(library).name.lower(), pathlib.Path(library))
    provided_by_run = {name.lower() for name in manifest.get('provided', [])}
    searched = {}
    for folder in manifest.get('search', []):
        if os.path.isdir(folder):
            for entry in sorted(os.listdir(folder)):
                searched.setdefault(entry.lower(), pathlib.Path(folder) / entry)

    copies = list(files)
    qt_images, qt_imports = [], set()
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
                if name in qt_names:
                    qt_imports.add(qt_names[name])
                    if image in binaries and _key(image.parent) == _key(destination) and image not in qt_images:
                        qt_images.append(image)
                    continue
                if name in provided_by_run:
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
    planned = set()
    for source, target, program, link in ([entry + (False,) for entry in copies]
                                          + [(path, target, False, True) for path, target in trees.values()]):
        # A file two declarations name is the first one's.
        if _key(target) in planned:
            continue
        planned.add(_key(target))
        if _copy(source, target, windows, program, link):
            copied.append(str(target))
        else:
            unchanged += 1

    if qt_images:
        command = [qt['deploy'], '--no-translations']
        if qt.get('plugins'):
            command += ['--include-plugins', ','.join(qt['plugins'])]
        command += [str(image) for image in qt_images]
        code, output = run_qt(command)
        if code != 0:
            raise DeployError('windeployqt failed (exit %d) deploying Qt for %s:\n%s'
                              % (code, ', '.join(image.name for image in qt_images), output.strip()))
        absent = sorted(name for name in qt_imports if not (destination / name).is_file())
        if absent:
            raise DeployError('windeployqt did not deploy %s, which the binaries import' % ', '.join(absent))

    closure = manifest.get('closure') if not windows else None
    if closure:
        into = destination / closure.get('into', 'lib')
        library_path = closure.get('qt', '')
        built = {_key(binary) for binary in binaries}
        # What the folder holds: what this deployment put there and what the tree built there. A file an earlier
        # deployment left is neither, and is swept below unless the closure needs it again.
        held = {path.name: path for path in (sorted(into.iterdir()) if into.is_dir() else [])
                if path.is_file() and (_key(path) in planned or _key(path) in built)}
        plugins = destination / closure['plugins'] if closure.get('plugins') else None
        roots = [pathlib.Path(path) for path in closure.get('roots', [])]
        if plugins and plugins.is_dir():
            roots += sorted(path for path in plugins.rglob('*') if path.is_file() and _key(path) in planned)
        found = collections.OrderedDict()
        for copy in closure.get('copies', []):
            if pathlib.Path(copy).name not in held:
                found.setdefault(pathlib.Path(copy).name, pathlib.Path(copy))

        # Every root, then what the folder holds, then each library found, read once: what the loader resolves for
        # one of them that the folder does not hold yet is found for it.
        queue = roots + list(held.values()) + list(found.values())
        for path in queue:
            for library in needed(str(path), library_path):
                name = os.path.basename(library)
                if name.startswith(LINUX_SYSTEM_LIBRARIES) or name in held or name in found:
                    continue
                preferred = pathlib.Path(library_path) / name if library_path else None
                source = preferred if 'Qt6' in name and preferred and preferred.is_file() else pathlib.Path(library)
                found[name] = source
                queue.append(source)
        for name, source in found.items():
            target = into / name
            planned.add(_key(target))
            if _copy(source, target, windows):
                copied.append(str(target))
            else:
                unchanged += 1

    if launcher:
        target = destination / launcher['destination']
        with open(launcher['template'], encoding='utf-8', newline='') as handle:
            text = handle.read().replace(LAUNCHER_PROGRAM, launcher['program'])
        planned.add(_key(target))
        current = target.read_text(encoding='utf-8', newline='') if target.is_file() else None
        if current != text or not _runnable(target):
            try:
                with open(target, 'w', encoding='utf-8', newline='') as handle:
                    handle.write(text)
                _make_executable(target)
            except OSError as error:
                raise DeployError('the launcher %s could not be written: %s' % (target, error)) from error
            copied.append(str(target))
        else:
            unchanged += 1

    for folder in manifest.get('folders', []):
        (destination / folder).mkdir(parents=True, exist_ok=True)

    kept = set(planned)
    for binary in binaries:
        kept.add(_key(binary))
        for suffix in SYMBOL_SUFFIXES:
            kept.add(_key(str(binary) + suffix))
            kept.add(_key(binary.with_suffix(suffix)))
    for folder in manifest.get('owned', []):
        root = destination / folder
        if not root.is_dir():
            continue
        for path in sorted(root.rglob('*'), key=lambda item: len(item.parts), reverse=True):
            if path.is_dir() and not path.is_symlink():
                if not any(path.iterdir()):
                    path.rmdir()
            elif _key(path) not in kept:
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

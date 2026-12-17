# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The configured CMake tree the build tools' tests read, put back where a configure wrote it.

`testdata/cmake-tree/project` beside this file is a scratch project whose targets carry AfterNight's names, and
`testdata/cmake-tree/reply` and `testdata/cmake-tree/compile_commands.json` are what configuring it with Ninja and
clang-cl wrote: the File API reply and the compile database, with the project's own directory spelled `@SOURCE@`.
`materialize(root)` writes the project under `root` and its tree under `root/build/cmake/<preset>`, `root` in place of
`@SOURCE@`, with a target registry that declares the project's targets and the inputs the configure read older than
its reply, so the tree is a current one; the functions after it change that tree the way a test needs.

The fixture is made again after a change to the project by configuring a copy of it, outside the repository and from an
empty tree:

    cmake -S <copy> -B <copy>/build/cmake/fixture -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=clang-cl
          -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

and copying `.cmake/api/v1/reply/*.json` into `reply/` and `compile_commands.json` beside it, the copy's directory written
`@SOURCE@` in every spelling the two hold (forward slashes, backslashes, backslashes escaped for JSON, either case of the
drive letter).

Read by: build_graph_test.py, check_build_graph_test.py, consumer_targets_test.py, check_deployed_runtimes_test.py,
check_dependency_provenance_test.py and the campaign runners' tests.
"""

from __future__ import annotations

import glob
import json
import os
import shutil
import time

FIXTURE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'testdata', 'cmake-tree')
PLACEHOLDER = '@SOURCE@'
# The preset the fixture was configured as, which its paths name.
FIXTURE_PRESET = 'fixture'

# The registry of the project's targets: every record a definition makes, and one, AfterNightCLI, that none makes yet
# and the configure names as pending.
REGISTRY = '''# The fixture project's registry.

target AfterNightPlatform
    workspace    main
    kind         shared
    class        none
    state        active
    depends      -
    sources      src/AfterNightPlatform

target AfterNightEngine
    workspace    main
    kind         shared
    class        engine
    state        active
    depends      -
    sources      src/AfterNightEngine

target AfterNightEnginePythonAdapter
    workspace    main
    kind         shared
    class        engine
    state        active
    depends      AfterNightEngine
    sources      src/AfterNightEnginePythonAdapter

target AfterNightExtensionProtocol
    workspace    main
    kind         shared
    class        none
    state        active
    depends      -
    sources      src/AfterNightExtensionProtocol

target AfterNightExtensionHostLite
    workspace    main
    kind         console
    class        none
    state        active
    depends      AfterNightExtensionProtocol
    sources      src/AfterNightExtensionHostLite

target AfterNightControls
    workspace    main
    kind         shared
    class        engine
    state        active
    depends      AfterNightEngine, AfterNightPlatform
    sources      src/AfterNightControls

target AfterNightProcesses
    workspace    main
    kind         shared
    class        engine
    state        active
    depends      AfterNightControls, AfterNightEngine, AfterNightPlatform
    sources      src/AfterNightProcesses

target AfterNightCLI
    workspace    main
    kind         console
    class        engine
    state        active
    depends      AfterNightEngine
    sources      src/AfterNightCLI

target EngineBenchCommon
    workspace    tests
    kind         static
    class        none
    state        active
    depends      -
    sources      src/AfterNightBench/common

target Test_EngineCore
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      AfterNightEngine, EngineBenchCommon
    sources      src/AfterNightTests
    fixture      engine

target Fuzz_EngineCodec
    workspace    tests
    kind         console
    class        engine
    state        active
    depends      AfterNightEngine
    sources      src/AfterNightTests
    fixture      engine
'''

SOURCE_LISTS = '# The fixture project compiles no explicit list.\n'

PROFILES = '''profile product
    title        product
    form         installer
    active       yes
    packagers    yes
'''

REGISTRY_FILES = {
    'build/scripts/tools/consumer_targets.txt': REGISTRY,
    'build/scripts/tools/isolated_sources.txt': SOURCE_LISTS,
    'build/scripts/tools/package_profiles.txt': PROFILES,
}


def _write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as handle:
        handle.write(text)


def _spelled(text, root, build):
    """The fixture's text with its tree's directory and the project's own put back as `root` and `build` name them."""
    forward = root.replace('\\', '/')
    text = text.replace(PLACEHOLDER + '/build/cmake/' + FIXTURE_PRESET, build.replace('\\', '/'))
    text = text.replace(PLACEHOLDER + '\\\\build\\\\cmake\\\\' + FIXTURE_PRESET,
                        build.replace('/', '\\').replace('\\', '\\\\'))
    return text.replace(PLACEHOLDER, forward)


def build_directory(root, preset=FIXTURE_PRESET):
    return os.path.join(root, 'build', 'cmake', preset)


def reply_directory(build):
    return os.path.join(build, '.cmake', 'api', 'v1', 'reply')


def materialize(root, preset=FIXTURE_PRESET, registry=True):
    """Write the project under `root` and its configured tree under `root/build/cmake/<preset>`; return the tree.

    With `registry`, the repository's registry files declare the project's targets.
    """
    project = os.path.join(FIXTURE, 'project')
    for base, _directories, files in os.walk(project):
        for name in files:
            source = os.path.join(base, name)
            destination = os.path.join(root, os.path.relpath(source, project))
            os.makedirs(os.path.dirname(destination), exist_ok=True)
            shutil.copyfile(source, destination)
    if registry:
        for relative, text in REGISTRY_FILES.items():
            _write(os.path.join(root, relative), text)
    build = build_directory(root, preset)
    replies = reply_directory(build)
    os.makedirs(replies, exist_ok=True)
    for path in glob.glob(os.path.join(FIXTURE, 'reply', '*.json')):
        with open(path, encoding='utf-8') as handle:
            _write(os.path.join(replies, os.path.basename(path)), _spelled(handle.read(), root, build))
    with open(os.path.join(FIXTURE, 'compile_commands.json'), encoding='utf-8') as handle:
        _write(os.path.join(build, 'compile_commands.json'), _spelled(handle.read(), root, build))
    _make_current(root, build)
    return build


def _make_current(root, build):
    """Every file under `root` older than the tree's reply index, as after a configure."""
    earlier = time.time() - 3600
    for base, _directories, files in os.walk(root):
        for name in files:
            os.utime(os.path.join(base, name), (earlier, earlier))
    for path in glob.glob(os.path.join(reply_directory(build), 'index-*.json')):
        now = time.time()
        os.utime(path, (now, now))


def _reply_file(build, pattern):
    found = glob.glob(os.path.join(reply_directory(build), pattern))
    if len(found) != 1:
        raise LookupError('the fixture tree holds %d reply files named %s' % (len(found), pattern))
    return found[0]


def cmake_tree_index(build):
    """The tree's reply index, whose time is when the configure wrote the reply."""
    return _reply_file(build, 'index-*.json')


def edit_json(path, change):
    """Read one JSON file, hand it to `change`, write back what `change` left; the file keeps its time."""
    stamp = os.stat(path)
    with open(path, encoding='utf-8') as handle:
        document = json.load(handle)
    result = change(document)
    with open(path, 'w', encoding='utf-8', newline='\n') as handle:
        json.dump(document if result is None else result, handle, indent=1)
    os.utime(path, (stamp.st_atime, stamp.st_mtime))


def edit_target(build, name, change):
    """Change one target's reply object."""
    edit_json(_reply_file(build, 'target-%s-*.json' % name), change)


def edit_reply(build, kind, change):
    """Change the reply object of one kind: `codemodel-v2`, `cache-v2`, `cmakeFiles-v1` or `toolchains-v1`."""
    edit_json(_reply_file(build, '%s-*.json' % kind), change)


def set_cache(build, name, value):
    """Give the tree's cache one entry, as configuring it with `-D<name>=<value>` writes it."""
    def change(document):
        entries = [entry for entry in document['entries'] if entry['name'] != name]
        entries.append({'name': name, 'type': 'STRING', 'value': value, 'properties': []})
        document['entries'] = sorted(entries, key=lambda entry: entry['name'])
    edit_reply(build, 'cache-v2', change)


def edit_units(build, change):
    """Change the compile database, a list of {directory, command, file, output}."""
    edit_json(os.path.join(build, 'compile_commands.json'), change)


def target_id(build, name):
    """The id the reply gives one target, by which another target's links name it."""
    with open(_reply_file(build, 'target-%s-*.json' % name), encoding='utf-8') as handle:
        return json.load(handle)['id']


def add_link(build, consumer, library):
    """Plant a direct link of `consumer` to `library`, as `target_link_libraries(consumer PRIVATE library)` writes it."""
    identifier = target_id(build, library)

    def change(target):
        target.setdefault('linkLibraries', []).insert(0, {'id': identifier})
        target.setdefault('dependencies', []).append({'id': identifier})
    edit_target(build, consumer, change)


def add_flag(build, source_suffix, flag):
    """Plant one compile option on every unit whose file ends with `source_suffix`."""
    def change(units):
        changed = 0
        for unit in units:
            if unit['file'].replace('\\', '/').endswith(source_suffix):
                unit['command'] = unit['command'].replace(' -c -- ', ' %s -c -- ' % flag)
                changed += 1
        if not changed:
            raise LookupError('no unit of the fixture compiles %s' % source_suffix)
    edit_units(build, change)


def ctest_listing(build, python='python', launcher='build/scripts/tools/run_suite.py'):
    """What `ctest --show-only=json-v1` lists for the fixture tree when its suites are registered as the build registers
    them: the stale-scratch sweep, then each `Test_*` program through the launcher, in its own directory."""
    tests = [{'name': 'stale-scratch', 'command': [python, launcher, '--sweep'],
              'properties': [{'name': 'FIXTURES_SETUP', 'value': ['stale-scratch']}]}]
    for path in sorted(glob.glob(os.path.join(reply_directory(build), 'target-Test_*-*.json'))):
        with open(path, encoding='utf-8') as handle:
            target = json.load(handle)
        binary = next(artifact['path'] for artifact in target['artifacts']
                      if artifact['path'].endswith(target['nameOnDisk']))
        tests.append({'name': target['name'], 'command': [python, launcher, binary], 'properties': [
            {'name': 'ENVIRONMENT', 'value': ['AFTERNIGHT_TEST_REQUIRE_EXTENSION_HOST=1']},
            {'name': 'FIXTURES_REQUIRED', 'value': ['stale-scratch']},
            {'name': 'LABELS', 'value': ['engine']},
            {'name': 'TIMEOUT', 'value': 600.0},
            {'name': 'WORKING_DIRECTORY', 'value': os.path.dirname(binary)}]})
    return {'kind': 'ctestInfo', 'version': {'major': 1, 'minor': 0}, 'tests': tests}

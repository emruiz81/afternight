# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Hold the engine's provenance register to the tree it describes.

`build/scripts/tools/dependencies.txt` records, for every third-party library and every ported
subsystem the engine carries, the eight things somebody has to be able to look up: version, source,
licence, upstream, security channel, build owner, deploy owner and adapter boundary. A register is
only worth reading while it is true, and the three ways it stops being true are all silent:

1. **a dependency arrives and nobody records it.** A link line gains an entry, a codec gains an
   include, an adapter gains a library - and the register still describes the tree of a month ago;
2. **a dependency leaves and its record stays.** That is worse than no register, because a row
   nobody can reach reads exactly like coverage; and
3. **a version moves.** The number written down and the number inside the binary stop agreeing,
   which is invisible until somebody has to answer whether an advisory applies.

So the register is not read on its own. Every claim in it is joined to something that would have to
change with it:

* the **include lines** of every engine source, through the same external-library groups
  `check_include_layers.py` enforces the boundaries with. A group that is reached and not registered
  is a dependency nobody recorded; a group registered and reached by nothing is a record nobody
  removed;
* the **link lines** of the configured trees, for the libraries a build acquires without any
  source including them - zlib behind libtiff, Little-CMS behind LibRaw, the compressors behind
  OpenXISF. A licence question applies to those exactly as much;
* the **build and deploy owners** - a vcpkg manifest, a portfile, a CMake module, a tool - so
  "build owner" and "deploy owner" name something that exists and actually mentions the package and
  the runtime file they claim. The runtime deployment (`cmake/AfterNightRuntime.cmake`) copies
  beside the binaries every library they import and names none of them, so a shared library it is
  the deploy owner of is held where it is deployed: `check_deployed_runtimes.py` refuses a deployed
  tree in which an import of a binary does not resolve;
* the **vcpkg manifests** - `vcpkg.json` at the root and every one beside its own tree in a folder of `build/vcpkg/`,
  the private RAW stack's among them - so every port a manifest names is either recorded or declared outside the register's scope (an
  `outside` record), every port a record names is declared by a manifest, and every feature set a manifest asks of a
  port is the one a record names;
* the engine's **own dependency report** and the **suite that pins it**, so the register, the
  binary and the test agree about which libraries are inside this engine and which of the two
  versions each of them publishes; and
* for a ported subsystem, the **files it names**, each of which must still carry the phrase that
  says where it came from. A file that lost its attribution is how a licence obligation goes
  missing, and a lexical sweep for a third-party copyright notice catches a new file that arrived
  with one and no record.

Usage:
    python build/scripts/tools/check_dependency_provenance.py [--repo-root <dir>]
    python build/scripts/tools/check_dependency_provenance.py --installed [--vcpkg-root <dir>]

The default reads the repository. `--installed` additionally compares every packaged version in the
register against the package databases the manifests were installed into on the host it is run on
(`vcpkg_installed/vcpkg/status` and the one beside each of the other manifests), which is the one check
that needs a provisioned machine and is therefore recorded per host rather than assumed, and asks the
host's vcpkg tool for its version: the ports of a checkout are written for the tool release it names,
and a tool bootstrapped before the submodule moved is the previous release's.

Exits 0 when the register and the tree agree, 1 otherwise, printing one line per finding.

Tests: build/scripts/tools/check_dependency_provenance_test.py
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import build_graph as graph  # noqa: E402
import check_build_graph as rules  # noqa: E402
import check_include_layers as layers  # noqa: E402

REPO_ROOT = layers.REPO_ROOT

REGISTER = 'build/scripts/tools/dependencies.txt'

# The vcpkg manifests the build's dependencies are installed from, each into the tree beside it (vcpkg_installed/): the
# general one at the root, and one in each folder of build/vcpkg that holds one - the private RAW stack's, and an opt-in
# SDK's.
ROOT_MANIFEST = 'vcpkg.json'
MANIFEST_FOLDER = 'build/vcpkg'
INSTALL_TREE = 'vcpkg_installed'


def manifests(repo_root):
    """The manifests of the tree at `repo_root`, from its root: the root's, then the ones under build/vcpkg by folder."""
    folder = pathlib.Path(repo_root) / MANIFEST_FOLDER
    found = sorted(path.relative_to(repo_root).as_posix() for path in folder.glob('*/vcpkg.json')) \
        if folder.is_dir() else []
    return [ROOT_MANIFEST] + found

# Where the engine's own report is assembled and where its shape is pinned. Both are read lexically:
# the point is that three independent statements of one fact agree, so reading two of them out of
# the same place would prove nothing.
ENGINE_TREES = (
    'src/AfterNightEngine',
    'src/AfterNightEnginePythonAdapter',
    'src/AfterNightEngineOpenClBackend',
)
SUITE_EXPECTATION_FILE = 'src/AfterNightTests/Test_EngineCore/DependencyReportTest.cpp'

LIBRARY_FIELDS = ('role', 'kind', 'linkage', 'version', 'source', 'upstream', 'license', 'security',
                  'build', 'deploy', 'artifacts', 'boundary', 'targets', 'links')
LIBRARY_OPTIONAL_FIELDS = ('reported',)
PORTED_FIELDS = ('role', 'files', 'marker', 'upstream', 'author', 'license', 'relation', 'divergence',
                 'record')
OUTSIDE_FIELDS = ('reason',)

KINDS = ('packaged', 'fetched', 'vendored', 'distribution', 'embedded', 'transitive')

# What a `fetched` record's source names: the upstream repository and release tag in backticks, and the commit that
# tag must resolve to. Every build owner the record names but a manifest - a portfile, a CMake module - fetches that
# repository's tag and pins that commit, so no two of them can build two releases.
FETCHED_RELEASE = re.compile(r'`([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)@([A-Za-z0-9_.+-]+)`')
FETCHED_COMMIT = re.compile(r'\b[0-9a-f]{40}\b')
LINKAGES = ('shared', 'static', 'header-only', 'mixed', 'shared on Windows, static on Linux')
RELATIONS = ('adapted', 're-derived', 'replaced', 'not-carried')

# Include groups that name no third-party library, so no record is expected for them.
#
# `platform` is the operating system's own file and process headers and `threads` the POSIX thread
# API; neither is a dependency anybody acquires. `simd` is the one mixed group: it carries Highway,
# which is registered, alongside the compiler's own intrinsic headers, which are not a library
# either - so the group is expected to be covered by exactly one record and is listed here only to
# document why it is not a group-per-library.
NON_LIBRARY_GROUPS = ('platform', 'threads')

# Link entries a configured target carries that name no dependency of this engine: the platform's
# own import libraries, and the maths library every GNU-style link line ends with.
SYSTEM_LINKS = frozenset([
    'kernel32', 'user32', 'gdi32', 'winspool', 'comdlg32', 'advapi32', 'shell32', 'ole32',
    'oleaut32', 'uuid', 'odbc32', 'odbccp32', 'delayimp', 'm', 'pthread', 'dl', 'rt', 'stdc++',
])

# A third-party attribution, as it appears in a source file that carries one. A file matching this
# must be claimed by a ported record, because these are the words a licence obligation is written in.
#
# A licence identifier counts on its own. A copyright counts only with a year beside it, because the
# bare word is ordinary prose - this engine's own comments say things like "a multi-line copyright
# banner" about a library's version string - and a sweep that reported those would be reporting
# sentences. The narrowing is deliberate, and this is its cost: a port whose upstream is named without
# a licence or a year is caught by its record's marker rather than by this sweep.
ATTRIBUTION = re.compile(r'(?:GPL-[23]|LGPL|Apache-2|BSD-[23]|CeCILL|MIT [Ll]icen'
                         r'|[Cc]opyright[^\n]{0,40}\b(?:19|20)\d{2}\b)')

# The licence header every file of this tree carries (check_license_headers.py): the program's own licence and the
# program's copyright line. Neither is a third party's, so the sweep reads a file without them. A derived file's
# header states its upstream's licence where that is not the program's own, and that line is still read, as is any
# copyright line naming another holder.
OWN_HEADER_LINE = re.compile(r'^[ \t]*//[ \t]*SPDX-(?:License-Identifier:[ \t]*GPL-3\.0-or-later'
                             r'|FileCopyrightText:[ \t]*\d{4}(?:[-, ]+\d{4})*[ \t]+Ezequiel Ruiz)[ \t]*$',
                             re.MULTILINE)

# A document of this tree, as a ported record's `record` field names one.
RECORD_DOCUMENT = re.compile(r'\b(docs/[A-Za-z0-9_./-]+\.md)\b')

VERSION_IN_TEXT = re.compile(r'\b\d+\.\d+(?:\.\d+)?\b')
PORT_SPEC = re.compile(r'`([A-Za-z0-9][A-Za-z0-9_.+-]*)(\[[^`\]]*\])?`')
REPORTED = re.compile(r'^compiled=(yes|no) loaded=(yes|no)$')

# The tool release a vcpkg checkout's ports are written for, and the version a bootstrapped tool prints. A tool release
# is tagged with the date its version begins with.
TOOL_METADATA = 'scripts/vcpkg-tool-metadata.txt'
TOOL_RELEASE = re.compile(r'^VCPKG_TOOL_RELEASE_TAG=(\S+)[ \t]*$', re.MULTILINE)
TOOL_VERSION = re.compile(r'\bversion (\d{4}-\d{2}-\d{2})\b')
ENGINE_REPORT_NAME = re.compile(r'entry\.name\s*=\s*"([^"]+)"\s*;')
SUITE_EXPECTATION = re.compile(r'\{"([^"]+)",\s*(true|false),\s*(true|false)\}')


class Record:
    """One record of the register, with the line it started on so a finding can name it."""

    def __init__(self, kind, name, line):
        self.kind = kind
        self.name = name
        self.line = line
        self.fields = {}


def parse_register(text):
    """Read the register into records, reporting anything that is not one.

    A field's value continues onto any following indented line that does not begin a field, which is
    what lets a record explain itself in sentences rather than in fragments.
    """
    records = []
    problems = []
    current = None
    field = None
    for number, raw in enumerate(text.split('\n'), start=1):
        line = raw.rstrip()
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        header = re.match(r'^(library|ported|outside) (\S+)\s*$', line)
        if header:
            current = Record(header.group(1), header.group(2), number)
            records.append(current)
            field = None
            continue
        if not line.startswith(' '):
            problems.append('%s:%d: this is neither a record header nor a field' % (REGISTER, number))
            continue
        if current is None:
            problems.append('%s:%d: a field before any record' % (REGISTER, number))
            continue
        named = re.match(r'^ {4}(\S+) {2,}(.*)$', line)
        if named:
            field = named.group(1)
            if field in current.fields:
                problems.append('%s:%d: %s states %s twice' % (REGISTER, number, current.name, field))
            current.fields[field] = named.group(2).strip()
            continue
        if field is None:
            problems.append('%s:%d: a continuation line before any field' % (REGISTER, number))
            continue
        current.fields[field] = (current.fields[field] + ' ' + line.strip()).strip()
    return records, problems


def check_schema(records, problems):
    """Every record has its own fields, no others, and the closed values are from their sets."""
    seen = {}
    for record in records:
        where = '%s:%d %s' % (REGISTER, record.line, record.name)
        if (record.kind, record.name) in seen:
            problems.append('%s: declared twice' % where)
        seen[(record.kind, record.name)] = record

        required = {'library': LIBRARY_FIELDS, 'ported': PORTED_FIELDS, 'outside': OUTSIDE_FIELDS}[record.kind]
        allowed = set(required) | (set(LIBRARY_OPTIONAL_FIELDS) if record.kind == 'library' else set())
        for name in required:
            if not record.fields.get(name, '').strip():
                problems.append('%s: missing %s' % (where, name))
        for name in sorted(record.fields):
            if name not in allowed:
                problems.append('%s: %s is not a field of a %s record' % (where, name, record.kind))

        if record.kind == 'library':
            if record.fields.get('kind') not in KINDS:
                problems.append('%s: kind %r is not one of %s'
                                % (where, record.fields.get('kind'), ', '.join(KINDS)))
            if record.fields.get('linkage') not in LINKAGES:
                problems.append('%s: linkage %r is not one of %s'
                                % (where, record.fields.get('linkage'), ', '.join(LINKAGES)))
            reported = record.fields.get('reported')
            if reported is not None and not REPORTED.match(reported):
                problems.append('%s: reported %r is not compiled=<yes|no> loaded=<yes|no>'
                                % (where, reported))
        elif record.kind == 'ported':
            if record.fields.get('relation') not in RELATIONS:
                problems.append('%s: relation %r is not one of %s'
                                % (where, record.fields.get('relation'), ', '.join(RELATIONS)))
            if record.fields.get('relation') == 'not-carried':
                if record.fields.get('marker') != 'none':
                    problems.append('%s: a not-carried record has no attribution to keep, so its '
                                    'marker is `none`' % where)
            elif record.fields.get('marker') == 'none':
                problems.append('%s: a %s record carries an attribution, so it names the phrase that '
                                'keeps it' % (where, record.fields.get('relation')))


def libraries(records):
    return [record for record in records if record.kind == 'library']


def ported(records):
    return [record for record in records if record.kind == 'ported']


def outside(records):
    return [record for record in records if record.kind == 'outside']


def comma_list(value):
    """The comma-separated items of a field, with `none` reading as no items."""
    if value.strip() == 'none':
        return []
    return [item.strip() for item in value.split(',') if item.strip()]


def registered_groups(records):
    """Every include group a record claims, by group name."""
    claimed = {}
    for record in libraries(records):
        for group in re.findall(r'include group `([^`]+)`', record.fields.get('boundary', '')):
            claimed.setdefault(group, []).append(record.name)
    return claimed


def reached_groups(repo_root):
    """Every external library group an engine source actually includes, and where it first does."""
    repo_root = pathlib.Path(repo_root)
    sources = []
    files, _ = layers.collect_files(repo_root)
    sources.extend(files)
    for component in layers.OPTIONAL_COMPONENTS:
        public, private, _ = layers.collect_adapter_files(repo_root, component)
        sources.extend(public)
        sources.extend(private)

    reached = {}
    for source in sources:
        for include in source.includes:
            group = layers.external_library_of(include.target)
            if group is None:
                continue
            reached.setdefault(group, source.relative)
    return reached


def check_groups(repo_root, records, problems):
    """Every reached group is registered, and every registered group is reached."""
    claimed = registered_groups(records)
    reached = reached_groups(repo_root)

    for group in sorted(reached):
        if group in NON_LIBRARY_GROUPS:
            continue
        if group not in claimed:
            problems.append('%s: the include group `%s` is reached by %s and no record claims it'
                            % (REGISTER, group, reached[group]))
    for group in sorted(claimed):
        if group not in reached:
            problems.append('%s: %s claims the include group `%s`, which no engine source includes'
                            % (REGISTER, ', '.join(claimed[group]), group))


def registered_links(records):
    """Every link token a record claims, lowercased, to the records that claim it.

    A token followed by `(SWITCH)` is one only a tree configured with that option carries, and is
    returned as conditional so that a default tree not carrying it is not read as a stale record.
    """
    claimed = {}
    conditional = set()
    for record in libraries(records):
        for token in comma_list(record.fields.get('links', 'none')):
            switch = re.search(r'\(([A-Z0-9_]+)\)\s*$', token)
            base = graph.link_base_name(re.sub(r'\s*\([A-Z0-9_]+\)\s*$', '', token)).lower()
            claimed.setdefault(base, []).append(record.name)
            if switch:
                conditional.add(base)
    return claimed, conditional


# How each library this engine links spells its Debug build. A Debug configuration names
# `gsld` where the Release one names `gsl`, and treating those as two dependencies would put a second
# row in the register for every library that has one. The reduction is the library's own convention
# rather than a guess: a trailing `d` or `_debug` on a token that is otherwise claimed.
def link_spellings(token):
    """`token` and the Release spelling of it, when it looks like a Debug one."""
    yield token
    if token.endswith('_debug'):
        yield token[: -len('_debug')]
    if token.endswith('d') and len(token) > 1:
        yield token[:-1]


def usable_trees(repo_root):
    """Every configured tree that is current, and the labels of those that are not.

    The exclusion is `check_build_graph.py`'s and is made for its reason: a tree configured before an input of its
    configure changed describes a graph that is not the one being built, so reading its link lines would be a false
    result in either direction. A preset never configured on this host has no tree and is not one that could be read.
    """
    usable = []
    unusable = []
    for label, directory in graph.cmake_tree_directories(str(repo_root)):
        relative = os.path.relpath(directory, str(repo_root))
        try:
            reply = graph.read_cmake_reply(directory)
            if graph.cmake_stale_inputs(directory, reply):
                unusable.append(relative + ' (stale)')
                continue
            workspaces = graph.load_cmake_tree(directory, str(repo_root), label=label)
        except graph.CMakeReplyError:
            unusable.append(relative + ' (unreadable)')
            continue
        usable.append((label, workspaces))
    return usable, unusable


def engine_link_tokens(repo_root):
    """Every link token an engine target carries, and the targets that carry it.

    Read from the configured trees' File API replies rather than from the CMake sources, for the reason
    `check_build_graph.py` gives: the configured graph is what the linker obeys. A current tree that
    yields no engine target is a finding, because a reader whose assumptions stopped matching the
    reply would otherwise pass vacuously.
    """
    tokens = {}
    problems = []
    usable, unusable = usable_trees(repo_root)
    # A link line is per platform, so a platform no current tree was configured for is a tree this host could not
    # read, as much as a stale one.
    read = {workspace.platform for _label, workspaces in usable for workspace in workspaces}
    unusable = list(unusable) + ['no configured tree of %s' % platform for platform in PLATFORMS if platform not in read]
    for label, workspaces in usable:
        found = 0
        for workspace in workspaces:
            for name, target in sorted(workspace.targets.items()):
                if not rules.is_engine_target(name):
                    continue
                found += 1
                for entry in target.links:
                    base = graph.link_base_name(entry).lower()
                    if base:
                        tokens.setdefault(base, set()).add(name)
        if found == 0:
            problems.append('%s: the configured tree is current and holds no engine target, so its '
                            'link lines prove nothing' % label)
    return tokens, problems, unusable


def is_first_party(token):
    """True for a link token that names a target of this repository rather than a dependency."""
    return token.startswith('afternight') and 'libraw' not in token and 'rawspeed' not in token \
        or token.startswith('enginebench') or token.startswith('test_')


def check_links(repo_root, records, problems, out=None):
    """Every link an engine target carries is claimed, and every claimed link is carried."""
    claimed, conditional = registered_links(records)
    carried, found, unusable = engine_link_tokens(repo_root)
    problems.extend(found)
    if not carried:
        problems.append('%s: no current configured tree to read link lines from; configure one first '
                        '(cmake --preset <preset>)' % REGISTER)
        return

    for token in sorted(carried):
        if token in SYSTEM_LINKS or is_first_party(token):
            continue
        if not any(spelling in claimed for spelling in link_spellings(token)):
            problems.append('%s: %s is linked by %s and no record claims it'
                            % (REGISTER, token, ', '.join(sorted(carried[token]))))

    # The other direction needs a tree of every platform, because a link line is per platform and
    # per configuration: `-lz` is on the Linux one only and `xisfd` on a Windows Debug one only, so a
    # host cannot tell a record nobody removed from a record about a tree it did not configure. When
    # a platform has no current tree the rule says so rather than passing quietly.
    if unusable:
        print('not checking for links no target carries: %s' % ', '.join(unusable),
              file=out or sys.stdout)
        return
    for token in sorted(claimed):
        if token in conditional:
            continue
        if not any(spelling in carried for spelling in link_spellings(token)):
            problems.append('%s: %s claims the link %s, which no engine target of a configured tree carries'
                            % (REGISTER, ', '.join(claimed[token]), token))


def named_scripts(value):
    """Every repository path in a field that names an owner: a tool, a CMake file or a vcpkg manifest."""
    return re.findall(r'(?<![A-Za-z0-9_./-])((?:build|cmake)/[A-Za-z0-9_./-]+\.(?:py|cmake|json)'
                      r'|vcpkg\.json|CMakeLists\.txt)\b', value)


# The platforms whose link lines the register's records describe between them.
PLATFORMS = ('windows', 'linux')

# The runtime deployment, which copies beside the binaries every library they import, found where the dependencies'
# own libraries are, and so names no library itself; and how a shared library a record deploys is spelled, with the
# globs and formatted names the register writes.
RUNTIME_DEPLOYMENT = 'cmake/AfterNightRuntime.cmake'
SHARED_LIBRARY = re.compile(r'\.(?:dll|so)(?:\.[0-9]+)*$', re.IGNORECASE)


def is_manifest(relative):
    return relative.endswith('vcpkg.json')


class Dependency:
    """One entry of a manifest's dependency list: a port, the features it asks for, and the platform it is for."""

    def __init__(self, manifest, name, features, default_features, platform):
        self.manifest = manifest
        self.name = name
        self.features = frozenset(features)
        self.default_features = default_features
        self.platform = platform

    def spec(self):
        """The port spec a record writes for it: `name`, or `name[features]` with `core` when the defaults are off."""
        features = set(self.features) | ({'core'} if not self.default_features else set())
        return self.name + ('[%s]' % ','.join(sorted(features)) if features else '')

    def on(self, platform):
        """Whether the entry applies on `platform` (`windows` or `linux`), by its platform expression."""
        if not self.platform:
            return True
        expression = self.platform.replace(' ', '')
        return expression == platform or (expression.startswith('!') and expression[1:] != platform)


def manifest_dependencies(repo_root, relative):
    """Every dependency one manifest declares, or None when it does not exist."""
    path = pathlib.Path(repo_root) / relative
    if not path.is_file():
        return None
    import json  # noqa: PLC0415 - read only here
    document = json.loads(path.read_bytes().decode('utf-8'))
    found = []
    for entry in document.get('dependencies', []):
        if isinstance(entry, str):
            entry = {'name': entry}
        found.append(Dependency(relative, entry['name'], entry.get('features', []),
                                entry.get('default-features', True), entry.get('platform')))
    return found


def all_manifest_dependencies(repo_root):
    found = []
    for relative in manifests(repo_root):
        found.extend(manifest_dependencies(repo_root, relative) or [])
    return found


def normal_spec(name, features):
    """A port spec with its features sorted, as `name[a,b]` or `name`."""
    listed = sorted(feature.strip() for feature in features.strip('[]').split(',') if feature.strip()) if features else []
    return name + ('[%s]' % ','.join(listed) if listed else '')


def record_specs(records, kinds=None):
    """{port name: {normal spec: [record names]}} of every port spec a record's source names in backticks."""
    specs = {}
    for record in records:
        if record.kind != 'library' or (kinds and record.fields.get('kind') not in kinds):
            continue
        for name, features in PORT_SPEC.findall(record.fields.get('source', '')):
            specs.setdefault(name, {}).setdefault(normal_spec(name, features), []).append(record.name)
    return specs


def check_manifests(repo_root, records, problems):
    """Every port a manifest names is recorded or declared outside the register; every port a packaged record names is
    declared by a manifest; and every feature set a manifest asks of a port is one a record names."""
    dependencies = all_manifest_dependencies(repo_root)
    if not dependencies:
        problems.append('%s: no vcpkg manifest declares a dependency; the build installs its ports from %s'
                        % (REGISTER, ' and '.join(manifests(repo_root))))
        return
    named = record_specs(records)
    excluded = {record.name: record for record in outside(records)}
    for dependency in dependencies:
        if dependency.name in excluded:
            if dependency.name in named:
                problems.append('%s: `%s` is both recorded and declared outside the register' % (REGISTER,
                                                                                                 dependency.name))
            continue
        if dependency.name not in named:
            problems.append('%s names the port `%s`, and no record of the register names it nor declares it outside '
                            'the register\'s scope' % (dependency.manifest, dependency.name))
            continue
        if (dependency.features or not dependency.default_features) and dependency.spec() not in named[dependency.name]:
            problems.append('%s asks for `%s`%s, and no record of the register names that feature set'
                            % (dependency.manifest, dependency.spec(),
                               ' on %s' % dependency.platform if dependency.platform else ''))
    declared = {dependency.name for dependency in dependencies}
    for name, specs in sorted(record_specs(records, kinds=('packaged',)).items()):
        if name not in declared:
            owners = sorted({record for names in specs.values() for record in names})
            problems.append('%s: %s names the port `%s`, which no manifest declares' % (REGISTER, ', '.join(owners),
                                                                                        name))
    for name, record in sorted(excluded.items()):
        if name not in declared:
            problems.append('%s:%d outside %s: no manifest declares that port' % (REGISTER, record.line, name))


def read_script(repo_root, relative):
    path = pathlib.Path(repo_root) / relative
    if not path.is_file():
        return None
    return path.read_bytes().decode('utf-8', 'replace').replace('\\', '/')


def check_fetched_release(record, where, build_scripts, repo_root, problems):
    """A fetched library's source names one release and one commit, and every build script fetches exactly those."""
    source = record.fields.get('source', '')
    releases = FETCHED_RELEASE.findall(source)
    commits = FETCHED_COMMIT.findall(source)
    if len(releases) != 1 or len(commits) != 1:
        problems.append('%s: a fetched record names the release it is fetched from as `owner/repository@tag` and '
                        'the commit that tag resolves to' % where)
        return
    (repository, tag), commit = releases[0], commits[0]
    for relative in build_scripts:
        text = read_script(repo_root, relative)
        if text is None:
            continue
        if 'github.com/%s' % repository not in text and not re.search(r'\bREPO\s+%s\b' % re.escape(repository), text):
            problems.append('%s: %s does not fetch %s' % (where, relative, repository))
        if not re.search(r'(?<![A-Za-z0-9_.+-])%s(?![A-Za-z0-9_.+-])' % re.escape(tag), text):
            problems.append('%s: %s does not fetch %s' % (where, relative, tag))
        if commit not in text:
            problems.append('%s: %s does not pin %s' % (where, relative, commit))


def check_build_and_deploy(repo_root, records, problems):
    """Every owner a record names exists, installs the port it claims, and copies the runtime."""
    for record in libraries(records):
        where = '%s:%d %s' % (REGISTER, record.line, record.name)

        build_scripts = named_scripts(record.fields.get('build', ''))
        if not build_scripts:
            problems.append('%s: build names no script in this repository' % where)
        texts = []
        for relative in build_scripts:
            text = read_script(repo_root, relative)
            if text is None:
                problems.append('%s: build names %s, which does not exist' % (where, relative))
            else:
                texts.append(text)

        if record.fields.get('kind') == 'packaged':
            ports = [name for name, _ in PORT_SPEC.findall(record.fields.get('source', ''))]
            if not ports:
                problems.append('%s: a packaged record names the port it comes from in backticks' % where)
            declared = set()
            for relative in build_scripts:
                if is_manifest(relative):
                    declared.update(dependency.spec() for dependency in manifest_dependencies(repo_root, relative) or [])
            for name, features in PORT_SPEC.findall(record.fields.get('source', '')):
                spec = name + (features or '')
                if not any(spec in text for text in texts) and normal_spec(name, features) not in declared:
                    problems.append('%s: no script it names installs `%s`' % (where, spec))
            if FETCHED_RELEASE.search(record.fields.get('source', '')):
                check_fetched_release(record, where, [relative for relative in build_scripts
                                                      if not is_manifest(relative)], repo_root, problems)

        if record.fields.get('kind') == 'fetched':
            check_fetched_release(record, where, build_scripts, repo_root, problems)

        deploy_scripts = named_scripts(record.fields.get('deploy', ''))
        wanted = comma_list(record.fields.get('artifacts', 'none'))
        if wanted and not deploy_scripts:
            problems.append('%s: it deploys %s and names no script that does'
                            % (where, ', '.join(wanted)))
        deployed = []
        for relative in deploy_scripts:
            text = read_script(repo_root, relative)
            if text is None:
                problems.append('%s: deploy names %s, which does not exist' % (where, relative))
            else:
                deployed.append(text)
        for artifact in wanted:
            token = artifact.replace('\\', '/')
            if any(token in text for text in deployed):
                continue
            if RUNTIME_DEPLOYMENT in deploy_scripts and SHARED_LIBRARY.search(token):
                continue
            problems.append('%s: no script it names deploys %s' % (where, artifact))


def engine_reported_names(repo_root):
    """Every dependency name the engine's own report assigns, read out of its contributors."""
    names = {}
    for tree in ENGINE_TREES:
        root = pathlib.Path(repo_root) / tree
        if not root.is_dir():
            continue
        for path in sorted(root.rglob('*.cpp')):
            text = path.read_bytes().decode('utf-8', 'replace')
            for name in ENGINE_REPORT_NAME.findall(text):
                names[name] = path.relative_to(repo_root).as_posix()
    return names


def suite_expectations(repo_root):
    """The table the suite holds the running binary to, as {name: (compiled, loaded)}."""
    path = pathlib.Path(repo_root) / SUITE_EXPECTATION_FILE
    if not path.is_file():
        return None
    text = path.read_bytes().decode('utf-8', 'replace')
    return {name: (compiled == 'true', loaded == 'true')
            for name, compiled, loaded in SUITE_EXPECTATION.findall(text)}


def check_engine_report(repo_root, records, problems):
    """The register, the engine's report and the suite name one set of libraries and one shape."""
    registered = {record.name: record for record in libraries(records) if 'reported' in record.fields}
    reported = engine_reported_names(repo_root)

    for name in sorted(reported):
        if name not in registered:
            problems.append('%s: the engine reports %s from %s and no record carries its shape'
                            % (REGISTER, name, reported[name]))
    for name in sorted(registered):
        if name not in reported:
            problems.append('%s: %s states what the engine reports about it and the engine reports '
                            'no such dependency' % (REGISTER, name))

    expectations = suite_expectations(repo_root)
    if expectations is None:
        problems.append('%s: the suite that pins the report does not exist' % SUITE_EXPECTATION_FILE)
        return
    for name in sorted(registered):
        match = REPORTED.match(registered[name].fields['reported'])
        if not match:
            continue
        shape = (match.group(1) == 'yes', match.group(2) == 'yes')
        if name not in expectations:
            problems.append('%s: %s is registered as reported and the suite does not pin it'
                            % (SUITE_EXPECTATION_FILE, name))
        elif expectations[name] != shape:
            problems.append('%s: %s is pinned as compiled=%s loaded=%s and registered as %s'
                            % (SUITE_EXPECTATION_FILE, name,
                               'yes' if expectations[name][0] else 'no',
                               'yes' if expectations[name][1] else 'no',
                               registered[name].fields['reported']))
    for name in sorted(expectations):
        if name not in registered:
            problems.append('%s: the suite pins %s and no record carries its shape'
                            % (SUITE_EXPECTATION_FILE, name))


def record_documents(value):
    """The documents of this tree a ported record's `record` field names, in its order.

    The field is a sentence - `docs/dev/guides/DEPENDENCIES.md, and the module comment of each file` - so a path
    is read out of it whatever punctuation follows it.
    """
    return RECORD_DOCUMENT.findall(value)


def check_ported(repo_root, records, problems):
    """Every ported record's files exist and still say where they came from, its record names a document that
    exists, and no file carrying an attribution is unclaimed."""
    claimed = {}
    for record in ported(records):
        where = '%s:%d %s' % (REGISTER, record.line, record.name)
        marker = record.fields.get('marker', '')
        for relative in comma_list(record.fields.get('files', 'none')):
            path = pathlib.Path(repo_root) / relative
            if not path.is_file():
                problems.append('%s: files names %s, which does not exist' % (where, relative))
                continue
            claimed[relative] = record.name
            if marker != 'none' and marker not in path.read_bytes().decode('utf-8', 'replace'):
                problems.append('%s: %s no longer contains %r, which is the attribution this record '
                                'keeps' % (where, relative, marker))
        documents = record_documents(record.fields.get('record', ''))
        if not documents:
            problems.append('%s: record names no document of this tree, so a reader has nowhere to look for '
                            'what was carried and why' % where)
        for relative in documents:
            if not (pathlib.Path(repo_root) / relative).is_file():
                problems.append('%s: record names %s, which does not exist' % (where, relative))

    for tree in ENGINE_TREES:
        root = pathlib.Path(repo_root) / tree
        if not root.is_dir():
            continue
        for path in sorted(root.rglob('*')):
            if not path.is_file() or path.suffix not in layers.SOURCE_SUFFIXES:
                continue
            relative = path.relative_to(repo_root).as_posix()
            if relative in claimed:
                continue
            text = OWN_HEADER_LINE.sub('', path.read_bytes().decode('utf-8', 'replace').replace('\r\n', '\n'))
            if ATTRIBUTION.search(text):
                problems.append('%s: carries a third-party attribution and no ported record claims it'
                                % relative)


def installed_versions(install_roots):
    """What the host's package databases say is installed, as {(port, triplet): version}: one install tree's, or
    several merged; None when none holds a database."""
    if isinstance(install_roots, (str, os.PathLike)):
        install_roots = [install_roots]
    statuses = [pathlib.Path(root) / 'vcpkg' / 'status' for root in install_roots]
    statuses = [status for status in statuses if status.is_file()]
    if not statuses:
        return None
    versions = {}
    for block in '\n\n'.join(status.read_bytes().decode('utf-8', 'replace') for status in statuses).split('\n\n'):
        fields = {}
        for line in block.splitlines():
            if ': ' in line:
                key, value = line.split(': ', 1)
                fields[key] = value.strip()
        if 'Feature' in fields or 'Package' not in fields:
            continue
        version = fields.get('Version') or fields.get('Version-String') or ''
        if version:
            versions[(fields['Package'], fields.get('Architecture', ''))] = version
    return versions


def installed_platform(versions):
    """Name the install-script platform described by one vcpkg package database."""
    triplets = {triplet for _, triplet in versions if triplet}
    if triplets and all('linux' in triplet for triplet in triplets):
        return 'linux'
    if triplets and all('windows' in triplet for triplet in triplets):
        return 'msvc'
    return None


def script_installs_port(text, spec):
    """Whether an actual vcpkg install command in a script names one exact port spec."""
    command = re.compile(r'\bvcpkg(?:\.exe)?\s+install\b(.*)', re.IGNORECASE)
    token = re.compile(r'(?<![A-Za-z0-9_.+\-\[])%s(?![A-Za-z0-9_.+\-\]])'
                       % re.escape(spec))
    return any(token.search(match.group(1)) for line in text.splitlines()
               for match in [command.search(line)] if match)


def platform_ports(repo_root, records, platform):
    """Ports the manifests declare for this host platform (`msvc` or `linux`, as the databases are told apart), of the
    ones a packaged record names."""
    host = 'windows' if platform == 'msvc' else platform
    declared = {dependency.name for dependency in all_manifest_dependencies(repo_root) if dependency.on(host)}
    expected = set()
    for record in libraries(records):
        if record.fields.get('kind') != 'packaged':
            continue
        for name, _features in PORT_SPEC.findall(record.fields.get('source', '')):
            if name in declared:
                expected.add(name)
    return expected


def install_roots(repo_root):
    """The trees the manifests are installed into: vcpkg_installed beside each."""
    return [str(pathlib.Path(repo_root) / pathlib.PurePosixPath(relative).parent / INSTALL_TREE)
            for relative in manifests(repo_root)]


def check_installed(records, install_trees, problems, repo_root=None):
    """Every packaged version acquired on this platform is installed at its recorded version."""
    versions = installed_versions(install_trees)
    if versions is None:
        problems.append('%s: no package database to compare against; install the manifests first (bootstrap.py)'
                        % ', '.join(str(tree) for tree in ([install_trees] if isinstance(install_trees, str)
                                                            else install_trees)))
        return
    by_port = {}
    for (port, _), version in versions.items():
        by_port.setdefault(port, set()).add(version)

    platform = installed_platform(versions)
    expected = platform_ports(repo_root, records, platform) if repo_root and platform else None

    for record in libraries(records):
        if record.fields.get('kind') != 'packaged':
            continue
        where = '%s:%d %s' % (REGISTER, record.line, record.name)
        recorded = set(VERSION_IN_TEXT.findall(record.fields.get('version', '')))
        for name, _ in PORT_SPEC.findall(record.fields.get('source', '')):
            if expected is not None and name not in expected:
                continue
            if name not in by_port:
                problems.append('%s: `%s` is not installed on this host' % (where, name))
                continue
            if not (by_port[name] & recorded):
                problems.append('%s: `%s` is installed at %s and the register records %s'
                                % (where, name, ', '.join(sorted(by_port[name])),
                                   record.fields.get('version')))


def tool_version_text(vcpkg_root):
    """What the checkout's bootstrapped tool says its version is, or None where there is no tool to ask."""
    tool = pathlib.Path(vcpkg_root) / ('vcpkg.exe' if os.name == 'nt' else 'vcpkg')
    if not tool.is_file():
        return None
    try:
        completed = subprocess.run([str(tool), 'version'], capture_output=True, text=True, timeout=120,
                                   check=False)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return completed.stdout


def check_tool(vcpkg_root, problems, version_text=None):
    """The tool that installs the ports is the release the checkout names.

    `version_text` is the tool's `version` output; it is asked for when not given."""
    metadata = pathlib.Path(vcpkg_root) / TOOL_METADATA
    if not metadata.is_file():
        problems.append('%s: no %s to name the tool release its ports are written for' % (vcpkg_root, TOOL_METADATA))
        return
    release = TOOL_RELEASE.search(metadata.read_bytes().decode('utf-8', 'replace').replace('\r\n', '\n'))
    if not release:
        problems.append('%s: %s names no VCPKG_TOOL_RELEASE_TAG' % (vcpkg_root, TOOL_METADATA))
        return
    if version_text is None:
        version_text = tool_version_text(vcpkg_root)
    if version_text is None:
        problems.append('%s: no bootstrapped vcpkg tool to ask for its version; run its bootstrap script'
                        % vcpkg_root)
        return
    version = TOOL_VERSION.search(version_text)
    if not version:
        problems.append('%s: the vcpkg tool printed no version (%s)'
                        % (vcpkg_root, version_text.strip().splitlines()[:1]))
        return
    if version.group(1) != release.group(1):
        problems.append('%s: the vcpkg tool is release %s and the checkout names %s; run its bootstrap script'
                        % (vcpkg_root, version.group(1), release.group(1)))


def check(repo_root, installed=False, vcpkg_root=None, out=None):
    """Return every finding, in the order the rules are stated."""
    path = pathlib.Path(repo_root) / REGISTER
    if not path.is_file():
        return ['%s: the register does not exist' % REGISTER]
    records, problems = parse_register(path.read_bytes().decode('utf-8'))
    check_schema(records, problems)
    if problems:
        return problems
    check_groups(repo_root, records, problems)
    check_links(repo_root, records, problems, out=out)
    check_build_and_deploy(repo_root, records, problems)
    check_engine_report(repo_root, records, problems)
    check_ported(repo_root, records, problems)
    check_manifests(repo_root, records, problems)
    if installed:
        check_tool(vcpkg_root or os.path.join(repo_root, 'vcpkg'), problems)
        check_installed(records, install_roots(repo_root), problems, repo_root=repo_root)
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo-root', default=REPO_ROOT)
    parser.add_argument('--installed', action='store_true',
                        help="also compare every packaged version against the package databases the manifests were "
                             "installed into on this host")
    parser.add_argument('--vcpkg-root', default=None)
    arguments = parser.parse_args(argv)

    problems = check(arguments.repo_root, installed=arguments.installed, vcpkg_root=arguments.vcpkg_root)
    for problem in problems:
        print(problem)
    if problems:
        print('%d dependency provenance problem(s).' % len(problems))
        return 1
    print('the provenance register and the tree agree on every library, link, script and port.')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

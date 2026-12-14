# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The model of a generated build tree, the readers that fill it, and how a current tree is told from a stale one.

A tree is the projects one generator wrote for one toolchain: a main workspace and a test workspace beside it. Each
project becomes a `Target` - what it links, includes and compiles, what it builds after, what it writes and how - and
each workspace a `Workspace` with its solutions. The checks that hold the build's rules read a tree through this
model and nothing else, so a reader for another generator gives them a tree without a change to any rule.

Two readers fill it today, both for what Premake generates: the Visual Studio one (`.vcxproj`, `.slnx`) and the GNU
Make one (`.make`, the master `Makefile`). They read the generated projects rather than the Premake sources, because
the generated graph is what the compiler and the linker obey.

The model is also written out whole, as one JSON document per tree, so that two builds can be compared fact by fact:

    python build/scripts/tools/build_graph.py dump <tree> --output <file> [--repo-root <dir>]

`<tree>` is a generated tree's directory, absolute or from the repository root. The dump names every project file
from the repository root, keeps every list in the order the generator wrote it, and sorts its keys, so two dumps of
one tree are one text. `load_dump` reads one back into the same model.

Exits 0 when the dump is written, 1 when the directory holds no generated tree.

Tests: build/scripts/tools/build_graph_test.py
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
import xml.etree.ElementTree as ElementTree

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))

# Directories a generator may have written, relative to the repository root. Each entry is the
# workspace directory; its `tests` subdirectory, when present, holds the test workspace.
#
# The CodeLite workspace the Linux generator also emits is deliberately absent: it is an editor
# convenience, no build script consumes it, and it comes from the same Premake definitions as the
# makefiles, so a violation could not appear there without appearing in a tree checked here.
GENERATED_TREES = (
    ('vs2026-msvc', os.path.join('build', 'vs2026-msvc'), 'vs'),
    ('vs2026-clang', os.path.join('build', 'vs2026-clang'), 'vs'),
    ('make-linux', os.path.join('build', 'make-linux'), 'make'),
)

# Where the definitions that produce every tree live. A tree older than these describes a graph
# that is no longer the one being built.
PREMAKE_DIR = os.path.join('build', 'premake')
GENERATION_STAMP = '.premake-generated'
# The registries the generator reads besides the definitions: which targets exist, and what an isolated one compiles.
GENERATOR_REGISTRIES = (os.path.join('build', 'scripts', 'tools', 'consumer_targets.txt'),
                        os.path.join('build', 'scripts', 'tools', 'isolated_sources.txt'))

MSBUILD_NAMESPACE = '{http://schemas.microsoft.com/developer/msbuild/2003}'


class Target:
    """One generated project: what it links, what it includes, and what it compiles."""

    def __init__(self, name, location):
        self.name = name
        self.location = location
        self.links = []
        self.include_dirs = []
        self.library_dirs = []
        self.sources = []
        self.build_dependencies = []
        self.link_dependencies = []
        self.outputs = []
        self.artifacts = []
        self.compile_flags = []
        # The preprocessor definitions the project states, in its order, without what MSBuild inherits. No rule
        # reads them; they are a fact of the graph two builds are compared by.
        self.defines = []
        # Two ways a build puts a header into a translation unit that never asked for one, each as
        # (scope, what), where scope is a source path for a per-file setting and "the whole
        # project" otherwise. Both are empty for a target that compiles what its sources include.
        self.precompiled_headers = []
        self.forced_includes = []

    def add_artifact(self, kind, path):
        path = path.strip()
        if path:
            self.artifacts.append((kind, path))

    def __repr__(self):  # pragma: no cover - diagnostic aid only
        return 'Target(%s)' % self.name


class Workspace:
    """A generated workspace: a label for messages plus its targets by name."""

    def __init__(self, label, expected, kind='vs'):
        self.label = label
        self.expected = expected
        self.kind = kind
        self.targets = {}
        # Per generated solution, every project it lists: {solution file name: {project name: (Target or None,
        # [the projects this solution builds it after])}}. A project generated into another workspace's
        # directory is read from there; its Target is None only when its file does not exist.
        self.solutions = {}


def path_components(text):
    """Lowercased path components of `text`, with separators of either platform and no `.`/`..`."""
    parts = re.split(r'[\\/]+', text.strip())
    return tuple(part.lower() for part in parts if part not in ('', '.', '..'))


def references_directory(text, directory):
    """True when `text` is, or descends into, the directory named by the `directory` components.

    Compares whole path components. A substring test would report `src/AfterNightEnginePythonAdapter`
    as a reference to `src/AfterNightEngine`, which is exactly the mistake this checker exists to
    avoid making about itself.
    """
    components = path_components(text)
    span = len(directory)
    for index in range(len(components) - span + 1):
        if components[index:index + span] == directory:
            return True
    return False


def link_base_name(entry):
    """Reduce one link entry to the project name it refers to, or '' when it names no project.

    Accepts what either linker command line carries: `AfterNightPlatform.lib`, a path to one,
    `-lAfterNightPlatform`, and the `_d` debug spelling of each.
    """
    text = entry.strip()
    if not text:
        return ''
    if text.startswith('-l'):
        text = text[2:]
    text = re.split(r'[\\/]', text)[-1]
    for suffix in ('.lib', '.a', '.so'):
        if text.lower().endswith(suffix):
            text = text[: -len(suffix)]
    if text.lower().startswith('lib'):
        text = text[3:]
    if text.endswith('_d'):
        text = text[:-2]
    return text


def links_project(target, project):
    """True when `target` links the import or shared library produced by `project`."""
    return any(link_base_name(entry).lower() == project.lower() for entry in target.links)


# --- Visual Studio front end -----------------------------------------------------------------


def _element_texts(root, tag):
    for element in root.iter(MSBUILD_NAMESPACE + tag):
        if element.text:
            yield element.text


def parse_vcxproj(path):
    """Read one generated `.vcxproj` into a Target."""
    name = os.path.splitext(os.path.basename(path))[0]
    target = Target(name, path)
    try:
        root = ElementTree.parse(path).getroot()
    except ElementTree.ParseError as error:
        target.outputs.append(name)
        target.add_artifact('target binary name', name)
        target.sources.append('<unparsable: %s>' % error)
        return target

    for text in _element_texts(root, 'AdditionalDependencies'):
        target.links.extend(entry for entry in text.split(';') if not entry.startswith('%('))
    for text in _element_texts(root, 'AdditionalIncludeDirectories'):
        target.include_dirs.extend(entry for entry in text.split(';') if not entry.startswith('%('))
    for text in _element_texts(root, 'PreprocessorDefinitions'):
        target.defines.extend(entry for entry in text.split(';') if entry and not entry.startswith('%('))
    for text in _element_texts(root, 'AdditionalLibraryDirectories'):
        target.library_dirs.extend(entry for entry in text.split(';') if not entry.startswith('%('))
    for text in _element_texts(root, 'AdditionalOptions'):
        target.links.extend(entry for entry in text.split() if entry.startswith('-l'))
    link_outputs = {}
    for group in root.iter(MSBUILD_NAMESPACE + 'ItemDefinitionGroup'):
        condition = group.get('Condition') or ''
        values = link_outputs.setdefault(condition, {})
        for tag, kind in (
                ('ImportLibrary', 'import library'),
                ('ProgramDatabaseFile', 'symbol file'),
                ('ProgramDataBaseFile', 'symbol file')):
            element = group.find('.//' + MSBUILD_NAMESPACE + tag)
            if element is not None and element.text and element.text.strip():
                values[tag] = element.text.strip()
                target.add_artifact(kind, element.text)

    for group in root.iter(MSBUILD_NAMESPACE + 'PropertyGroup'):
        values = {}
        for element in group:
            tag = element.tag.rsplit('}', 1)[-1]
            if element.text and element.text.strip():
                values[tag] = element.text.strip()
        intermediate = values.get('IntDir', '')
        if intermediate:
            target.add_artifact('intermediate directory', intermediate)

        target_name = values.get('TargetName', '')
        if not target_name:
            continue
        target.outputs.append(target_name)
        output_directory = values.get('OutDir', '')
        extension = values.get('TargetExt', '')
        if output_directory:
            binary = output_directory.rstrip('/\\') + os.sep + target_name + extension
            target.add_artifact('target binary', binary)
            condition = group.get('Condition') or ''
            configured = link_outputs.get(condition, {})
            has_explicit_pdb = ('ProgramDatabaseFile' in configured or
                                'ProgramDataBaseFile' in configured)
            if extension.lower() in ('.dll', '.exe') and not has_explicit_pdb:
                target.add_artifact(
                    'symbol file',
                    output_directory.rstrip('/\\') + os.sep + target_name + '.pdb')
        else:
            target.add_artifact('target binary name', target_name + extension)
    # The precompiled header a per-file `Create` or `Use` refers to is stated once, at project
    # scope, so it is read before the per-file settings that inherit it.
    project_precompiled_file = ''
    for group in root.iter(MSBUILD_NAMESPACE + 'ItemDefinitionGroup'):
        element = group.find('.//' + MSBUILD_NAMESPACE + 'PrecompiledHeaderFile')
        if element is not None and element.text and element.text.strip():
            project_precompiled_file = element.text.strip()

    for element in root.iter(MSBUILD_NAMESPACE + 'ClCompile'):
        include = element.get('Include')
        if include:
            target.sources.append(include)
        # A compile option is project-wide when it sits in an item definition and per-file
        # when it sits on the file's own item, and the difference is the whole point: one
        # raises a translation unit and the other raises a project.
        scope = include if include else 'the whole project'
        setting = element.find(MSBUILD_NAMESPACE + 'PrecompiledHeader')
        if setting is not None and setting.text and setting.text.strip() not in ('', 'NotUsing'):
            named = element.find(MSBUILD_NAMESPACE + 'PrecompiledHeaderFile')
            spelled = named.text.strip() if named is not None and named.text else project_precompiled_file
            target.precompiled_headers.append(
                (scope, (setting.text.strip() + ' ' + spelled).strip()))
        forced = element.find(MSBUILD_NAMESPACE + 'ForcedIncludeFiles')
        if forced is not None and forced.text:
            for entry in forced.text.split(';'):
                if entry.strip() and not entry.strip().startswith('%('):
                    target.forced_includes.append((scope, entry.strip()))
        for tag in ('AdditionalOptions', 'EnableEnhancedInstructionSet'):
            option = element.find(MSBUILD_NAMESPACE + tag)
            if option is None or not option.text:
                continue
            for flag in option.text.split():
                if not flag.startswith('%('):
                    target.compile_flags.append((scope, flag))
    if not target.outputs:
        target.outputs.append(name)
        target.add_artifact('target binary name', name)
    return target


def parse_slnx_entries(path):
    """Read a generated `.slnx` into {project name: (project file path, [dependency project names])}.

    The project file path is resolved against the solution's directory, which is what tells a project
    of this workspace from one the solution lists from another.
    """
    entries = {}
    try:
        root = ElementTree.parse(path).getroot()
    except (ElementTree.ParseError, OSError):
        return entries
    directory = os.path.dirname(os.path.abspath(path))
    for project in root.iter('Project'):
        project_path = (project.get('Path') or '').replace('\\', os.sep).replace('/', os.sep)
        name = os.path.splitext(os.path.basename(project_path))[0]
        if not name:
            continue
        names = []
        for dependency in project.iter('BuildDependency'):
            dependency_path = (dependency.get('Project') or '').replace('\\', os.sep).replace('/', os.sep)
            dependency_name = os.path.splitext(os.path.basename(dependency_path))[0]
            if dependency_name:
                names.append(dependency_name)
        entries[name] = (os.path.normpath(os.path.join(directory, project_path)), names)
    return entries


def parse_slnx(path):
    """Read a generated `.slnx` into {project name: [dependency project names]}."""
    return {name: dependencies for name, (_location, dependencies) in parse_slnx_entries(path).items()}


def load_vs_workspace(directory, label, expected):
    workspace = Workspace(label, expected, kind='vs')
    if not os.path.isdir(directory):
        return None
    for entry in sorted(os.listdir(directory)):
        if entry.lower().endswith('.vcxproj'):
            target = parse_vcxproj(os.path.join(directory, entry))
            workspace.targets[target.name] = target
    for entry in sorted(os.listdir(directory)):
        if entry.lower().endswith('.slnx'):
            listed = {}
            for name, (location, dependencies) in parse_slnx_entries(os.path.join(directory, entry)).items():
                if name in workspace.targets:
                    workspace.targets[name].build_dependencies.extend(dependencies)
                    listed[name] = (workspace.targets[name], dependencies)
                elif os.path.isfile(location):
                    listed[name] = (parse_vcxproj(location), dependencies)
                else:
                    listed[name] = (None, dependencies)
            workspace.solutions[entry] = listed
    return workspace


# --- GNU Make front end ----------------------------------------------------------------------

_MAKE_ASSIGNMENT = re.compile(r'^\s*(?P<name>[A-Z_][A-Z_0-9]*)\s*(?:\+=|:=|=)\s*(?P<value>.*)$')
_MAKE_RULE_SOURCE = re.compile(r'^\s*\$\(OBJDIR\)/\S+\s*:\s*(?P<source>\S+)')
_MAKE_PERFILE_USE = re.compile(r'\$\((?P<name>PERFILE_FLAGS_[0-9]+)\)')
_MAKE_PROJECT_RULE = re.compile(r'^(?P<name>[A-Za-z_][A-Za-z0-9_.+-]*)\s*:(?!=)(?P<prerequisites>.*)$')


def parse_make_project(path):
    """Read one generated `.make` project file into a Target."""
    name = os.path.splitext(os.path.basename(path))[0]
    target = Target(name, path)
    variables = {}
    per_file_flags = {}
    pending_source = None
    with open(path, encoding='utf-8', errors='replace') as handle:
        for line in handle:
            # A per-file flag set is a variable, and which file uses it is only visible in the
            # recipe that names both. Nothing else in this file pairs the two, so the pairing is
            # kept here rather than reconstructed from a naming convention.
            recipe = _MAKE_PERFILE_USE.search(line)
            if recipe and pending_source is not None:
                for flag in per_file_flags.get(recipe.group('name'), ()):
                    target.compile_flags.append((pending_source, flag))
                pending_source = None
            rule = _MAKE_RULE_SOURCE.match(line)
            if rule:
                target.sources.append(rule.group('source'))
                pending_source = rule.group('source')
                continue
            assignment = _MAKE_ASSIGNMENT.match(line)
            if not assignment:
                continue
            key = assignment.group('name')
            value = assignment.group('value')
            variables[key] = value.strip()
            if key.startswith('PERFILE_FLAGS_'):
                per_file_flags[key] = [flag for flag in value.split() if not flag.startswith('$(')]
            elif key in ('ALL_CXXFLAGS', 'ALL_CFLAGS'):
                target.compile_flags.extend(
                    ('the whole project', flag) for flag in value.split() if not flag.startswith('$('))
            elif key == 'PCH':
                # Premake writes this only for a project that has one; a project without it has no
                # such assignment at all, while the `.gch` rule template and the empty
                # `FORCE_INCLUDE +=` are written for every project and say nothing.
                if value.strip():
                    target.precompiled_headers.append(('the whole project', value.strip()))
            elif key == 'FORCE_INCLUDE':
                if value.strip():
                    target.forced_includes.append(('the whole project', value.strip()))
            if key == 'DEFINES':
                target.defines.extend(entry[2:] for entry in value.split() if entry.startswith('-D'))
            if key == 'INCLUDES':
                target.include_dirs.extend(entry[2:] for entry in value.split() if entry.startswith('-I'))
            elif key in ('LIBS', 'LDDEPS', 'ALL_LDFLAGS', 'LINKCMD'):
                target.links.extend(entry for entry in value.split() if entry.startswith('-l'))
                target.library_dirs.extend(entry[2:] for entry in value.split() if entry.startswith('-L'))
                if key in ('LIBS', 'LDDEPS'):
                    # A library named as a file rather than with -l: both a link input and, in
                    # LDDEPS, the prerequisite that makes the consumer relink when it changes. The
                    # project's own makefile is a prerequisite too, so that a changed link line
                    # relinks it, and nothing the link reads.
                    target.links.extend(entry for entry in value.split()
                                        if not entry.startswith('-') and not entry.endswith('.make'))
                if key == 'LDDEPS':
                    target.link_dependencies.extend(value.split())
            elif key == 'TARGET':
                expanded = value.strip().replace('$(TARGETDIR)', variables.get('TARGETDIR', ''))
                produced = os.path.basename(expanded)
                if produced and '$' not in produced:
                    target.outputs.append(produced)
                    target.add_artifact('target binary', expanded)
                    target.add_artifact('symbol file', expanded + '.debug')
            elif key == 'OBJDIR':
                target.add_artifact('intermediate directory', value)
    if not target.outputs:
        target.outputs.append(name)
        target.add_artifact('target binary name', name)
    return target


def parse_make_workspace_order(path, known):
    """Read the master `Makefile` into {project name: [project names it builds after]}.

    Only prerequisites naming a project of this workspace are kept. `all`, `clean` and the
    variable-expanded `$(PROJECTS)` say nothing about the order of any two projects.
    """
    order = {}
    try:
        handle = open(path, encoding='utf-8', errors='replace')
    except OSError:
        return order
    with handle:
        for line in handle:
            rule = _MAKE_PROJECT_RULE.match(line)
            if not rule:
                continue
            name = rule.group('name')
            if name not in known:
                continue
            order[name] = [entry for entry in rule.group('prerequisites').split() if entry in known]
    return order


def load_make_workspace(directory, label, expected):
    workspace = Workspace(label, expected, kind='make')
    if not os.path.isdir(directory):
        return None
    for entry in sorted(os.listdir(directory)):
        if entry.lower().endswith('.make'):
            target = parse_make_project(os.path.join(directory, entry))
            workspace.targets[target.name] = target
    order = parse_make_workspace_order(os.path.join(directory, 'Makefile'), workspace.targets)
    for name, prerequisites in order.items():
        workspace.targets[name].build_dependencies.extend(prerequisites)
    return workspace


# --- what the model answers -----------------------------------------------------------------------


def produces_static_library(target):
    """True when this project's output is a static archive rather than a shared library.

    Both front ends are asked the same way. A makefile names the archive in `TARGET`, so the output
    carries `.a`; a generated `.vcxproj` puts the extension in `TargetExt`, which reaches the target
    binary artifact rather than the output name. A shared library's own import library is a separate
    artifact kind, so it cannot be mistaken for this.
    """
    if any(output.lower().endswith('.a') for output in target.outputs):
        return True
    return any(kind in ('target binary', 'target binary name') and path.lower().endswith(('.lib', '.a'))
               for kind, path in target.artifacts)


def linked_static_libraries(workspace, name):
    """The workspace static libraries whose objects end up inside this target, transitively.

    A static library is not a boundary. Its objects are copied into whatever links it, so a forbidden
    include directory, source or import library named by one reaches the consumer exactly as if the
    consumer had named it - while every line of the consumer's own project stays clean. The engine's
    benchmark runner links one such library of engine-neutral fixtures, which is the arrangement
    this exists for.

    A shared library is a boundary and is not followed: its code is resolved when the process loads,
    and what it links is its own project's business, checked there.
    """
    reached = []
    seen = {name}
    frontier = [name]
    while frontier:
        current = workspace.targets.get(frontier.pop())
        if current is None:
            continue
        for other in sorted(workspace.targets):
            if other in seen or not produces_static_library(workspace.targets[other]):
                continue
            if links_project(current, other):
                seen.add(other)
                reached.append(other)
                frontier.append(other)
    return reached


def _artifact_key(target, kind, artifact):
    if kind == 'target binary name':
        return 'name:' + artifact.lower()
    project_directory = os.path.dirname(os.path.abspath(target.location))
    resolved = artifact.replace('$(ProjectDir)', project_directory + os.sep)
    resolved = resolved.replace('\\', os.sep).replace('/', os.sep)
    if not os.path.isabs(resolved):
        resolved = os.path.join(project_directory, resolved)
    return os.path.normcase(os.path.normpath(resolved)).lower()


# --- freshness and loading ------------------------------------------------------------------------


def newest_definition_mtime(repo_root):
    """Newest modification time among the Premake definitions, or 0 when none are present.

    0 means "cannot tell", and every tree is then treated as current. That is the right default for
    a checkout that holds generated trees but not the definitions - a job that only unpacks build
    output - because refusing to check anything would be worse than checking a tree that might be
    stale.
    """
    newest = 0.0
    for base, _directories, files in os.walk(os.path.join(repo_root, PREMAKE_DIR)):
        for name in files:
            if name.lower().endswith('.lua'):
                newest = max(newest, os.path.getmtime(os.path.join(base, name)))
    for relative in GENERATOR_REGISTRIES:
        path = os.path.join(repo_root, relative)
        if os.path.isfile(path):
            newest = max(newest, os.path.getmtime(path))
    return newest


def newest_project_mtime(workspaces):
    """Newest modification time among the generated project files of one tree."""
    newest = 0.0
    for workspace in workspaces:
        for target in workspace.targets.values():
            try:
                newest = max(newest, os.path.getmtime(target.location))
            except OSError:
                continue
    return newest


def generation_mtime(directory, workspaces):
    """When this tree was last generated, falling back for older generator scripts.

    Premake deliberately leaves a project file untouched when its generated bytes are unchanged.
    A successful comment-only regeneration can therefore have no project newer than the input
    definition. The generator scripts write a stamp after both workspaces succeed so freshness
    describes the generation event, not whether Premake happened to rewrite an identical file.
    """
    stamp = os.path.join(directory, GENERATION_STAMP)
    try:
        return os.path.getmtime(stamp)
    except OSError:
        return newest_project_mtime(workspaces)


def load_tree(repo_root, label, relative, kind, expected=((), ())):
    """Load the main and test workspaces of one generated tree, or None when it is not generated.

    `expected` names the projects each workspace must hold, (main, tests). The model only records them,
    for the rule that asks; a tool that reads a tree for its facts leaves them empty.
    """
    directory = os.path.join(repo_root, relative)
    if not os.path.isdir(directory):
        return None
    loader = load_vs_workspace if kind == 'vs' else load_make_workspace
    main = loader(directory, '%s/main' % label, expected[0])
    tests = loader(os.path.join(directory, 'tests'), '%s/tests' % label, expected[1])
    workspaces = [workspace for workspace in (main, tests) if workspace is not None]
    return workspaces or None


# --- the model as a document -----------------------------------------------------------------------


# The document's own version. A reader refuses another, because a field read under the wrong meaning would compare two
# builds on facts neither of them has.
DUMP_FORMAT = 1

# What the document holds of a target, as the model holds it. A pair - a scoped flag, an artifact - is written as a
# list of two.
_TARGET_FIELDS = ('links', 'include_dirs', 'library_dirs', 'sources', 'build_dependencies', 'link_dependencies',
                  'outputs', 'artifacts', 'compile_flags', 'precompiled_headers', 'forced_includes', 'defines')
_PAIRED_FIELDS = ('artifacts', 'compile_flags', 'precompiled_headers', 'forced_includes')


def tree_kind(directory):
    """'vs' or 'make' for a directory a generator wrote, told by the files it holds; None for any other."""
    try:
        names = [name.lower() for name in os.listdir(directory)]
    except OSError:
        return None
    if any(name.endswith(('.vcxproj', '.slnx')) for name in names):
        return 'vs'
    if 'makefile' in names or any(name.endswith('.make') for name in names):
        return 'make'
    return None


def tree_label(directory, repo_root):
    """The name the checks give a generated tree, or the directory's own name for a tree they do not know."""
    wanted = os.path.normcase(os.path.abspath(directory))
    for label, relative, _kind in GENERATED_TREES:
        if os.path.normcase(os.path.abspath(os.path.join(repo_root, relative))) == wanted:
            return label
    return os.path.basename(os.path.normpath(directory))


def from_root(path, repo_root):
    """A path from the repository root with forward slashes, or the absolute path of one outside it."""
    absolute = os.path.abspath(path)
    try:
        relative = os.path.relpath(absolute, os.path.abspath(repo_root))
    except ValueError:
        return absolute.replace('\\', '/')
    if relative == '..' or relative.startswith('..' + os.sep):
        return absolute.replace('\\', '/')
    return relative.replace('\\', '/')


def to_root(path, repo_root):
    """The absolute path `from_root` wrote, under this repository root."""
    if os.path.isabs(path):
        return os.path.normpath(path)
    return os.path.normpath(os.path.join(os.path.abspath(repo_root), path))


def _target_document(target, repo_root):
    document = {'location': from_root(target.location, repo_root)}
    for field in _TARGET_FIELDS:
        values = getattr(target, field)
        document[field] = [list(value) for value in values] if field in _PAIRED_FIELDS else list(values)
    return document


def _target_from(name, document, repo_root):
    target = Target(name, to_root(document['location'], repo_root))
    for field in _TARGET_FIELDS:
        values = document.get(field, [])
        setattr(target, field, [tuple(value) for value in values] if field in _PAIRED_FIELDS else list(values))
    return target


def dump_workspaces(label, kind, workspaces, repo_root):
    """The model of one tree as a document: every target of every workspace, and every solution's projects.

    A project a solution lists is written by its project file. When that file is a target of the tree - a test
    solution lists the main workspace's projects - reading the document back finds it there; a project file outside
    the tree is written whole beside its entry.
    """
    known = {os.path.normcase(os.path.abspath(target.location))
             for workspace in workspaces for target in workspace.targets.values()}
    document = {'format': DUMP_FORMAT, 'tree': label, 'kind': kind, 'workspaces': []}
    for workspace in workspaces:
        solutions = {}
        for solution, listed in workspace.solutions.items():
            entries = {}
            for name, (listed_target, dependencies) in listed.items():
                entry = {'dependencies': list(dependencies), 'location': None}
                if listed_target is not None:
                    entry['location'] = from_root(listed_target.location, repo_root)
                    if os.path.normcase(os.path.abspath(listed_target.location)) not in known:
                        entry['target'] = _target_document(listed_target, repo_root)
                entries[name] = entry
            solutions[solution] = entries
        document['workspaces'].append({
            'label': workspace.label,
            'kind': workspace.kind,
            'expected': list(workspace.expected),
            'targets': {name: _target_document(target, repo_root) for name, target in workspace.targets.items()},
            'solutions': solutions,
        })
    return document


def load_dump(document, repo_root):
    """The workspaces a document describes, as the readers made them."""
    if document.get('format') != DUMP_FORMAT:
        raise ValueError('a build-graph document of format %r, where this reads format %d'
                         % (document.get('format'), DUMP_FORMAT))
    workspaces = []
    by_location = {}
    for entry in document['workspaces']:
        workspace = Workspace(entry['label'], tuple(entry.get('expected', ())), kind=entry['kind'])
        for name, facts in entry['targets'].items():
            target = _target_from(name, facts, repo_root)
            workspace.targets[name] = target
            by_location[os.path.normcase(target.location)] = target
        workspaces.append(workspace)
    for workspace, entry in zip(workspaces, document['workspaces']):
        for solution, listed in entry['solutions'].items():
            projects = {}
            for name, facts in listed.items():
                if facts['location'] is None:
                    listed_target = None
                elif 'target' in facts:
                    listed_target = _target_from(name, facts['target'], repo_root)
                else:
                    listed_target = by_location[os.path.normcase(to_root(facts['location'], repo_root))]
                projects[name] = (listed_target, list(facts['dependencies']))
            workspace.solutions[solution] = projects
    return workspaces


def dump_text(document):
    """The document as text: keys sorted, lists in the model's order, so two dumps of one tree are one text."""
    return json.dumps(document, indent=1, sort_keys=True, ensure_ascii=True) + '\n'


def resolve_tree(tree, repo_root):
    """The directory a tree argument names, as given or from the repository root; None when neither exists."""
    for candidate in (tree, os.path.join(repo_root, tree)):
        if os.path.isdir(candidate):
            return os.path.abspath(candidate)
    return None


def main(argv=None, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest='command', required=True)
    dump = commands.add_parser('dump', help='write the model of one generated tree as a JSON document')
    dump.add_argument('tree', help="a generated tree's directory, absolute or from the repository root")
    dump.add_argument('--output', required=True, help='the file to write')
    dump.add_argument('--repo-root', default=REPO_ROOT,
                      help='the repository the tree belongs to (default: the checkout this script lives in)')
    options = parser.parse_args(argv)
    out = stream if stream is not None else sys.stdout

    directory = resolve_tree(options.tree, options.repo_root)
    kind = tree_kind(directory) if directory else None
    if kind is None:
        out.write('%s: no generated project tree there; generate projects first (01-create_project_files)\n'
                  % options.tree)
        return 1
    label = tree_label(directory, options.repo_root)
    workspaces = load_tree('', label, directory, kind)
    document = dump_workspaces(label, kind, workspaces, options.repo_root)
    parent = os.path.dirname(os.path.abspath(options.output))
    os.makedirs(parent, exist_ok=True)
    with open(options.output, 'w', encoding='ascii') as handle:
        handle.write(dump_text(document))
    out.write('wrote the model of %s, %d targets in %d workspaces, to %s\n'
              % (label, sum(len(workspace.targets) for workspace in workspaces), len(workspaces), options.output))
    return 0


if __name__ == '__main__':
    sys.exit(main())

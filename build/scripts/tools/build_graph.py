# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The model of a generated build tree, the readers that fill it, and how a current tree is told from a stale one.

A tree is the projects one generator wrote for one toolchain: a main workspace and a test workspace beside it. Each
project becomes a `Target` - what it links, includes and compiles, what it builds after, what it writes and how - and
each workspace a `Workspace` with its solutions. The checks that hold the build's rules read a tree through this
model and nothing else, so a reader for another generator gives them a tree without a change to any rule.

Three readers fill it. Two are for what Premake generates: the Visual Studio one (`.vcxproj`, `.slnx`) and the GNU
Make one (`.make`, the master `Makefile`). They read the generated projects rather than the Premake sources, because
the generated graph is what the compiler and the linker obey. The third reads a configured CMake tree
(`build/cmake/<preset>`, `load_cmake_tree`) for the same reason: its File API reply - the targets, their sources,
include directories, defines, precompiled headers, artifacts and direct links, the cache, the files the configure read
and the toolchains - and its compile database, for what each unit is really compiled with. A CMake tree has no
workspaces of its own; the target registry places each target.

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
        # The first-party targets this one passes on to whatever links it - a link or a usage requirement its
        # consumers never wrote. Only a CMake tree states it; a generated project links what it names.
        self.interface_links = []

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
        # The compiler the tree was made for (`msvc`, `clang-cl`, `clang`), and the platform it runs on.
        self.compiler = None
        self.platform = None
        # A CMake tree's facts the generated projects have no place for: the registry records no CMake definition
        # makes yet, the directory it was configured in, and the AFTERNIGHT_ options it was configured with.
        self.pending = ()
        self.build_directory = None
        self.options = {}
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


# --- CMake front end ---------------------------------------------------------------------------------


# Where the CMake presets configure their trees, one directory each (CMakePresets.json's binaryDir).
CMAKE_TREES = os.path.join('build', 'cmake')

# The File API objects a tree's checks read: the shared stateless queries the configure adds with cmake_file_api(QUERY)
# (cmake/AfterNightRegistry.cmake), or the same objects a client's query file asked for.
CMAKE_REPLY_KINDS = ('codemodel-v2', 'cache-v2', 'cmakeFiles-v1', 'toolchains-v1')
CMAKE_CLIENT = 'client-afternight'

# The kinds of target that make a binary of the build. A utility target, an interface library and an object library
# make none, and an imported target is a library the build links rather than one it makes.
CMAKE_BINARY_TYPES = ('EXECUTABLE', 'SHARED_LIBRARY', 'MODULE_LIBRARY', 'STATIC_LIBRARY')

# The folder of the targets a third-party project built in the tree makes (cmake/third_party/): they have no registry
# record and are no targets of the build, and a target that links one links an external library.
CMAKE_THIRD_PARTY_FOLDER = 'third-party'


def cmake_makes_first_party(target):
    """True when a target of a CMake reply is one of the build's own that makes a binary: not imported, not one the
    generator provides, not a third-party project's."""
    return (target.get('type') in CMAKE_BINARY_TYPES and not target.get('imported')
            and not target.get('isGeneratorProvided')
            and (target.get('folder') or {}).get('name') != CMAKE_THIRD_PARTY_FOLDER)

# The cache entry in which the configure lists the registry's records no CMake definition makes yet.
CMAKE_PENDING_ENTRY = 'AN_REGISTRY_PENDING'

# A tree has no workspaces of its own; each target is in the one its registry record names.
CMAKE_WORKSPACES = ('main', 'tests')

# Which compiler each Premake tree was generated for, the identity a CMake tree states in its toolchains object.
GENERATED_TREE_COMPILERS = {'vs2026-msvc': 'msvc', 'vs2026-clang': 'clang-cl', 'make-linux': 'clang'}

_CMAKE_OBJECT_DIRECTORY = re.compile(r'CMakeFiles[\\/]([^\\/]+)\.dir(?:[\\/]|$)')
_DRIVE = re.compile(r'^[A-Za-z]:[\\/]')


class CMakeReplyError(Exception):
    """A configured tree whose File API reply or compile database cannot be read as the checks need it."""


def split_windows(text):
    """A Windows command line split as the C runtime splits one: quotes group and are dropped, 2n backslashes before a
    quote are n and the quote groups, 2n+1 are n and a literal quote."""
    tokens = []
    current = []
    in_quotes = False
    started = False
    index = 0
    while index < len(text):
        character = text[index]
        if character == '\\':
            end = index
            while end < len(text) and text[end] == '\\':
                end += 1
            count = end - index
            if end < len(text) and text[end] == '"':
                current.append('\\' * (count // 2))
                if count % 2:
                    current.append('"')
                    end += 1
                index = end
            else:
                current.append('\\' * count)
                index = end
            started = True
            continue
        if character == '"':
            in_quotes = not in_quotes
            started = True
        elif character in ' \t' and not in_quotes:
            if started:
                tokens.append(''.join(current))
                current = []
                started = False
        else:
            current.append(character)
            started = True
        index += 1
    if started:
        tokens.append(''.join(current))
    return tokens


def split_shell(command):
    """One command line split into words as the POSIX shell splits it, quotes removed: a backslash outside quotes takes
    the next character as it is; inside single quotes nothing is special; inside double quotes a backslash escapes only
    `$`, a backquote, a double quote, a backslash and a newline, and is kept before anything else. (shlex keeps it
    before `$`, which is how CMake writes a run path that names $ORIGIN.) Raises ValueError on a quote left open."""
    words = []
    word = []
    started = False
    quote = None
    index = 0
    while index < len(command):
        character = command[index]
        if quote == "'":
            if character == "'":
                quote = None
            else:
                word.append(character)
        elif quote == '"':
            if character == '"':
                quote = None
            elif character == '\\' and index + 1 < len(command) and command[index + 1] in '$`"\\\n':
                index += 1
                if command[index] != '\n':
                    word.append(command[index])
            else:
                word.append(character)
        elif character in ' \t\n':
            if started:
                words.append(''.join(word))
                word = []
                started = False
        elif character == '\\':
            started = True
            index += 1
            if index < len(command) and command[index] != '\n':
                word.append(command[index])
        elif character in '\'"':
            started = True
            quote = character
        else:
            started = True
            word.append(character)
        index += 1
    if quote is not None:
        raise ValueError('a quote is left open in %r' % command)
    if started:
        words.append(''.join(word))
    return words


def split_command(command, style):
    """One command line as its program reads it: Windows' rules under the Microsoft spelling, the shell's otherwise."""
    if style == 'msvc':
        return split_windows(command)
    try:
        return split_shell(command)
    except ValueError:
        return command.split()


# The compile options whose value is a path, a name or where something is written - no option of the unit, but what it
# reads or writes - in the Microsoft spelling, after `/` or `-`, case and all.
_MSVC_VALUED = ('external:I', 'imsvc', 'I', 'D', 'U', 'Fo', 'Fd', 'Fp', 'Fa', 'Fe', 'Fm', 'FR', 'Fr', 'Fi', 'Yu', 'Yc',
                'doc', 'clang:-MF', 'clang:-MT', 'clang:-MQ')
# The GNU spelling's: those that take the next argument, and those that may carry it joined.
_GNU_SEPARATE = ('-o', '-I', '-isystem', '-iquote', '-idirafter', '-imacros', '-include-pch', '-D', '-U', '-MF', '-MT',
                 '-MQ', '-x', '-target', '-arch', '-Xlinker', '-mllvm')
_GNU_JOINED = ('-I', '-D', '-U', '-isystem', '-iquote', '-idirafter')


def compile_options(tokens, source, style):
    """(the options, the forced includes) of one compile command, its program first.

    What a unit includes, defines, reads and writes is not an option of it: include directories, defines, the object,
    the program database and the precompiled header's own files are left out, and so are its operands - the source
    above all, whose path would otherwise be read as a switch. Under the Microsoft spelling a forced include is `/FI`;
    under the GNU one it is `-include`, which the driver may be handed through `-Xclang`.
    """
    arguments = [token for token in tokens[1:] if token != '-Xclang']
    wanted = os.path.normcase(os.path.normpath(source)) if source else None
    options = []
    forced = []
    index = 0
    while index < len(arguments):
        token = arguments[index]
        index += 1
        if token == '--':
            break
        if wanted is not None and os.path.normcase(os.path.normpath(token)) == wanted:
            continue
        if style == 'msvc' and token[:1] in ('/', '-'):
            name = token[1:]
            if name.startswith('FI'):
                value = name[2:]
                if not value and index < len(arguments):
                    value = arguments[index]
                    index += 1
                forced.append(value)
                continue
            valued = next((prefix for prefix in _MSVC_VALUED if name.startswith(prefix)), None)
            if valued is not None:
                if name == valued:
                    index += 1
                continue
            options.append(token)
            continue
        if not token.startswith('-'):
            continue
        if token == '-include':
            if index < len(arguments):
                forced.append(arguments[index])
                index += 1
            continue
        if token in _GNU_SEPARATE:
            index += 1
            continue
        if any(token.startswith(prefix) and len(token) > len(prefix) for prefix in _GNU_JOINED):
            continue
        options.append(token)
    return options, forced


def _read_json(path):
    try:
        with open(path, encoding='utf-8') as handle:
            return json.load(handle)
    except (OSError, ValueError) as error:
        raise CMakeReplyError('%s cannot be read: %s' % (path, error))


def _absolute(path, base):
    """A path a reply states, relative to `base` unless it is absolute on either platform. A backslash in it is a
    separator wherever it is read: a tree configured on Windows may write one in a link fragment, and no path a tree
    names holds one in a file's name."""
    if os.sep == '/':
        path = path.replace('\\', '/')
    if os.path.isabs(path) or _DRIVE.match(path):
        return os.path.normpath(path)
    return os.path.normpath(os.path.join(base, path))


class CMakeReply:
    """What one configured tree's File API reply holds, by kind."""

    def __init__(self, build_directory, index_path, index, objects, targets, by_id):
        self.build_directory = build_directory
        self.index_path = index_path
        self.index = index
        self.codemodel = objects['codemodel-v2']
        self.cache = {entry['name']: entry.get('value', '') for entry in objects['cache-v2'].get('entries', [])}
        self.cmake_files = objects['cmakeFiles-v1']
        self.toolchains = objects['toolchains-v1']
        # The targets of the build by name, and every target the reply describes, imported ones included, by id.
        self.targets = targets
        self.by_id = by_id
        paths = self.codemodel.get('paths', {})
        self.source_directory = os.path.normpath(paths.get('source', ''))
        self.build_root = os.path.normpath(paths.get('build', build_directory))

    @property
    def ctest(self):
        """The CTest the tree was configured with, which lists its tests."""
        return self.index.get('cmake', {}).get('paths', {}).get('ctest')


def cmake_reply_index(build_directory):
    """The newest reply index a configured tree holds, or None when it holds none."""
    directory = os.path.join(build_directory, '.cmake', 'api', 'v1', 'reply')
    try:
        names = sorted(name for name in os.listdir(directory) if name.startswith('index-') and name.endswith('.json'))
    except OSError:
        return None
    return os.path.join(directory, names[-1]) if names else None


def read_cmake_reply(build_directory):
    """The File API reply of one configured tree, or None when the directory holds none."""
    index_path = cmake_reply_index(build_directory)
    if index_path is None:
        return None
    directory = os.path.dirname(index_path)
    index = _read_json(index_path)
    reply = index.get('reply', {})
    files = {kind: reply[kind]['jsonFile'] for kind in CMAKE_REPLY_KINDS
             if isinstance(reply.get(kind), dict) and 'jsonFile' in reply[kind]}
    for response in reply.get(CMAKE_CLIENT, {}).get('query.json', {}).get('responses', []):
        if 'jsonFile' in response:
            files.setdefault('%s-v%d' % (response.get('kind'), response.get('version', {}).get('major', 0)),
                             response['jsonFile'])
    missing = [kind for kind in CMAKE_REPLY_KINDS if kind not in files]
    if missing:
        raise CMakeReplyError('%s: its File API reply holds no %s object; configure the tree again with its preset'
                              % (build_directory, ', '.join(kind.rsplit('-', 1)[0] for kind in missing)))
    objects = {kind: _read_json(os.path.join(directory, name)) for kind, name in files.items()}
    configurations = objects['codemodel-v2'].get('configurations', [])
    if len(configurations) != 1:
        raise CMakeReplyError('%s: its codemodel describes %d configurations; a tree of a preset describes one'
                              % (build_directory, len(configurations)))
    targets = {}
    by_id = {}
    for entry in configurations[0].get('targets', []):
        target = _read_json(os.path.join(directory, entry['jsonFile']))
        targets[target['name']] = target
        by_id[target['id']] = target
    for entry in configurations[0].get('abstractTargets', []):
        target = _read_json(os.path.join(directory, entry['jsonFile']))
        by_id[target['id']] = target
    return CMakeReply(build_directory, index_path, index, objects, targets, by_id)


def cmake_tree_label(build_directory):
    """The name the checks give a CMake tree: its preset's, which is its directory's."""
    return 'cmake/' + os.path.basename(os.path.normpath(build_directory))


def cmake_tree_directories(repo_root):
    """(label, directory) of every configured tree under build/cmake, by name: a directory whose reply index exists."""
    base = os.path.join(repo_root, CMAKE_TREES)
    try:
        names = sorted(os.listdir(base))
    except OSError:
        return []
    found = []
    for name in names:
        directory = os.path.join(base, name)
        if os.path.isdir(directory) and cmake_reply_index(directory) is not None:
            found.append((cmake_tree_label(directory), directory))
    return found


def cmake_stale_inputs(build_directory, reply=None):
    """The inputs the configure read that changed after it wrote the reply, or are gone; empty for a current tree.

    The inputs are what the reply's cmakeFiles object lists - the definitions, the modules and, because the registry
    module declares them as configure dependencies, the target registry and the isolated source lists - but for CMake's
    own modules and the files the configure itself generated, which no change to the tree's definition touches.
    """
    reply = reply if reply is not None else read_cmake_reply(build_directory)
    if reply is None:
        return []
    written = os.path.getmtime(reply.index_path)
    stale = []
    for entry in reply.cmake_files.get('inputs', []):
        if entry.get('isCMake') or entry.get('isGenerated'):
            continue
        path = _absolute(entry.get('path', ''), reply.source_directory)
        try:
            changed = os.path.getmtime(path) > written
        except OSError:
            changed = True
        if changed and path not in stale:
            stale.append(path)
    return stale


def cmake_compiler(reply):
    """The compiler a tree was configured with, as the checks name it: `msvc`, `clang-cl`, `clang`, or None."""
    for toolchain in reply.toolchains.get('toolchains', []):
        if toolchain.get('language') != 'CXX':
            continue
        compiler = toolchain.get('compiler', {})
        identity = compiler.get('id', '')
        program = os.path.basename(compiler.get('path', '').replace('\\', '/')).lower()
        if identity == 'MSVC':
            return 'msvc'
        if identity == 'Clang':
            return 'clang-cl' if program.startswith('clang-cl') else 'clang'
        return identity.lower() or None
    return None


def _link_artifact(target, root):
    """The file a link line names to link one library: its import library, its archive or its shared object."""
    paths = [_absolute(artifact['path'], root) for artifact in target.get('artifacts', [])]
    for suffixes in (('.lib',), ('.a',), ('.so', '.dylib')):
        for path in paths:
            name = os.path.basename(path).lower()
            if name.endswith(suffixes) or (suffixes[0] == '.so' and '.so.' in name):
                return path
    return None


def _cmake_units(reply, style):
    """{target name: [(source, options, forced includes)]} from the tree's compile database."""
    path = os.path.join(reply.build_directory, 'compile_commands.json')
    if not os.path.isfile(path):
        raise CMakeReplyError('%s holds no compile_commands.json; configure it through a preset, which asks for one'
                              % reply.build_directory)
    units = {}
    for unit in _read_json(path):
        match = _CMAKE_OBJECT_DIRECTORY.search(unit.get('output', ''))
        if match is None:
            continue
        command = unit.get('command')
        tokens = split_command(command, style) if command is not None else list(unit.get('arguments', []))
        source = _absolute(unit.get('file', ''), unit.get('directory', reply.build_root))
        options, forced = compile_options(tokens, source, style)
        units.setdefault(match.group(1), []).append((source, options, forced))
    return units


def _scoped(per_unit, scope_of):
    """[(scope, value)] from [(unit, values)]: a value every unit has is the whole target's, any other its units'."""
    if not per_unit:
        return []
    everywhere = set(per_unit[0][1])
    for _unit, values in per_unit[1:]:
        everywhere &= set(values)
    scoped = []
    for value in per_unit[0][1]:
        if value in everywhere and ('the whole project', value) not in scoped:
            scoped.append(('the whole project', value))
    for unit, values in per_unit:
        for value in values:
            if value not in everywhere and (scope_of(unit), value) not in scoped:
                scoped.append((scope_of(unit), value))
    return scoped


def _cmake_target(reply, target, units, first_party, style, platform, repo_root):
    """One target of the build as the model holds it."""
    name = target['name']
    root = reply.build_root
    source_root = reply.source_directory
    model = Target(name, os.path.join(source_root, target.get('paths', {}).get('source', '.'), 'CMakeLists.txt'))
    kind = target['type']

    on_disk = target.get('nameOnDisk', '')
    model.outputs.append(on_disk or name)
    binary = None
    for artifact in target.get('artifacts', []):
        path = _absolute(artifact['path'], root)
        file_name = os.path.basename(path)
        if file_name == on_disk:
            binary = path
            model.add_artifact('target binary', path)
        elif file_name.lower().endswith('.pdb'):
            model.add_artifact('symbol file', path)
        elif kind in ('SHARED_LIBRARY', 'MODULE_LIBRARY') and file_name.lower().endswith(('.lib', '.a')):
            model.add_artifact('import library', path)
        else:
            model.add_artifact('artifact', path)
    if binary is not None and platform == 'linux' and kind != 'STATIC_LIBRARY':
        model.add_artifact('symbol file', binary + '.debug')
    model.add_artifact('intermediate directory',
                       _absolute(target.get('paths', {}).get('build', '.') + '/CMakeFiles/' + name + '.dir', root))

    # The sources the target compiles. The unit CMake writes to make a precompiled header is none of them: the header
    # is the target's, and is read from its compile group.
    sources = target.get('sources', [])
    compiled = [index for index, source in enumerate(sources)
                if 'compileGroupIndex' in source and not source.get('isGenerated')
                and not os.path.basename(source['path']).startswith('cmake_pch')]
    for index in compiled:
        model.sources.append(_absolute(sources[index]['path'], source_root))
    for group in target.get('compileGroups', []):
        for include in group.get('includes', []):
            path = _absolute(include['path'], source_root)
            if path not in model.include_dirs:
                model.include_dirs.append(path)
        for define in group.get('defines', []):
            if define['define'] not in model.defines:
                model.defines.append(define['define'])
        covered = [index for index in group.get('sourceIndexes', []) if index in compiled]
        for header in group.get('precompileHeaders', []):
            if not covered:
                continue
            if len(covered) == len(compiled):
                entry = ('the whole project', header['header'])
                if entry not in model.precompiled_headers:
                    model.precompiled_headers.append(entry)
                continue
            for index in covered:
                entry = (from_root(model.sources[compiled.index(index)], repo_root), header['header'])
                if entry not in model.precompiled_headers:
                    model.precompiled_headers.append(entry)

    # The units of the target's own sources; the one CMake generates to make a precompiled header is not one of them.
    own = {os.path.normcase(path) for path in model.sources}
    mine = [unit for unit in units if os.path.normcase(unit[0]) in own]

    def scope(path):
        return from_root(path, repo_root)
    model.compile_flags = _scoped([(unit[0], unit[1]) for unit in mine], scope)
    model.forced_includes = [entry for entry in _scoped([(unit[0], unit[2]) for unit in mine], scope)
                             if not os.path.basename(entry[1].replace('\\', '/')).lower().startswith('cmake_pch')]

    # Links: what the target itself names, never what a library it links passes on, and a library of the build by the
    # file a link line names for it, so that a rule reads a link here as it reads one in a generated project.
    first_party_files = set()
    for other in reply.targets.values():
        if other.get('id') in first_party:
            first_party_files.update(os.path.normcase(_absolute(artifact['path'], root))
                                     for artifact in other.get('artifacts', []))
    for entry in target.get('linkLibraries') or []:
        if 'fromDependency' in entry:
            continue
        if 'fragment' in entry:
            model.links.extend(split_command(entry['fragment'], style))
            continue
        other = reply.by_id.get(entry.get('id'))
        if other is None:
            continue
        if entry['id'] in first_party:
            if first_party[entry['id']] not in model.build_dependencies:
                model.build_dependencies.append(first_party[entry['id']])
            path = _link_artifact(other, root)
            if path is not None:
                model.links.append(path)
        elif other.get('imported'):
            path = _link_artifact(other, root)
            if path is not None:
                model.links.append(path)
            for passed in other.get('interfaceLinkLibraries') or []:
                if 'fragment' in passed:
                    model.links.extend(split_command(passed['fragment'], style))
    for entry in target.get('orderDependencies') or []:
        if entry.get('id') in first_party and first_party[entry['id']] not in model.build_dependencies:
            model.build_dependencies.append(first_party[entry['id']])
    named = {os.path.normcase(link) for link in model.links}
    for fragment in target.get('link', {}).get('commandFragments', []):
        role = fragment.get('role')
        for token in split_command(fragment.get('fragment', ''), style):
            if role == 'libraryPath':
                for prefix in ('-LIBPATH:', '/LIBPATH:', '-L'):
                    if token.startswith(prefix) and len(token) > len(prefix):
                        model.library_dirs.append(_absolute(token[len(prefix):], root))
                        break
            elif role == 'libraries':
                # CMake lists a binary's run path and an imported target's interface options among its libraries; a
                # GNU option there names no library but -l does.
                if token.startswith('-') and not token.startswith('-l'):
                    continue
                resolved = token if token.startswith('-') else os.path.normcase(_absolute(token, root))
                if resolved in first_party_files or resolved in named:
                    continue
                named.add(resolved)
                model.links.append(token)

    # What the target passes on to whatever links it. A static library passes its own links on to the link of a
    # program for the archive's sake, and those are its links, not usage requirements; a usage requirement, and any
    # link a shared library or a program passes on, is a link its consumer never wrote.
    passed_on = list(target.get('interfaceCompileDependencies') or [])
    if kind != 'STATIC_LIBRARY':
        passed_on += list(target.get('interfaceLinkLibraries') or [])
    for entry in passed_on:
        passed = first_party.get(entry.get('id'))
        if passed is not None and passed not in model.interface_links:
            model.interface_links.append(passed)
    return model


def _registry(repo_root):
    """The target registry of a checkout, or None when it holds none."""
    if not os.path.isfile(os.path.join(repo_root, GENERATOR_REGISTRIES[0])):
        return None
    import consumer_targets  # It reads this module's model, so it is imported when a tree needs it, not before.
    return consumer_targets.read_registry(consumer_targets.pathlib.Path(repo_root))


def cmake_tree_targets(repo_root):
    """[(a configured tree's directory from the repository root, {the binaries its reply says the build makes})].

    What a campaign runner asks to know a target exists, as it asks whether a generated project file does. A tree
    whose reply cannot be read makes none.
    """
    found = []
    for _label, directory in cmake_tree_directories(repo_root):
        try:
            reply = read_cmake_reply(directory)
        except CMakeReplyError:
            reply = None
        names = set()
        if reply is not None:
            names = {name for name, target in reply.targets.items() if cmake_makes_first_party(target)}
        found.append((from_root(directory, repo_root), names))
    return found


class CMakeRunnableTree:
    """One configured tree as a campaign runner reads it: where its binaries are (`directory`, its runnable tree,
    bin/<tag>/<configuration>), its configuration (`release` or `debug`), the binaries it makes (`targets`), what it is
    instrumented with (`none`, `address`, `thread` or `fuzzer`), its `cache` and the CTest it lists its tests with."""

    def __init__(self, build_directory, label, directory, config, targets, instrumentation, cache, ctest):
        self.build_directory = build_directory
        self.label = label
        self.directory = directory
        self.config = config
        self.targets = targets
        self.instrumentation = instrumentation
        self.cache = cache
        self.ctest = ctest


def cmake_option_on(value):
    """Whether a cache value is one CMake reads as true."""
    return str(value).strip().upper() in ('1', 'ON', 'YES', 'TRUE', 'Y') or (
        str(value).strip().isdigit() and int(str(value).strip()) != 0)


def cmake_runnable_tree(build_directory, repo_root=None):
    """The configured tree in `build_directory`, as a campaign runner reads it (CMakeRunnableTree); a relative
    directory is read from `repo_root` when one is given.

    The instrumentation is the one the options it was configured with ask for: the libFuzzer generation's under
    AFTERNIGHT_FUZZ, else the sanitizer AFTERNIGHT_SANITIZE names. Raises CMakeReplyError for a directory that holds no
    configured tree, or a tree whose cache names no runnable directory or configuration a preset gives.
    """
    if repo_root is not None and not os.path.isabs(build_directory):
        build_directory = os.path.join(repo_root, build_directory)
    reply = read_cmake_reply(build_directory)
    if reply is None:
        raise CMakeReplyError('%s holds no configured tree; configure it with its preset (cmake --preset <name>)'
                              % build_directory)
    directory = reply.cache.get('AN_RUNNABLE_DIRECTORY', '')
    if not directory:
        raise CMakeReplyError('%s: its cache names no AN_RUNNABLE_DIRECTORY, so where its binaries are is unknown; '
                              'configure it with its preset' % build_directory)
    config = reply.cache.get('CMAKE_BUILD_TYPE', '').lower()
    if config not in ('release', 'debug'):
        raise CMakeReplyError('%s is configured for "%s", where a preset configures Release or Debug'
                              % (build_directory, reply.cache.get('CMAKE_BUILD_TYPE', '')))
    if cmake_option_on(reply.cache.get('AFTERNIGHT_FUZZ', '')):
        instrumentation = 'fuzzer'
    else:
        instrumentation = reply.cache.get('AFTERNIGHT_SANITIZE', '').strip() or 'none'
    targets = {name for name, target in reply.targets.items() if cmake_makes_first_party(target)}
    return CMakeRunnableTree(build_directory, cmake_tree_label(build_directory), os.path.normpath(directory), config,
                             targets, instrumentation, reply.cache, reply.ctest)


def load_cmake_tree(build_directory, repo_root=None, registry=None, label=None):
    """The main and tests workspaces of one configured CMake tree, or None when the directory holds no reply.

    A CMake tree has no workspaces: each target is placed in the one its registry record names (`main` when the
    checkout has no registry or no record for it), and a workspace expects every active record of it but those the
    configure lists as pending - made by no CMake definition yet. Read from the File API reply - the targets, their
    sources, include directories, defines, precompiled headers, artifacts and direct links - and from the compile
    database, for what each unit is really compiled with. Raises CMakeReplyError for a reply or a database that cannot
    be read as the checks need it.
    """
    reply = read_cmake_reply(build_directory)
    if reply is None:
        return None
    repo_root = repo_root if repo_root is not None else reply.source_directory
    if registry is None:
        registry = _registry(repo_root)
    label = label or cmake_tree_label(build_directory)
    compiler = cmake_compiler(reply)
    platform = 'linux' if compiler in ('clang', 'gnu') else 'windows'
    style = 'gnu' if platform == 'linux' else 'msvc'
    pending = tuple(name for name in reply.cache.get(CMAKE_PENDING_ENTRY, '').split(';') if name)
    records = registry.targets if registry is not None else {}

    workspaces = {}
    for name in CMAKE_WORKSPACES:
        expected = tuple(sorted(record for record, entry in records.items()
                                if entry.workspace == name and entry.state == 'active' and record not in pending))
        workspace = Workspace('%s/%s' % (label, name), expected, kind='cmake')
        workspace.compiler = compiler
        workspace.platform = platform
        workspace.pending = pending
        workspace.build_directory = build_directory
        workspace.options = {key: value for key, value in reply.cache.items() if key.startswith('AFTERNIGHT_')}
        workspaces[name] = workspace

    units = _cmake_units(reply, style)
    first_party = {target['id']: name for name, target in reply.targets.items() if cmake_makes_first_party(target)}
    for name in sorted(first_party.values()):
        model = _cmake_target(reply, reply.targets[name], units.get(name, []), first_party, style, platform, repo_root)
        record = records.get(name)
        place = record.workspace if record is not None and record.workspace in workspaces else 'main'
        workspaces[place].targets[name] = model
    return [workspaces[name] for name in CMAKE_WORKSPACES]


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
    for workspace in workspaces:
        workspace.compiler = GENERATED_TREE_COMPILERS.get(label)
        workspace.platform = 'linux' if kind == 'make' else 'windows'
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

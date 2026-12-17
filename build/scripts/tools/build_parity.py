# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Compare two builds of AfterNight level by level, so that one build definition can replace another.

"The suites pass" does not prove that two builds make the same thing: a flag lost or gained changes rounding, layout
or inlining in ways no suite may cover. This reads what each build really did and compares it, at six levels:

    L1  the graph: per target its kind, outputs and output directory, the projects it builds after, its link inputs
        by library, include and library directories, defines, precompiled header and forced includes, compile
        flags and sources - the model `build_graph.py` reads;
    L2  the commands: per translation unit the compile command, per binary the link or archive command;
    L3  the binaries: per binary its exports, the libraries it imports, its subsystem and stack reserve and whether
        its manifest is long-path aware; on Linux its dynamic symbols, needed libraries, run path and debug link;
    L4  the behaviour: per suite the cases that ran and how many ran, passed, were skipped and failed;
    L5  the deployment: every file of the runnable directory, with the size of each the build does not produce;
    L6  the time of each timed step, reported and never counted as a difference.

A build is read into a capture directory, once:

    python build/scripts/tools/build_parity.py capture (--premake <tree> | --cmake <build-dir>) --output <dir>
        [--config release] [--binaries <dir> | --no-binaries] [--reader <llvm-readobj>]
        [--results <dir>] [--timings <file>] [--repo-root <dir>]

`--premake <tree>` names a generated Premake tree (`build/vs2026-clang`, `build/vs2026-msvc`, `build/make-linux`),
which must be current and built. L1 is its model; L2 is read from MSBuild's command logs in each target's object
directory, or from `make -n -B` over each project's makefile, asked for the configuration as the makefile names it
(`release_x64` for `--config release`); L3 and L5 from the runnable directory (`bin/<toolchain>/<config>` unless
`--binaries` names another), L3 through `llvm-readobj`; L4 from a directory of gtest JSON reports, as
`AFTERNIGHT_TEST_RESULTS_DIR` gathers them; L6 from a JSON file of {step: seconds}.

`--cmake <build-dir>` names a configured and built CMake tree (`build/cmake/<preset>`). It has no L1: the commands
hold the graph's facts, and the build's rules hold the graph. L2 is read from its `compile_commands.json` (every unit,
each by the target whose object directory it writes) and from what Ninja says of every edge (`ninja -t compdb -x`,
response files expanded), whose links and archives are taken out of the wrappers CMake runs them in; the
configuration, the toolchain and the runnable directory from its cache; L3 to L6 as a Premake capture's.

Two captures are compared:

    python build/scripts/tools/build_parity.py compare <capture> <capture> [--register <file>] [--target <name>]...

It prints one row per difference - level, target, subject, difference, tab-separated - and names a level only one
capture holds. What is one thing written two ways is not a difference: a path from the repository root and one from
the project's directory, `-I` and `/I`, `/D NAME` and `-DNAME`, `-O2` and `/O2`, a compiler's path at the head of its
command, where an object, a program database or a binary is written - and a program database named for a compile
that embeds its debug information (`/Z7`), which writes none - the dependency files and listings a build reads to know
what to compile again, an option given twice, and the order of options where order means nothing. Order means
something for include directories, link inputs and a macro defined more than once, and a difference there is a row.

`--target` compares only the targets it names, at L1, L2 and L4, and at L3 their binaries; L5 is the whole tree's, so
it is not compared then. A target neither capture holds is refused.

A difference the new build makes on purpose is entered in a register, one per line:

    <level> <TAB> <target> <TAB> <subject> <TAB> <difference> <TAB> <why it is intended>

the first four shell patterns matched against a row. A row an entry matches is printed with its reason and does not
fail the comparison.

Exits 0 when every row is explained, 1 when any is not, 2 when an input is not a capture, the register cannot be read
or a target named is in neither capture. `capture` exits 0 when written, 1 when the tree is missing, stale or not
built, or the output is taken.

Tests: build/scripts/tools/build_parity_test.py
"""

from __future__ import annotations

import argparse
import collections
import fnmatch
import json
import ntpath
import os
import posixpath
import re
import shlex
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import binary_imports  # noqa: E402
import build_graph  # noqa: E402

LEVELS = ('L1', 'L2', 'L3', 'L4', 'L5', 'L6')
# The levels a row can belong to; L6 is reported, never counted.
ROW_LEVELS = LEVELS[:-1]

# The capture's own version. A reader refuses another, because a capture read under the wrong meaning would compare
# facts neither build has.
CAPTURE_FORMAT = 1

# The toolchain directory each Premake tree deploys into, under bin/<toolchain>/<config>.
RUNNABLE_TOOLCHAINS = {'vs2026-clang': 'clang-cl', 'vs2026-msvc': 'msvc', 'make-linux': 'clang'}

# How a generator's commands are spelled: Windows' command line and paths, or a POSIX shell's.
STYLE_OF_KIND = {'vs': 'msvc', 'make': 'gnu'}

# The command logs MSBuild keeps in a target's object directory, by what they ran; each toolset names its own.
COMMAND_LOGS = {
    'compile': ('clang-cl.command.1.tlog', 'cl.command.1.tlog'),
    'link': ('lld-link.command.1.tlog', 'link.command.1.tlog'),
    'archive': ('llvm-lib.command.1.tlog', 'lib.command.1.tlog'),
}

# A program a build runs to compile, link or archive, versioned or not.
_PROGRAM = re.compile(r'^(clang\+\+|clang|g\+\+|gcc|c\+\+|cc|ld|ld\.lld|lld|ar|llvm-ar|clang-cl|cl|link|lld-link|lib|'
                      r'llvm-lib)(-\d+(\.\d+)*)?(\.exe)?$', re.IGNORECASE)
_ARCHIVERS = ('ar', 'llvm-ar', 'lib', 'llvm-lib')
SOURCE_EXTENSIONS = ('.c', '.cc', '.cpp', '.cxx', '.c++', '.m', '.mm')
# A header a compile can name as its unit: a precompiled header is compiled from one.
HEADER_EXTENSIONS = ('.h', '.hh', '.hpp', '.hxx', '.h++')

# A configuration a Premake makefile selects on, which it names by the configuration and the platform: `release_x64`.
_MAKE_CONFIGURATION = re.compile(r'^[ \t]*(?:else[ \t]+)?ifeq[ \t]*\(\$\(config\),[ \t]*(?P<name>[^)\s]+)[ \t]*\)',
                                 re.MULTILINE)

OBJECT_EXTENSIONS = ('.obj', '.o', '.res')
LIBRARY_EXTENSIONS = ('.lib', '.a')

# The facts of a command that are a sequence rather than a set, and their plural for a row that says so.
ORDERED_FACTS = {
    'include directory': 'include directories',
    'system include directory': 'system include directories',
    'quote include directory': 'quote include directories',
    'define': 'defines',
    'undefine': 'undefines',
    'forced include': 'forced includes',
    'library': 'libraries',
    'library directory': 'library directories',
    'link': 'links',
    'object': 'objects',
}
# The facts whose order is compared over the values both sides hold even when one holds a value the other does not: a
# link's objects, whose order is the order a program's static objects are made in - and a test framework registers its
# cases, and runs them, in that order - which a precompiled header's object one build links and the other does not
# must not hide.
ORDERED_WHERE_SHARED = ('object',)


class CaptureError(Exception):
    """A tree that cannot be captured: missing, stale, not built, or an output that is taken."""


class CaptureFormatError(Exception):
    """A directory that is not a capture this reads."""


class RegisterError(Exception):
    """A register line that cannot be read as an entry."""


class CompareError(Exception):
    """A comparison asked for what neither capture holds."""


Row = collections.namedtuple('Row', 'level target subject difference')
Entry = collections.namedtuple('Entry', 'level target subject difference reason line')


# --- reading what a build ran ----------------------------------------------------------------------------------------


def read_command_log(path):
    """The records of one MSBuild command log: [(sources, command)].

    A record is a `^` line naming the sources or objects it read, `|` between them, then its command, which a link
    runs on across several lines; the command is those lines joined by a space. MSBuild writes the log in UTF-16 with a
    byte-order mark; a log without one is read as UTF-8.
    """
    with open(path, 'rb') as handle:
        raw = handle.read()
    if raw[:2] in (b'\xff\xfe', b'\xfe\xff'):
        text = raw.decode('utf-16')
    else:
        text = raw.decode('utf-8-sig', errors='replace')
    records = []
    sources = None
    lines = []
    for line in text.splitlines():
        if line.startswith('^'):
            if sources is not None:
                records.append((sources, ' '.join(lines)))
            sources = [entry for entry in line[1:].split('|') if entry]
            lines = []
        elif sources is not None and line.strip():
            lines.append(line.strip())
    if sources is not None:
        records.append((sources, ' '.join(lines)))
    return records


def command_logs(directory):
    """The command logs in one object directory, by what they ran: {'compile'|'link'|'archive': [paths]}."""
    found = {}
    try:
        entries = sorted(os.listdir(directory))
    except OSError:
        return found
    for entry in entries:
        folder = os.path.join(directory, entry)
        if not entry.lower().endswith('.tlog') or not os.path.isdir(folder):
            continue
        for name in sorted(os.listdir(folder)):
            for kind, names in COMMAND_LOGS.items():
                if name.lower() in names:
                    found.setdefault(kind, []).append(os.path.join(folder, name))
    return found


# A Windows command line split as the C runtime splits one; the build-graph model's, which reads the same commands.
split_windows = build_graph.split_windows


def is_program(token):
    """True for a compiler, linker or archiver named by its path or its name."""
    return bool(_PROGRAM.match(re.split(r'[\\/]', token)[-1]))


def compiled_units(tokens):
    """The units one GNU compile command names: its sources, or for a header compiled on its own (`-x c++-header`, a
    precompiled header) that header - the unit MSVC's precompiled header is compiled from is a source, and this one is
    the header itself. A value of an option is never a unit: neither a header the command force-includes nor a file it
    writes."""
    separate = ({'-' + option for option, _fact, _kind in _GNU_COMPILE_VALUES}
                | {'-' + option for option in _GNU_WRITTEN} | set(_JOINED_WITH_NEXT) | {'-imacros'})
    header = any(token == '-x' and following.endswith('-header') for token, following in zip(tokens, tokens[1:]))
    extensions = SOURCE_EXTENSIONS + HEADER_EXTENSIONS if header else SOURCE_EXTENSIONS
    units = []
    arguments = iter(tokens[1:])
    for token in arguments:
        if token in separate:
            next(arguments, None)
        elif not token.startswith('-') and token.lower().endswith(extensions):
            units.append(token)
    return units


def parse_make_dry_run(text):
    """The commands `make -n -B` prints for one project, by what they run: {'compile'|'link'|'archive': [records]}.

    A record is (sources, command) as a command log's is. A compile is a compiler with `-c`; an archive is an
    archiver; a link is a compiler or linker without `-c`. Echoes, directory making and the like are none of them.
    A compile's sources are its units (`compiled_units`), so a precompiled header is named by its header.
    """
    records = {'compile': [], 'link': [], 'archive': []}
    for line in text.splitlines():
        line = line.strip().lstrip('@').strip()
        if not line:
            continue
        try:
            tokens = shlex.split(line)
        except ValueError:
            continue
        if not tokens or not is_program(tokens[0]):
            continue
        name = re.split(r'[\\/]', tokens[0])[-1].lower()
        name = re.sub(r'(-\d+(\.\d+)*)?(\.exe)?$', '', name)
        if name in _ARCHIVERS:
            records['archive'].append(([], line))
        elif '-c' in tokens:
            records['compile'].append((compiled_units(tokens), line))
        else:
            records['link'].append(([], line))
    return records


# --- what one command means ------------------------------------------------------------------------------------------


def _paths(style):
    return ntpath if style == 'msvc' else posixpath


def normalize_path(token, style, directory, repo_root):
    """A path as the build meant it: from the repository root, with forward slashes, whether the command wrote it from
    the root, from its own directory or whole. A path outside the root stays whole. Windows paths are compared without
    case, as Windows opens them."""
    paths = _paths(style)
    text = token.replace('/', '\\') if style == 'msvc' else token
    if not paths.isabs(text):
        text = paths.join(directory, text)
    text = paths.normpath(text)
    root = paths.normpath(repo_root)
    if style == 'msvc':
        text, root = text.lower(), root.lower()
    try:
        relative = paths.relpath(text, root)
    except ValueError:
        relative = None
    if relative is None or relative == paths.pardir or relative.startswith(paths.pardir + paths.sep):
        relative = text
    return relative.replace('\\', '/')


def _tokens(command, style):
    """A command split as its program reads it: by Windows' rules, or the shell's (build_graph.split_command)."""
    return build_graph.split_command(command, style)


# The compile options whose value is a path or a name, by fact, and the options whose value is where something is
# written - compared by their presence, never by their path. Each is matched with `/` or `-` in front of it under
# Windows' spelling and with `-` under GNU's; a Windows option's case is its meaning.
_MSVC_COMPILE_VALUES = (
    ('external:I', 'system include directory', 'path'),
    ('imsvc', 'system include directory', 'path'),
    ('FI', 'forced include', 'name'),
    ('I', 'include directory', 'path'),
    ('D', 'define', 'text'),
    ('U', 'undefine', 'text'),
)
_MSVC_WRITTEN = ('Fo', 'Fd', 'Fp', 'Fa', 'Fe', 'Fm', 'FR', 'Fr', 'Fi', 'doc')
_GNU_COMPILE_VALUES = (
    ('isystem', 'system include directory', 'path'),
    ('idirafter', 'system include directory', 'path'),
    ('iquote', 'quote include directory', 'path'),
    ('include', 'forced include', 'name'),
    ('I', 'include directory', 'path'),
    ('D', 'define', 'text'),
    ('U', 'undefine', 'text'),
)
_GNU_WRITTEN = ('o',)
# What a build hands a compiler so it can tell later which headers a unit read: the build's own record, never a
# difference. Under clang-cl, CMake asks for a dependency file through `-clang:`; the Microsoft compiler lists them.
_MSVC_BOOKKEEPING = ('showIncludes', 'clang:-MD', 'clang:-MMD')
_MSVC_BOOKKEEPING_WITH_VALUE = ('clang:-MT', 'clang:-MF', 'clang:-MQ')
_GNU_BOOKKEEPING = ('-MD', '-MMD', '-MP')
_GNU_BOOKKEEPING_WITH_VALUE = ('-MT', '-MF', '-MQ')
# Options that take the next argument as part of themselves.
_JOINED_WITH_NEXT = ('-Xclang', '-x', '-arch', '-target', '-Xlinker', '-mllvm')
# The compiler's own options, handed it through `-Xclang`, whose value (the next `-Xclang`'s) is a file: CMake names
# the wrapper a target's precompiled header is built from by its whole path, read from the root as any other path.
_COMPILER_FILE_OPTIONS = ('-include', '-include-pch')
# Where Premake's make files write a target's objects, and with them the placeholder of its precompiled header.
_PREMAKE_OBJECTS = 'obj/'


def _value_of(kind, value, style, directory, repo_root):
    if kind == 'path':
        return normalize_path(value, style, directory, repo_root)
    if kind == 'name':
        if '/' in value or '\\' in value:
            return normalize_path(value, style, directory, repo_root)
        return value.lower() if style == 'msvc' else value
    return value


def normalize_compile(command, style, directory, repo_root, source=None):
    """What one compile command means, as {fact: [values]}: its options as a set; its include directories of each
    kind, defines, undefines and forced includes in order; any input other than the unit itself.

    `directory` is where the command ran, so a relative path in it is read from there; `source` is the unit, which is
    left out of the command it is compiled by.
    """
    tokens = _tokens(command, style)
    if tokens and is_program(tokens[0]):
        tokens = tokens[1:]
    precompiled = False
    if style == 'gnu':
        tokens, precompiled = _gnu_precompiled_header_loaded(tokens)
    values = _MSVC_COMPILE_VALUES if style == 'msvc' else _GNU_COMPILE_VALUES
    written = _MSVC_WRITTEN if style == 'msvc' else _GNU_WRITTEN
    prefixes = ('/', '-') if style == 'msvc' else ('-',)
    unit = normalize_path(source, style, directory, repo_root) if source else None
    facts = collections.OrderedDict()

    def add(fact, value):
        facts.setdefault(fact, []).append(value)

    index = 0
    while index < len(tokens):
        token = tokens[index]
        index += 1
        if token == '--':
            continue
        if style == 'msvc' and token[:1] in prefixes and not token.startswith('--'):
            body = token[1:]
            if body in _MSVC_BOOKKEEPING or body.startswith(_MSVC_BOOKKEEPING_WITH_VALUE):
                continue
        if style == 'gnu':
            if token in _GNU_BOOKKEEPING:
                continue
            if token in _GNU_BOOKKEEPING_WITH_VALUE:
                index += 1
                continue
            if token.startswith(_GNU_BOOKKEEPING_WITH_VALUE):
                continue
        if token in _JOINED_WITH_NEXT and index < len(tokens):
            value = tokens[index]
            if (style == 'gnu' and token == '-Xclang' and index >= 3 and tokens[index - 3] == '-Xclang'
                    and tokens[index - 2] in _COMPILER_FILE_OPTIONS):
                value = normalize_path(value, style, directory, repo_root)
            add('option', token + ' ' + value)
            index += 1
            continue
        if token[:1] in prefixes and not token.startswith('--'):
            body = token[1:]
            matched = False
            for name, fact, kind in values:
                if body.startswith(name):
                    value = body[len(name):]
                    if not value:
                        if index >= len(tokens):
                            break
                        value = tokens[index]
                        index += 1
                    add(fact, _value_of(kind, value, style, directory, repo_root))
                    matched = True
                    break
            if matched:
                continue
            for name in written:
                if body.startswith(name) and (style == 'msvc' or body == name):
                    if style == 'gnu' and index < len(tokens):
                        index += 1
                    add('option', token[0] + name + '<path>')
                    matched = True
                    break
            if matched:
                continue
            # Windows' compilers take an option after `-` or `/` alike, so it is written one way here.
            add('option', '/' + body if style == 'msvc' else token)
            continue
        if token.startswith('-'):
            add('option', token)
            continue
        path = normalize_path(token, style, directory, repo_root)
        if path != unit:
            add('input', path)
    options = list(dict.fromkeys(facts.get('option', [])))
    # A compile that embeds its debug information in the object writes no program database, so where /Fd would put
    # one names nothing.
    if style == 'msvc' and '/Z7' in options:
        options = [option for option in options if option != '/Fd<path>']
    if style == 'msvc':
        options = _precompiled_header_use(options, facts)
    else:
        _gnu_precompiled_header_use(facts, precompiled)
    if options:
        facts['option'] = options
    return dict(facts)


def _gnu_precompiled_header_loaded(tokens):
    """(tokens, whether the unit loads a precompiled header) of a GNU compile, without CMake's spelling of that use:
    `-Xclang -include-pch -Xclang <header>.pch`, the wrapper it forces after it (`-Xclang -include -Xclang
    <wrapper>`, which includes the target's header and nothing else), and `-Winvalid-pch`, which asks for a warning
    when the precompiled header cannot be used. A compile that loads none keeps every token."""
    loads = any(token == '-Xclang' and following == '-include-pch' for token, following in zip(tokens, tokens[1:]))
    if not loads:
        return tokens, False
    kept = []
    index = 0
    while index < len(tokens):
        if (tokens[index] == '-Xclang' and index + 3 < len(tokens) and tokens[index + 2] == '-Xclang'
                and tokens[index + 1] in ('-include-pch', '-include')):
            index += 4
            continue
        if tokens[index] != '-Winvalid-pch':
            kept.append(tokens[index])
        index += 1
    return kept, True


def _gnu_precompiled_header_use(facts, loaded):
    """A GNU unit's precompiled header compared by whether the unit is compiled through one: Premake's make file
    forces a placeholder of the target's header from the object directory, the precompiled header (`.gch`) beside it,
    and CMake loads its own (`_gnu_precompiled_header_loaded`). Either is the forced include `<precompiled header>`,
    first, as both builds force it before any other."""
    forced = [value for value in facts.get('forced include', [])
              if not (value.startswith(_PREMAKE_OBJECTS) and value.lower().endswith(HEADER_EXTENSIONS))]
    if loaded or len(forced) < len(facts.get('forced include', [])):
        facts['forced include'] = ['<precompiled header>'] + forced


def _precompiled_header_use(options, facts):
    """A Windows unit's precompiled header compared by whether the unit builds one (/Yc) or is compiled through one
    (/Yu), and whether it forces it into the unit: MSBuild names the target's header, `stdafx.hpp`, and CMake a
    wrapper of its own, `cmake_pch.hxx`, which includes the target's header and nothing else. A forced include that is
    the header the unit's /Yc or /Yu names is that header, whatever it is called."""
    names = set()
    kept = []
    for option in options:
        if option[:3] in ('/Yc', '/Yu') and len(option) > 3:
            names.add(re.split(r'[\\/]', option[3:])[-1].lower())
            kept.append(option[:3] + '<precompiled header>')
        else:
            kept.append(option)
    if names and 'forced include' in facts:
        facts['forced include'] = ['<precompiled header>' if re.split(r'[\\/]', value)[-1].lower() in names else value
                                   for value in facts['forced include']]
    return list(dict.fromkeys(kept))


# The link options whose value is where something is written, compared by its file name alone; those whose value is a
# path compared from the root; and the directory a library is searched in.
_LINK_NAMED_OUTPUTS = ('PDB', 'IMPLIB', 'PGD', 'ILK', 'MAP', 'MANIFESTFILE')
_LINK_PATH_VALUES = ('MANIFESTINPUT', 'DEF', 'NATVIS', 'WHOLEARCHIVE')


def _object_stem(path):
    """An object by the source it came from: `main.obj`, `MAIN.OBJ` and `main.cpp.obj` are one object."""
    name = re.split(r'[\\/]', path)[-1]
    stem, extension = os.path.splitext(name)
    if extension.lower() in OBJECT_EXTENSIONS:
        name = stem
    stem, extension = os.path.splitext(name)
    if extension.lower() in SOURCE_EXTENSIONS + ('.rc',):
        name = stem
    return name


# A GNU linker's options that take the next linker argument as their value; those whose value is a list of
# directories, compared from the root; and the one that names where the linker lists the files it read, which Ninja
# reads to know when to link again - the build's bookkeeping, as a compile's dependency file is.
_LINKER_VALUED = ('-soname', '-h', '-z', '--exclude-libs', '-rpath', '-rpath-link', '--version-script', '-Map', '-e',
                  '--entry', '-T', '--hash-style', '--dependency-file')
_LINKER_DIRECTORIES = ('-rpath', '-rpath-link')
_LINKER_BOOKKEEPING = ('--dependency-file',)


def _linker_arguments(tokens):
    """A GNU link's tokens with each argument the driver hands the linker - through `-Wl,a,b` or `-Xlinker a` alike -
    as ('linker', argument), and every other token as ('driver', token), in order."""
    items = []
    index = 0
    while index < len(tokens):
        token = tokens[index]
        index += 1
        if token == '-Xlinker' and index < len(tokens):
            items.append(('linker', tokens[index]))
            index += 1
        elif token.startswith('-Wl,'):
            items.extend(('linker', part) for part in token[4:].split(',') if part)
        else:
            items.append(('driver', token))
    return items


def normalize_link(command, style, directory, repo_root):
    """What one link or archive command means, as {fact: [values]}: its options as a set; the libraries it links and
    the directories it searches, in order; its objects in order, by the sources they came from; the file it writes, by
    name. A Windows linker's option is the same option in any case, so its name and its value are compared without
    one; a path in it is compared from the root. A GNU linker's option is written `-Wl,<option>[,<value>]` however the
    driver was handed it, and a library inside a whole-archive region is named after `--whole-archive`.
    """
    tokens = _tokens(command, style)
    archiver = False
    if tokens and is_program(tokens[0]):
        name = re.sub(r'(-\d+(\.\d+)*)?(\.exe)?$', '', re.split(r'[\\/]', tokens[0])[-1].lower())
        archiver = name in _ARCHIVERS
        tokens = tokens[1:]
    facts = collections.OrderedDict()

    def add(fact, value):
        facts.setdefault(fact, []).append(value)

    def file_name(value):
        name = re.split(r'[\\/]', value)[-1]
        return name.lower() if style == 'msvc' else name

    if style == 'gnu':
        return _normalize_gnu_link(tokens, archiver, directory, repo_root, facts, add, file_name)
    index = 0
    while index < len(tokens):
        token = tokens[index]
        index += 1
        if token[:1] in ('/', '-') and not token.startswith('--'):
            name, _separator, value = token[1:].partition(':')
            upper = name.upper()
            if upper == 'OUT':
                add('output', file_name(value))
            elif upper == 'LIBPATH':
                add('library directory', normalize_path(value, style, directory, repo_root))
            elif upper in _LINK_NAMED_OUTPUTS:
                add('option', '/%s:%s' % (upper, file_name(value)))
            elif upper in _LINK_PATH_VALUES:
                add('option', '/%s:%s' % (upper, normalize_path(value, style, directory, repo_root)))
            else:
                add('option', '/' + token[1:].upper())
            continue
        lowered = token.lower()
        if lowered.endswith(OBJECT_EXTENSIONS):
            add('object', _object_stem(lowered))
        elif lowered.endswith(LIBRARY_EXTENSIONS) or re.search(r'\.so(\.\d+)*$', lowered):
            add('library', file_name(token))
        else:
            add('input', normalize_path(token, style, directory, repo_root))
    if 'option' in facts:
        facts['option'] = list(dict.fromkeys(facts['option']))
    return dict(facts)


def _normalize_gnu_link(tokens, archiver, directory, repo_root, facts, add, file_name):
    style = 'gnu'
    items = _linker_arguments(tokens)
    whole = False
    states = []
    # The linker joins the directories of every -rpath, and of every -rpath-link, in order, and writes one once.
    directories = collections.OrderedDict((name, []) for name in _LINKER_DIRECTORIES)
    index = 0
    while index < len(items):
        kind, token = items[index]
        index += 1
        if kind == 'linker':
            if token == '--whole-archive':
                whole = True
                continue
            if token == '--no-whole-archive':
                whole = False
                continue
            if token == '--push-state':
                states.append(whole)
                continue
            if token == '--pop-state':
                whole = states.pop() if states else False
                continue
            name, value = token, None
            if token.startswith('-') and '=' in token:
                name, value = token.split('=', 1)
            elif token in _LINKER_VALUED and index < len(items) and items[index][0] == 'linker':
                value = items[index][1]
                index += 1
            if name in _LINKER_BOOKKEEPING:
                continue
            if name in _LINKER_DIRECTORIES and value is not None:
                directories[name].extend(part if part.startswith('$') else normalize_path(part, style, directory,
                                                                                          repo_root)
                                         for part in value.split(':') if part)
                continue
            add('option', '-Wl,%s' % name if value is None else '-Wl,%s,%s' % (name, value))
            continue
        library = '--whole-archive ' if whole else ''
        if token.startswith('-'):
            if token == '-o' and index < len(items):
                add('output', file_name(items[index][1]))
                index += 1
            elif token.startswith('-L'):
                value = token[2:]
                if not value and index < len(items):
                    value = items[index][1]
                    index += 1
                add('library directory', normalize_path(value, style, directory, repo_root))
            elif token.startswith('-l'):
                value = token[2:]
                if not value and index < len(items):
                    value = items[index][1]
                    index += 1
                add('library', library + '-l' + value)
            elif token in _JOINED_WITH_NEXT and index < len(items):
                add('option', token + ' ' + items[index][1])
                index += 1
            else:
                add('option', token)
            continue
        lowered = token.lower()
        if archiver and 'output' not in facts and lowered.endswith('.a'):
            add('output', file_name(token))
        elif archiver and 'output' not in facts and re.match(r'^[a-zA-Z]+$', token):
            add('option', token)
        elif lowered.endswith(OBJECT_EXTENSIONS):
            add('object', _object_stem(token))
        elif lowered.endswith(LIBRARY_EXTENSIONS) or re.search(r'\.so(\.\d+)*$', lowered):
            add('library', library + file_name(token))
        else:
            add('input', normalize_path(token, style, directory, repo_root))
    for name, held in directories.items():
        if held:
            add('option', '-Wl,%s,%s' % (name, ':'.join(dict.fromkeys(held))))
    if 'option' in facts:
        facts['option'] = list(dict.fromkeys(facts['option']))
    return dict(facts)


def _names_a_macro_twice(defines):
    names = [define.split('=', 1)[0] for define in defines]
    return len(set(names)) < len(names)


def _held(values, counts):
    """The values in their order, each no more times than `counts` holds it."""
    taken = collections.Counter()
    held = []
    for value in values:
        if taken[value] < counts[value]:
            taken[value] += 1
            held.append(value)
    return held


def fact_differences(first, second, ordered=ORDERED_FACTS):
    """How two {fact: [values]} differ: [(fact, text)], each value one side has more of than the other, and, where the
    values agree but the order does not, one entry for a fact whose order means something - for a link's objects, the
    order of those both hold, whatever else either holds. The order of defines means something only where a macro is
    defined more than once, the later winning."""
    differences = []
    for fact in sorted(set(first) | set(second)):
        left = list(first.get(fact, []))
        right = list(second.get(fact, []))
        left_counts = collections.Counter(left)
        right_counts = collections.Counter(right)
        if left_counts != right_counts:
            for value in dict.fromkeys(left):
                if left_counts[value] > right_counts[value]:
                    differences.append((fact, 'only in the first: %s' % value))
            for value in dict.fromkeys(right):
                if right_counts[value] > left_counts[value]:
                    differences.append((fact, 'only in the second: %s' % value))
            if fact in ordered and fact in ORDERED_WHERE_SHARED:
                shared = left_counts & right_counts
                left_shared = _held(left, shared)
                right_shared = _held(right, shared)
                if left_shared != right_shared:
                    differences.append((fact, 'in another order: first [%s]; second [%s]'
                                        % (', '.join(left_shared), ', '.join(right_shared))))
        elif fact == 'define' and not _names_a_macro_twice(left) and not _names_a_macro_twice(right):
            continue
        elif fact in ordered and left != right:
            differences.append((fact, 'in another order: first [%s]; second [%s]'
                                % (', '.join(left), ', '.join(right))))
    return differences


def fact_rows(first, second):
    """The differences of two commands as the text of their rows: the fact, then how it differs."""
    rows = []
    for fact, text in fact_differences(first, second):
        if text.startswith('in another order'):
            rows.append('%s %s' % (ORDERED_FACTS.get(fact, fact), text))
        else:
            rows.append('%s %s' % (fact, text))
    return rows


# --- what a binary is ------------------------------------------------------------------------------------------------


def _manifest_long_paths(data):
    if data is None:
        return 'no manifest'
    text = bytes(data).decode('utf-8', errors='replace')
    if re.search(r'<(?:\w+:)?longPathAware[^>]*>\s*true\s*<', text, re.IGNORECASE):
        return 'true'
    return 'false'


def pe_facts(text):
    """The facts of a Windows binary from `llvm-readobj --file-headers --coff-exports --coff-imports
    --coff-resources`: what it exports and imports (a delay-loaded library marked so), its subsystem, its stack
    reserve, and whether its manifest is long-path aware."""
    facts = {'export': [], 'import': [], 'subsystem': [], 'stack reserve': [], 'long path aware': []}
    block = None
    manifest = None
    in_manifest = False
    in_data = False
    for line in text.splitlines():
        stripped = line.strip()
        if stripped in ('Export {', 'Import {', 'DelayImport {'):
            block = stripped.split()[0]
            continue
        if stripped == '}':
            block = None
            continue
        if stripped.startswith('Subsystem:'):
            facts['subsystem'] = [stripped.split(':', 1)[1].split('(')[0].strip()]
        elif stripped.startswith('SizeOfStackReserve:'):
            facts['stack reserve'] = [stripped.split(':', 1)[1].strip()]
        elif stripped.startswith('Name:') and block is not None:
            value = stripped.split(':', 1)[1].strip()
            if block == 'Export':
                facts['export'].append(value)
            elif block == 'Import':
                facts['import'].append(value.lower())
            else:
                facts['import'].append('delay:' + value.lower())
        elif stripped.startswith('Type: MANIFEST'):
            in_manifest = True
            manifest = bytearray()
        elif in_manifest and stripped.startswith('Data ('):
            in_data = True
        elif in_data and stripped == ')':
            in_data = False
            in_manifest = False
        elif in_data:
            match = re.match(r'^[0-9A-Fa-f]+:\s+([0-9A-Fa-f ]+?)\s*\|', stripped)
            if match:
                manifest.extend(bytes.fromhex(match.group(1).replace(' ', '')))
    facts['export'] = sorted(facts['export'])
    facts['import'] = sorted(facts['import'])
    facts['long path aware'] = [_manifest_long_paths(manifest)]
    return facts


def elf_facts(text, debug_link_text=''):
    """The facts of a Linux binary from `llvm-readobj --dynamic-table --needed-libs --dyn-syms` and its
    `--string-dump=.gnu_debuglink`: the dynamic symbols it defines, the libraries it needs, its run path and its
    debug link. A weak definition is a weak export, apart from the exports: a copy of an inline function, a template's
    instance or an inline variable, which a binary emits where its compile kept one out of line, so which of them a
    binary carries follows its compile, where the symbols it defines once are its interface."""
    facts = {'export': [], 'weak export': [], 'needed': [], 'runpath': [], 'rpath': [], 'debug link': []}
    in_needed = False
    in_symbol = False
    name = None
    weak = False
    for line in text.splitlines():
        stripped = line.strip()
        match = re.match(r'^0x[0-9A-Fa-f]+\s+(RUNPATH|RPATH)\s+Library (?:runpath|rpath): \[(.*)\]$', stripped)
        if match:
            facts['runpath' if match.group(1) == 'RUNPATH' else 'rpath'].append(match.group(2))
            continue
        if stripped.startswith('NeededLibraries ['):
            in_needed = True
            continue
        if in_needed:
            if stripped.startswith(']'):
                in_needed = False
            elif stripped:
                facts['needed'].append(stripped)
            continue
        if stripped == 'Symbol {':
            in_symbol = True
            name = None
            weak = False
            continue
        if in_symbol and stripped.startswith('Name:'):
            name = re.sub(r'\s*\(\d+\)$', '', stripped.split(':', 1)[1].strip())
        elif in_symbol and stripped.startswith('Binding:'):
            weak = stripped.split(':', 1)[1].strip().startswith('Weak')
        elif in_symbol and stripped.startswith('Section:'):
            if name and not stripped.split(':', 1)[1].strip().startswith('Undefined'):
                facts['weak export' if weak else 'export'].append(name)
        elif in_symbol and stripped == '}':
            in_symbol = False
    match = re.search(r'\[\s*\d+\]\s+(\S+)', debug_link_text or '')
    facts['debug link'] = [match.group(1)] if match else ['none']
    facts['export'] = sorted(facts['export'])
    facts['weak export'] = sorted(facts['weak export'])
    facts['needed'] = sorted(facts['needed'])
    if not facts['rpath']:
        del facts['rpath']
    return facts


def _exports_alike(first, second):
    """Two {binary: facts} whose binaries read weak exports apart in one capture and not in the other - one taken
    before they were - with the weak exports joined to the exports, so that the same binary compares the same."""
    first, second = dict(first), dict(second)
    for name in set(first) & set(second):
        left, right = first[name], second[name]
        if ('weak export' in left) == ('weak export' in right):
            continue
        if 'weak export' in left:
            first[name] = _weak_joined(left)
        else:
            second[name] = _weak_joined(right)
    return first, second


def _weak_joined(facts):
    joined = {fact: values for fact, values in facts.items() if fact != 'weak export'}
    joined['export'] = sorted(facts.get('export', []) + facts['weak export'])
    return joined


def binary_reader(tool):
    """A reader of one binary's facts through `llvm-readobj`: a function of a path, None for a file that is neither a
    Windows nor a Linux binary."""

    def run(arguments):
        result = subprocess.run([tool] + arguments, capture_output=True, text=True, check=False)
        return result.stdout if result.returncode == 0 else ''

    def read(path):
        with open(path, 'rb') as handle:
            magic = handle.read(4)
        if magic[:2] == b'MZ':
            return pe_facts(run(['--file-headers', '--coff-exports', '--coff-imports', '--coff-resources', path]))
        if magic == b'\x7fELF':
            return elf_facts(run(['--dynamic-table', '--needed-libs', '--dyn-syms', path]),
                             run(['--string-dump=.gnu_debuglink', path]))
        return None

    return read


# --- what a suite did ------------------------------------------------------------------------------------------------


def read_results(directory):
    """Every suite's gtest report in one directory: {suite: {fact: [values]}}, the suite named by its report's file.

    A case counts as run unless gtest did not run it (a disabled one); it failed when it holds a failure, was skipped
    when gtest says so, and passed otherwise.
    """
    suites = {}
    for name in sorted(os.listdir(directory)):
        if not name.lower().endswith('.json'):
            continue
        with open(os.path.join(directory, name), encoding='utf-8') as handle:
            report = json.load(handle)
        cases = []
        counts = collections.Counter()
        for suite in report.get('testsuites', []):
            for case in suite.get('testsuite', []):
                if case.get('status', 'RUN') != 'RUN':
                    continue
                cases.append('%s.%s' % (suite.get('name', ''), case.get('name', '')))
                if case.get('failures'):
                    counts['failed'] += 1
                elif case.get('result') == 'SKIPPED':
                    counts['skipped'] += 1
                else:
                    counts['passed'] += 1
        suites[os.path.splitext(name)[0]] = {
            'cases': sorted(cases), 'ran': [str(len(cases))], 'passed': [str(counts['passed'])],
            'skipped': [str(counts['skipped'])], 'failed': [str(counts['failed'])]}
    return suites


# --- a capture -------------------------------------------------------------------------------------------------------


def _resolved(target, artifact):
    """An artifact's path as its project file means it: from the project's directory unless it is whole."""
    project_directory = os.path.dirname(os.path.abspath(target.location))
    resolved = artifact.replace('$(ProjectDir)', project_directory + os.sep).replace('\\', os.sep).replace('/', os.sep)
    if not os.path.isabs(resolved):
        resolved = os.path.join(project_directory, resolved)
    return os.path.normpath(resolved)


def _config_directory(target, config):
    """A target's object directory for one configuration, when the build made it."""
    for kind, artifact in target.artifacts:
        if kind != 'intermediate directory':
            continue
        components = [part.lower() for part in re.split(r'[\\/]+', artifact) if part]
        if config.lower() in components:
            directory = _resolved(target, artifact)
            if os.path.isdir(directory):
                return directory
    return None


def _vs_commands(workspaces, config, repo_root):
    """L2 of a Visual Studio tree, from each target's command logs, and how many log entries name a source the
    project no longer compiles - left out, because MSBuild keeps them after a source leaves a project."""
    targets = {}
    left_out = 0
    for workspace in workspaces:
        for name, target in sorted(workspace.targets.items()):
            directory = _config_directory(target, config)
            logs = command_logs(directory) if directory else {}
            if not logs:
                continue
            project_directory = os.path.dirname(os.path.abspath(target.location))
            compiled = {normalize_path(source, 'msvc', project_directory, repo_root) for source in target.sources}
            entry = {'directory': build_graph.from_root(project_directory, repo_root), 'compile': [], 'link': [],
                     'archive': []}
            for kind in ('compile', 'link', 'archive'):
                for path in logs.get(kind, []):
                    for sources, command in read_command_log(path):
                        if kind == 'compile':
                            kept = [source for source in sources
                                    if normalize_path(source, 'msvc', project_directory, repo_root) in compiled]
                            left_out += len(sources) - len(kept)
                            if not kept:
                                continue
                            sources = kept
                        entry[kind].append({'sources': sources, 'command': command})
            targets[name] = entry
    return targets, left_out


def run_make_dry(directory, makefile, config):
    """What `make -n -B` prints for one project's makefile: every command it would run, nothing run."""
    try:
        result = subprocess.run(['make', '-n', '-B', '-C', directory, '-f', makefile, 'config=' + config],
                                capture_output=True, text=True, check=False)
    except OSError as error:
        raise CaptureError('make cannot be run here (%s); a make tree is captured on Linux' % error)
    if result.returncode != 0:
        raise CaptureError('make -n -B over %s failed: %s' % (makefile, result.stderr.strip()[:400]))
    return result.stdout


def make_configuration(makefile, config):
    """The name a Premake makefile gives a configuration, and every name it gives one.

    Premake names a makefile's configurations by configuration and platform, `release_x64`, and a makefile asked for
    one it does not name selects none and runs no command - so `config=release` would capture nothing, and nothing
    would say so. The name is the one that is `config` itself or begins with it and an underscore, told apart without
    regard to case; None when there is no such name.
    """
    with open(makefile, encoding='utf-8', errors='replace') as handle:
        names = _MAKE_CONFIGURATION.findall(handle.read())
    wanted = config.lower()
    for name in names:
        if name.lower() == wanted or name.lower().startswith(wanted + '_'):
            return name, names
    return None, names


def _make_commands(workspaces, config, repo_root, run_make):
    targets = {}
    for workspace in workspaces:
        for name, target in sorted(workspace.targets.items()):
            directory = os.path.dirname(os.path.abspath(target.location))
            named, names = make_configuration(target.location, config)
            if named is None:
                raise CaptureError('%s names no %s configuration (it names: %s)'
                                   % (target.location, config, ', '.join(names) or 'none'))
            records = parse_make_dry_run(run_make(directory, os.path.basename(target.location), named))
            if not any(records.values()):
                raise CaptureError('make -n -B over %s printed no command for config=%s'
                                   % (target.location, named))
            targets[name] = {'directory': build_graph.from_root(directory, repo_root),
                             'compile': [{'sources': s, 'command': c} for s, c in records['compile']],
                             'link': [{'sources': s, 'command': c} for s, c in records['link']],
                             'archive': [{'sources': s, 'command': c} for s, c in records['archive']]}
    return targets, 0


def _produced(workspaces, runnable):
    """The files of the runnable directory the build itself writes, from it: every target's binary and symbol file,
    and beside a binary its import library, export file and incremental-link file."""
    runnable = os.path.normcase(os.path.abspath(runnable))
    produced = set()
    for workspace in workspaces:
        for target in workspace.targets.values():
            for kind, artifact in target.artifacts:
                if kind not in ('target binary', 'symbol file', 'import library'):
                    continue
                path = os.path.normcase(_resolved(target, artifact))
                if os.path.dirname(path) != runnable and not path.startswith(runnable + os.sep):
                    continue
                produced.add(os.path.relpath(path, runnable))
                stem = os.path.splitext(path)[0]
                for extension in ('.lib', '.exp', '.ilk'):
                    produced.add(os.path.relpath(stem + extension, runnable))
    return produced


def _binaries(workspaces, runnable):
    """The binaries of the runnable directory the build links: every target's that is a program or a shared
    library, in the directory or in a folder of it (a style plugin's styles/)."""
    runnable_key = os.path.normcase(os.path.abspath(runnable))
    found = {}
    for workspace in workspaces:
        for target in workspace.targets.values():
            for kind, artifact in target.artifacts:
                if kind != 'target binary':
                    continue
                path = _resolved(target, artifact)
                key = os.path.normcase(path)
                if not key.startswith(runnable_key + os.sep) or not os.path.isfile(path):
                    continue
                extension = os.path.splitext(path)[1].lower()
                if extension in ('.lib', '.a'):
                    continue
                found[os.path.relpath(path, runnable).replace('\\', '/')] = path
    return found


def _listing(runnable, produced):
    files = {}
    for base, _directories, names in os.walk(runnable):
        for name in names:
            path = os.path.join(base, name)
            relative = os.path.relpath(path, runnable)
            key = relative.replace('\\', '/')
            files[key] = None if os.path.normcase(relative) in produced else os.path.getsize(path)
    return files


def unwrap_cmake_command(command, style):
    """The compiler's, linker's or archiver's own command out of what Ninja runs for a CMake tree.

    On Windows CMake runs a link inside `cmd /C "cd . && ... && cd ."`, and a program or a library's link through its
    own `cmake -E vs_link_exe|vs_link_dll ... -- <linker> ...`, which embeds the manifest and the resources; on Linux it
    runs a link between `: &&` and `&& :`, with the post-build steps after it. The command is the step that runs a
    compiler, a linker or an archiver, with CMake's wrapper taken off; a command that is one step is itself.
    """
    text = command.strip()
    if style == 'msvc':
        match = re.match(r'^\S*cmd(?:\.exe)?\s+/[Cc]\s+"(.*)"\s*$', text, re.DOTALL)
        if match:
            text = match.group(1)
    steps = [step.strip() for step in text.split(' && ')] if ' && ' in text else [text]
    for step in steps:
        wrapped = re.match(r'^(?:"[^"]*cmake(?:\.exe)?"|\S*cmake(?:\.exe)?)\s+-E\s+vs_link_(?:exe|dll)\b.*?\s--\s+(.*)$',
                           step, re.DOTALL | re.IGNORECASE)
        if wrapped:
            return wrapped.group(1).strip()
        tokens = _tokens(step, style)
        if tokens and is_program(tokens[0]):
            return step
    return text


def read_cmake_cache(build_dir):
    """The entries of a CMake tree's cache, {name: value}; None when the tree was never configured."""
    path = os.path.join(build_dir, 'CMakeCache.txt')
    if not os.path.isfile(path):
        return None
    entries = {}
    with open(path, encoding='utf-8', errors='replace') as handle:
        for line in handle:
            line = line.rstrip('\r\n')
            if not line or line.startswith(('#', '//')):
                continue
            match = re.match(r'^([^:=]+)(?::[^=]*)?=(.*)$', line)
            if match:
                entries[match.group(1)] = match.group(2)
    return entries


def run_ninja_compdb(ninja, build_dir):
    """What Ninja says of every edge of a tree: `ninja -t compdb -x`, response files expanded."""
    try:
        result = subprocess.run([ninja, '-C', build_dir, '-t', 'compdb', '-x'], capture_output=True, text=True,
                                check=False)
    except OSError as error:
        raise CaptureError('ninja cannot be run (%s: %s); run the capture where the tree builds' % (ninja, error))
    if result.returncode != 0:
        raise CaptureError('ninja -t compdb over %s failed: %s' % (build_dir, result.stderr.strip()[:400]))
    return result.stdout


# The target an object belongs to, by the directory CMake compiles it into.
_CMAKE_OBJECT_DIRECTORY = re.compile(r'CMakeFiles[\\/]([^\\/]+)\.dir[\\/]')


def _cmake_target_of(text):
    match = _CMAKE_OBJECT_DIRECTORY.search(text)
    return match.group(1) if match else None


def _is_compile(tokens, style):
    if style == 'msvc':
        return any(token in ('/c', '-c') for token in tokens)
    return '-c' in tokens


def _cmake_commands(build_dir, style, repo_root, ninja, run_ninja):
    """L2 of a CMake tree, and its links' and archives' outputs: ({target: entry}, [(target, kind, path)])."""
    database = os.path.join(build_dir, 'compile_commands.json')
    if not os.path.isfile(database):
        raise CaptureError('%s has no compile_commands.json; configure it with CMAKE_EXPORT_COMPILE_COMMANDS (every '
                           'preset does)' % build_dir)
    with open(database, encoding='utf-8') as handle:
        units = json.load(handle)
    directory = build_graph.from_root(build_dir, repo_root)
    targets = {}

    def entry_of(name):
        return targets.setdefault(name, {'directory': directory, 'compile': [], 'link': [], 'archive': []})

    for unit in units:
        target = _cmake_target_of(unit.get('output', ''))
        if target is None:
            continue
        command = unit.get('command')
        if command is None:
            arguments = unit.get('arguments', [])
            command = subprocess.list2cmdline(arguments) if style == 'msvc' else shlex.join(arguments)
        entry_of(target)['compile'].append({'sources': [unit['file']], 'command': command})

    outputs = []
    for edge in json.loads(run_ninja(ninja, build_dir)):
        command = unwrap_cmake_command(edge.get('command', ''), style)
        tokens = _tokens(command, style)
        if not tokens or not is_program(tokens[0]) or _is_compile(tokens, style):
            continue
        target = next((name for name in map(_cmake_target_of, tokens[1:]) if name), None)
        if target is None:
            raise CaptureError('the link of %s names no object of a target' % edge.get('output', '?'))
        name = re.sub(r'(-\d+(\.\d+)*)?(\.exe)?$', '', re.split(r'[\\/]', tokens[0])[-1].lower())
        kind = 'archive' if name in _ARCHIVERS else 'link'
        entry_of(target)[kind].append({'sources': [], 'command': command})
        output = edge.get('output', '')
        if not os.path.isabs(output):
            output = os.path.join(edge.get('directory', build_dir), output)
        outputs.append((target, kind, os.path.normpath(output)))
    return targets, outputs


def capture_cmake(build_dir, output, repo_root, binaries=None, read_binary=None, results=None, timings=None,
                  run_ninja=run_ninja_compdb):
    """Read one configured and built CMake tree into a capture directory; return what was captured.

    Nothing is written until every level is read.
    """
    build_dir = os.path.abspath(build_dir)
    cache = read_cmake_cache(build_dir)
    if cache is None:
        raise CaptureError('%s holds no CMake cache; configure it through a preset first' % build_dir)
    toolchain = cache.get('AN_TOOLCHAIN')
    if toolchain not in ('clang-cl', 'msvc', 'clang'):
        raise CaptureError('%s was not configured by AfterNight\'s CMake build (its cache names no toolchain)'
                           % build_dir)
    style = 'gnu' if toolchain == 'clang' else 'msvc'
    config = cache.get('CMAKE_BUILD_TYPE', '').lower()
    if os.path.isdir(output) and os.listdir(output):
        raise CaptureError('%s already holds files; capture into an empty directory' % output)

    commands, outputs = _cmake_commands(build_dir, style, repo_root, cache.get('CMAKE_MAKE_PROGRAM', 'ninja'),
                                        run_ninja)
    if not commands:
        raise CaptureError('%s: no target has a command; configure it through a preset first' % build_dir)
    if not any(os.path.isfile(path) for _, _, path in outputs):
        raise CaptureError('%s: none of its binaries exists; build the tree before capturing' % build_dir)
    levels = {'L2': {'style': style, 'targets': commands}}
    summary = {'targets': len(commands), 'commanded': len(commands), 'left out': 0}

    if binaries is None:
        binaries = cache.get('AN_RUNNABLE_DIRECTORY')
    if binaries and os.path.isdir(binaries):
        runnable = os.path.normcase(os.path.abspath(binaries))
        produced = set()
        found = {}
        owners = {}
        for target, kind, path in outputs:
            key = os.path.normcase(path)
            if os.path.dirname(key) != runnable and not key.startswith(runnable + os.sep):
                continue
            relative = os.path.relpath(path, binaries)
            stem = os.path.splitext(relative)[0]
            produced.update({os.path.normcase(relative), os.path.normcase(relative + '.debug')})
            produced.update(os.path.normcase(stem + extension) for extension in ('.pdb', '.lib', '.exp', '.ilk'))
            if kind == 'link' and os.path.isfile(path):
                found[relative.replace('\\', '/')] = path
                owners[relative.replace('\\', '/')] = target
        if read_binary is not None:
            facts = {}
            for relative, path in sorted(found.items()):
                read = read_binary(path)
                if read is not None:
                    facts[relative] = read
            levels['L3'] = {'binaries': facts, 'owners': {key: owners[key] for key in facts}}
            summary['binaries'] = len(facts)
        levels['L5'] = {'directory': build_graph.from_root(binaries, repo_root), 'files': _listing(binaries, produced)}
        summary['files'] = len(levels['L5']['files'])
    if results:
        levels['L4'] = {'suites': read_results(results)}
        summary['suites'] = len(levels['L4']['suites'])
    if timings:
        with open(timings, encoding='utf-8') as handle:
            levels['L6'] = {'timings': {step: float(seconds) for step, seconds in json.load(handle).items()}}

    manifest = {'format': CAPTURE_FORMAT, 'tree': build_graph.from_root(build_dir, repo_root), 'kind': 'cmake',
                'config': config, 'repo_root': os.path.abspath(repo_root), 'commit': _commit(repo_root),
                'levels': [level for level in LEVELS if level in levels]}
    _write_capture(output, levels, manifest)
    return manifest, summary


def _write_capture(output, levels, manifest):
    os.makedirs(output, exist_ok=True)
    for level, data in levels.items():
        with open(os.path.join(output, level.lower() + '.json'), 'w', encoding='utf-8') as handle:
            json.dump(data, handle, indent=1, sort_keys=True)
            handle.write('\n')
    with open(os.path.join(output, 'manifest.json'), 'w', encoding='utf-8') as handle:
        json.dump(manifest, handle, indent=1, sort_keys=True)
        handle.write('\n')


def _commit(repo_root):
    try:
        result = subprocess.run(['git', '-C', repo_root, 'rev-parse', 'HEAD'], capture_output=True, text=True,
                                check=False)
    except OSError:
        return None
    return result.stdout.strip() or None


def capture(tree, output, repo_root, config='release', binaries=None, read_binary=None, results=None,
            timings=None, run_make=run_make_dry):
    """Read one built Premake tree into a capture directory; return what was captured, level by level.

    The tree has to be current: a capture of a tree older than its definitions would record a graph that is not the
    one being built. Nothing is written until every level is read.
    """
    directory = build_graph.resolve_tree(tree, repo_root)
    kind = build_graph.tree_kind(directory) if directory else None
    if kind is None:
        raise CaptureError('%s: no generated project tree there; generate projects first (01-create_project_files)'
                           % tree)
    label = build_graph.tree_label(directory, repo_root)
    workspaces = build_graph.load_tree('', label, directory, kind)
    if not workspaces or not any(workspace.targets for workspace in workspaces):
        raise CaptureError('%s: the tree holds no project' % tree)
    if build_graph.newest_definition_mtime(repo_root) > build_graph.generation_mtime(directory, workspaces):
        raise CaptureError('%s is older than the Premake definitions; regenerate it (01-create_project_files) and '
                           'build it before capturing' % tree)
    if os.path.isdir(output) and os.listdir(output):
        raise CaptureError('%s already holds files; capture into an empty directory' % output)

    levels = {'L1': build_graph.dump_workspaces(label, kind, workspaces, repo_root)}
    style = STYLE_OF_KIND[kind]
    if kind == 'vs':
        commands, left_out = _vs_commands(workspaces, config, repo_root)
    else:
        commands, left_out = _make_commands(workspaces, config, repo_root, run_make)
    if not commands:
        raise CaptureError('%s: no target has a command recorded for %s; build the tree before capturing'
                           % (tree, config))
    levels['L2'] = {'style': style, 'targets': commands}
    summary = {'targets': sum(len(workspace.targets) for workspace in workspaces), 'commanded': len(commands),
               'left out': left_out}

    if binaries is None and label in RUNNABLE_TOOLCHAINS:
        binaries = os.path.join(repo_root, 'bin', RUNNABLE_TOOLCHAINS[label], config)
    if binaries and os.path.isdir(binaries):
        if read_binary is not None:
            facts = {}
            for relative, path in sorted(_binaries(workspaces, binaries).items()):
                read = read_binary(path)
                if read is not None:
                    facts[relative] = read
            levels['L3'] = {'binaries': facts}
            summary['binaries'] = len(facts)
        levels['L5'] = {'directory': build_graph.from_root(binaries, repo_root),
                        'files': _listing(binaries, _produced(workspaces, binaries))}
        summary['files'] = len(levels['L5']['files'])
    if results:
        levels['L4'] = {'suites': read_results(results)}
        summary['suites'] = len(levels['L4']['suites'])
    if timings:
        with open(timings, encoding='utf-8') as handle:
            levels['L6'] = {'timings': {step: float(seconds) for step, seconds in json.load(handle).items()}}

    manifest = {'format': CAPTURE_FORMAT, 'tree': label, 'kind': kind, 'config': config,
                'repo_root': os.path.abspath(repo_root), 'commit': _commit(repo_root),
                'levels': [level for level in LEVELS if level in levels]}
    _write_capture(output, levels, manifest)
    return manifest, summary


# --- comparing two captures ------------------------------------------------------------------------------------------


def load_capture(directory):
    """(manifest, {level: data}) of one capture directory."""
    path = os.path.join(directory, 'manifest.json')
    if not os.path.isfile(path):
        raise CaptureFormatError('%s is not a capture (it holds no manifest.json); capture a tree into it first'
                                 % directory)
    with open(path, encoding='utf-8') as handle:
        manifest = json.load(handle)
    if manifest.get('format') != CAPTURE_FORMAT:
        raise CaptureFormatError('%s is a capture of format %r, where this reads format %d'
                                 % (directory, manifest.get('format'), CAPTURE_FORMAT))
    levels = {}
    for level in manifest.get('levels', []):
        with open(os.path.join(directory, level.lower() + '.json'), encoding='utf-8') as handle:
            levels[level] = json.load(handle)
    return manifest, levels


def _join_root(style, repo_root, relative):
    paths = _paths(style)
    return relative if paths.isabs(relative) else paths.join(repo_root, relative)


def _target_kind(target):
    for kind, artifact in target.artifacts:
        if kind in ('target binary', 'target binary name'):
            extension = os.path.splitext(artifact.replace('\\', '/').rsplit('/', 1)[-1])[1].lower()
            if extension in ('.exe', ''):
                return 'program'
            if extension in ('.dll', '.so'):
                return 'shared library'
            if extension in ('.lib', '.a'):
                return 'static library'
            return extension
    return 'none'


def graph_facts(target, kind, repo_root):
    """What L1 compares of one target of the model, its paths read from the repository root."""
    style = STYLE_OF_KIND.get(kind, 'gnu')
    directory = os.path.dirname(target.location)

    def path(value):
        return normalize_path(value, style, directory, repo_root)

    def scoped(scope, value):
        return '%s: %s' % (scope if scope == 'the whole project' else path(scope), value)

    binaries = [path(artifact) for artifact_kind, artifact in target.artifacts if artifact_kind == 'target binary']
    return {
        'kind': [_target_kind(target)],
        'output': sorted(set(target.outputs)),
        'output directory': sorted({posixpath.dirname(binary) for binary in binaries}),
        'build dependency': sorted(set(target.build_dependencies)),
        'link': [(build_graph.link_base_name(entry) or entry).lower() for entry in target.links],
        'include directory': [path(entry) for entry in target.include_dirs],
        'library directory': [path(entry) for entry in target.library_dirs],
        'define': list(target.defines),
        'precompiled header': sorted(scoped(scope, value) for scope, value in target.precompiled_headers),
        'forced include': sorted(scoped(scope, value) for scope, value in target.forced_includes),
        'compile flag': sorted(scoped(scope, value) for scope, value in target.compile_flags),
        'source': sorted(path(source) for source in target.sources),
    }


def _graph_targets(manifest, data):
    targets = {}
    for workspace in build_graph.load_dump(data, manifest['repo_root']):
        for name, target in workspace.targets.items():
            targets[name] = graph_facts(target, data.get('kind', manifest['kind']), manifest['repo_root'])
    return targets


def _paired_rows(level, first, second, subject_of_missing):
    """Rows of two {name: {fact: [values]}}: a name one side lacks, and each difference of a name both hold."""
    rows = []
    for name in sorted(set(first) | set(second)):
        if name not in second:
            rows.append(Row(level, name, subject_of_missing, 'only in the first'))
        elif name not in first:
            rows.append(Row(level, name, subject_of_missing, 'only in the second'))
        else:
            for fact, text in fact_differences(first[name], second[name]):
                rows.append(Row(level, name, fact, text))
    return rows


def _unit_subject(unit, manifest, style):
    """A unit by its path from the root, or one a build writes itself - the resource compiler's - by its file name:
    each build writes it into its own directories, Premake's object tree or a CMake tree."""
    generated = ['obj/']
    if manifest.get('kind') == 'cmake' and manifest.get('tree'):
        generated.append(manifest['tree'].rstrip('/') + '/')
    text = unit.lower() if style == 'msvc' else unit
    for root in generated:
        if text.startswith(root.lower() if style == 'msvc' else root):
            return 'generated/' + unit.rsplit('/', 1)[-1]
    return unit


def _command_units(manifest, data):
    """{target: {subject: normalized command}} of one capture's L2."""
    style = data['style']
    repo_root = manifest['repo_root']
    units = {}
    for name, entry in data['targets'].items():
        directory = _join_root(style, repo_root, entry['directory'])
        commands = {}
        for record in entry.get('compile', []):
            for source in record['sources']:
                unit = _unit_subject(normalize_path(source, style, directory, repo_root), manifest, style)
                commands[unit] = normalize_compile(record['command'], style, directory, repo_root, source)
        for kind in ('link', 'archive'):
            for record in entry.get(kind, []):
                normalized = normalize_link(record['command'], style, directory, repo_root)
                commands['%s: %s' % (kind, ', '.join(normalized.get('output', ['?'])))] = normalized
        units[name] = commands
    return units


def _command_rows(first, second):
    rows = []
    for name in sorted(set(first) | set(second)):
        if name not in second:
            rows.append(Row('L2', name, 'commands', 'only in the first'))
            continue
        if name not in first:
            rows.append(Row('L2', name, 'commands', 'only in the second'))
            continue
        left, right = first[name], second[name]
        for subject in sorted(set(left) | set(right)):
            if subject not in right:
                rows.append(Row('L2', name, subject, 'only in the first'))
            elif subject not in left:
                rows.append(Row('L2', name, subject, 'only in the second'))
            else:
                rows.extend(Row('L2', name, subject, text) for text in fact_rows(left[subject], right[subject]))
    return rows


def _listing_rows(first, second):
    rows = []
    for path in sorted(set(first) | set(second)):
        if path not in second:
            rows.append(Row('L5', 'runnable directory', path, 'only in the first'))
        elif path not in first:
            rows.append(Row('L5', 'runnable directory', path, 'only in the second'))
        elif first[path] != second[path]:
            def spelled(size):
                return 'built' if size is None else '%d bytes' % size
            rows.append(Row('L5', 'runnable directory', path, '%s in the first, %s in the second'
                            % (spelled(first[path]), spelled(second[path]))))
    return rows


def _timing_lines(first, second):
    lines = []
    for step in sorted(set(first) | set(second)):
        if step not in second:
            lines.append('L6\t%s: %g s, not timed in the second' % (step, first[step]))
        elif step not in first:
            lines.append('L6\t%s: not timed in the first, %g s in the second' % (step, second[step]))
        else:
            change = (second[step] - first[step]) / first[step] * 100.0 if first[step] else 0.0
            lines.append('L6\t%s: %g s, then %g s (%+.0f %%)' % (step, first[step], second[step], change))
    return lines


def _binary_owners(manifest, levels):
    """{binary: target} of a capture's L3: as a CMake capture records it, or by each target's binary in its L1."""
    owners = dict(levels['L3'].get('owners', {}))
    if owners or 'L1' not in levels:
        return owners
    by_name = {}
    for workspace in build_graph.load_dump(levels['L1'], manifest['repo_root']):
        for name, target in workspace.targets.items():
            for kind, artifact in target.artifacts:
                if kind == 'target binary':
                    by_name[re.split(r'[\\/]', artifact)[-1].lower()] = name
    for binary in levels['L3']['binaries']:
        owner = by_name.get(binary.rsplit('/', 1)[-1].lower())
        if owner is not None:
            owners[binary] = owner
    return owners


def _named(data, wanted):
    return {name: value for name, value in data.items() if name in wanted}


def compare(first_directory, second_directory, targets=None):
    """(rows, notes, timing lines) of two captures; with `targets`, of those targets alone."""
    first_manifest, first = load_capture(first_directory)
    second_manifest, second = load_capture(second_directory)
    wanted = set(targets or [])
    if wanted:
        held = set()
        for levels in (first, second):
            held.update(levels.get('L2', {}).get('targets', {}))
            held.update(levels.get('L4', {}).get('suites', {}))
        missing = sorted(wanted - held)
        if missing:
            raise CompareError('the comparison names a target neither capture holds: %s' % ', '.join(missing))
    rows = []
    notes = []
    timings = []
    for level in LEVELS:
        if level not in first and level not in second:
            continue
        if level not in second or level not in first:
            notes.append('%s is not in the %s capture, so it is not compared'
                         % (level, 'second' if level in first else 'first'))
            continue
        if level == 'L1':
            left = _graph_targets(first_manifest, first['L1'])
            right = _graph_targets(second_manifest, second['L1'])
            if wanted:
                left, right = _named(left, wanted), _named(right, wanted)
            rows.extend(_paired_rows('L1', left, right, 'target'))
        elif level == 'L2':
            left = _command_units(first_manifest, first['L2'])
            right = _command_units(second_manifest, second['L2'])
            if wanted:
                left, right = _named(left, wanted), _named(right, wanted)
            rows.extend(_command_rows(left, right))
        elif level == 'L3':
            left, right = first['L3']['binaries'], second['L3']['binaries']
            if wanted:
                left_owners = _binary_owners(first_manifest, first)
                right_owners = _binary_owners(second_manifest, second)
                left = {binary: facts for binary, facts in left.items() if left_owners.get(binary) in wanted}
                right = {binary: facts for binary, facts in right.items() if right_owners.get(binary) in wanted}
            left, right = _exports_alike(left, right)
            rows.extend(_paired_rows('L3', left, right, 'binary'))
        elif level == 'L4':
            left, right = first['L4']['suites'], second['L4']['suites']
            if wanted:
                left, right = _named(left, wanted), _named(right, wanted)
            rows.extend(_paired_rows('L4', left, right, 'suite'))
        elif level == 'L5':
            if wanted:
                notes.append('L5 is not compared when targets are named: the runnable directory is the whole tree\'s')
                continue
            rows.extend(_listing_rows(first['L5']['files'], second['L5']['files']))
        else:
            timings.extend(_timing_lines(first['L6']['timings'], second['L6']['timings']))
    return rows, notes, timings


# --- the register ----------------------------------------------------------------------------------------------------


def read_register(path):
    """The entries of a register file: five tab-separated fields a line, `#` lines and blank lines aside."""
    entries = []
    with open(path, encoding='utf-8') as handle:
        for number, line in enumerate(handle, 1):
            text = line.rstrip('\r\n')
            if not text.strip() or text.lstrip().startswith('#'):
                continue
            fields = text.split('\t')
            if len(fields) != 5:
                raise RegisterError('%s:%d: an entry is five tab-separated fields (level, target, subject, '
                                    'difference, reason); this line has %d' % (path, number, len(fields)))
            level, target, subject, difference, reason = (field.strip() for field in fields)
            if level not in ROW_LEVELS and level != '*':
                raise RegisterError('%s:%d: %r is not a level a row belongs to (%s)'
                                    % (path, number, level, ', '.join(ROW_LEVELS)))
            if not reason:
                raise RegisterError('%s:%d: an entry says why the difference is intended; this one does not'
                                    % (path, number))
            entries.append(Entry(level, target, subject, difference, reason, number))
    return entries


def explaining(entries, row):
    """The first entry whose patterns match every field of the row, or None."""
    for entry in entries:
        if all(fnmatch.fnmatchcase(value, pattern) for value, pattern in
               ((row.level, entry.level), (row.target, entry.target), (row.subject, entry.subject),
                (row.difference, entry.difference))):
            return entry
    return None


# --- the command -----------------------------------------------------------------------------------------------------


def _capture_command(options, out):
    read_binary = None
    notes = []
    if not options.no_binaries:
        reader = binary_imports.find_reader(options.reader)
        if reader is None:
            notes.append('no symbol reader was found, so L3 is not captured; pass --reader <llvm-readobj>')
        else:
            read_binary = binary_reader(reader)
    try:
        if options.cmake:
            manifest, summary = capture_cmake(options.cmake, options.output, options.repo_root,
                                              binaries=options.binaries if not options.no_binaries else '',
                                              read_binary=read_binary, results=options.results,
                                              timings=options.timings)
        else:
            manifest, summary = capture(options.premake, options.output, options.repo_root, config=options.config,
                                        binaries=options.binaries if not options.no_binaries else '',
                                        read_binary=read_binary, results=options.results, timings=options.timings)
    except CaptureError as error:
        out.write('%s\n' % error)
        return 1
    for note in notes:
        out.write('%s\n' % note)
    if 'L1' in manifest['levels']:
        parts = ['L1 %d targets' % summary['targets'],
                 'L2 the commands of %d targets (%d log entries of sources no longer compiled left out)'
                 % (summary['commanded'], summary['left out'])]
    else:
        parts = ['L2 the commands of %d targets' % summary['commanded']]
    if 'binaries' in summary:
        parts.append('L3 %d binaries' % summary['binaries'])
    if 'suites' in summary:
        parts.append('L4 %d suites' % summary['suites'])
    if 'files' in summary:
        parts.append('L5 %d files' % summary['files'])
    if 'L6' in manifest['levels']:
        parts.append('L6 the timings')
    out.write('captured %s (%s) into %s: %s\n' % (manifest['tree'], manifest['config'], options.output,
                                                  '; '.join(parts)))
    return 0


def _compare_command(options, out):
    try:
        entries = read_register(options.register) if options.register else []
        rows, notes, timings = compare(options.first, options.second, options.target)
    except (CaptureFormatError, RegisterError, CompareError, OSError) as error:
        out.write('%s\n' % error)
        return 2
    for note in notes:
        out.write('%s\n' % note)
    explained = 0
    for row in rows:
        entry = explaining(entries, row)
        line = '\t'.join(row)
        if entry is not None:
            explained += 1
            line += '\texplained: %s' % entry.reason
        out.write(line + '\n')
    for line in timings:
        out.write(line + '\n')
    if not rows:
        out.write('no difference between the two captures\n')
        return 0
    unexplained = len(rows) - explained
    out.write('%d difference%s: %d explained by the register, %d unexplained\n'
              % (len(rows), '' if len(rows) == 1 else 's', explained, unexplained))
    return 1 if unexplained else 0


def main(argv=None, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest='command', required=True)
    capture_parser = commands.add_parser('capture', help='read one built tree into a capture directory')
    source = capture_parser.add_mutually_exclusive_group(required=True)
    source.add_argument('--premake', help='a generated Premake tree, built')
    source.add_argument('--cmake', help='a configured CMake tree (build/cmake/<preset>), built')
    capture_parser.add_argument('--output', required=True, help='an empty or new directory for the capture')
    capture_parser.add_argument('--config', default='release', help='the configuration to read (default: release)')
    capture_parser.add_argument('--binaries', default=None,
                                help='the runnable directory (default: bin/<toolchain>/<config>)')
    capture_parser.add_argument('--no-binaries', action='store_true', help='capture neither L3 nor L5')
    capture_parser.add_argument('--reader', default=None, help='llvm-readobj, when it is not on the path')
    capture_parser.add_argument('--results', default=None, help='a directory of gtest JSON reports, for L4')
    capture_parser.add_argument('--timings', default=None, help='a JSON file of {step: seconds}, for L6')
    capture_parser.add_argument('--repo-root', default=build_graph.REPO_ROOT,
                                help='the checkout the tree belongs to (default: the one this script lives in)')
    compare_parser = commands.add_parser('compare', help='compare two captures')
    compare_parser.add_argument('first', help='a capture directory')
    compare_parser.add_argument('second', help='another capture directory')
    compare_parser.add_argument('--register', default=None, help='the differences that are intended')
    compare_parser.add_argument('--target', action='append', default=None,
                                help='compare this target alone (repeat for more); L5 is then not compared')
    options = parser.parse_args(argv)
    out = stream if stream is not None else sys.stdout
    if options.command == 'capture':
        return _capture_command(options, out)
    return _compare_command(options, out)


if __name__ == '__main__':
    sys.exit(main())

# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Hold the capability register of the interface to the suites that prove it.

`src/AfterNightTests/Test_ShellParity/Capabilities.txt` lists every capability of the interface, a record each:

    capability view.context-menu
        title        The context menu of a view, entry for entry
        shared       ViewMenuBuilder.EqualsTheRecordedTree
        observatory  ShellScenario.ViewMenuEntries/observatory

`shared` names cases of code every shell uses - a dialog, a control, a model; `observatory` names cases that drive the
Observatory shell's own window. A case is named `Suite.Case`, and a scenario run for one shell `Suite.Case/<shell>`, as
Google Test names it. The check holds the register to the tree:

- every record states its title and its two lines, in that order, and no capability is listed twice; a line of
  another kind is refused;
- every case named exists in the suites' sources under src/AfterNightTests - a `TEST`, `TEST_F`, `TEST_P`,
  `TYPED_TEST` or `TYPED_TEST_P` of that suite and name - and a case named for a shell is a value-parameterised case,
  named on that shell's line; a value-parameterised case named whole, every instance of it, is named so only on the
  `shared` line;
- a case named is not disabled, and the file that defines it is a unit of a suite: a source list of
  `build/scripts/tools/isolated_sources.txt` that a test target of `build/scripts/tools/consumer_targets.txt` compiles;
  a case on a shell's line is compiled into a suite that links that shell's library - a case of the integration's
  suite, which links no shell, drives no shell's window;
- every capability has an `observatory` line: one case or more, or the word `pending` until its cases are written.

An empty `shared` line is a capability with no code of it shared.

With `--require-shell <shell>`, no line of that shell may be `pending` or empty: every capability names a case that
drives that shell.

Usage:
    python build/scripts/tools/check_shell_capabilities.py [--repo-root <dir>] [--require-shell <shell>]
"""

from __future__ import annotations

import argparse
import dataclasses
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
REGISTER = 'src/AfterNightTests/Test_ShellParity/Capabilities.txt'
TESTS_ROOT = 'src/AfterNightTests'
TARGETS = 'build/scripts/tools/consumer_targets.txt'
SOURCE_LISTS = 'build/scripts/tools/isolated_sources.txt'
SHELLS = ('observatory',)
# The library a suite links when it drives a shell's own window.
SHELL_LIBRARIES = {'observatory': 'AfterNightShellObservatory'}
DISABLED = 'DISABLED_'
FIELDS = ('title', 'shared') + SHELLS
PENDING = 'pending'

CAPABILITY_NAME = re.compile(r'^[a-z][a-z0-9-]*(\.[a-z][a-z0-9-]*)+$')
CASE_NAME = re.compile(r'^([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)(?:/([A-Za-z0-9_-]+))?$')
CASE_DEFINITION = re.compile(
    r'\b(TEST|TEST_F|TEST_P|TYPED_TEST|TYPED_TEST_P)\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)\s*,\s*([A-Za-z_][A-Za-z0-9_]*)\s*\)')
SOURCE_SUFFIXES = ('.cpp', '.h', '.hpp', '.inl')


@dataclasses.dataclass
class Capability:
    name: str
    line: int
    fields: dict[str, str] = dataclasses.field(default_factory=dict)

    def cases(self, field: str) -> list[str]:
        text = self.fields.get(field, '')
        return [name.strip() for name in text.split(',') if name.strip()]


def read_register(repo_root: pathlib.Path) -> tuple[list[Capability], list[str]]:
    """The register's records, and what is wrong with its form."""
    path = repo_root / REGISTER
    if not path.is_file():
        return [], [f'{REGISTER} does not exist']
    problems: list[str] = []
    capabilities: list[Capability] = []
    current: Capability | None = None
    for number, raw in enumerate(path.read_text(encoding='utf-8-sig').splitlines(), start=1):
        line = raw.rstrip()
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        where = f'{REGISTER}:{number}'
        if line.startswith('capability '):
            current = Capability(name=line[len('capability '):].strip(), line=number)
            capabilities.append(current)
            continue
        if not line.startswith('    ') or current is None:
            problems.append(f'{where}: {line.strip()!r} is neither a capability nor a line of one')
            continue
        field, _, value = line.strip().partition(' ')
        if field not in FIELDS:
            problems.append(f'{where}: {current.name} has a line {field!r}, which is not one of {", ".join(FIELDS)}')
            continue
        if field in current.fields:
            problems.append(f'{where}: {current.name} states its {field} line twice')
            continue
        expected = FIELDS[len(current.fields)] if len(current.fields) < len(FIELDS) else None
        if field != expected:
            problems.append(f'{where}: {current.name} states its {field} line where its {expected} line belongs; the '
                            f'lines are {", ".join(FIELDS)}, in that order')
        current.fields[field] = value.strip()
    return capabilities, problems


@dataclasses.dataclass
class Definition:
    macro: str
    files: set[str] = dataclasses.field(default_factory=set)


def scan_cases(repo_root: pathlib.Path) -> dict[tuple[str, str], Definition]:
    """Every case the suites define, by suite and name, with the macro that defines it and the files it is in."""
    cases: dict[tuple[str, str], Definition] = {}
    root = repo_root / TESTS_ROOT
    if not root.is_dir():
        return cases
    for path in sorted(root.rglob('*')):
        if path.suffix not in SOURCE_SUFFIXES or not path.is_file():
            continue
        text = path.read_bytes().decode('utf-8', errors='replace')
        relative = path.relative_to(repo_root).as_posix()
        for match in CASE_DEFINITION.finditer(text):
            definition = cases.setdefault((match.group(2), match.group(3)), Definition(match.group(1)))
            definition.files.add(relative)
    return cases


@dataclasses.dataclass
class Suites:
    """Which test targets compile a file, and what each target links."""
    compiling: dict[str, set[str]] = dataclasses.field(default_factory=dict)
    links: dict[str, set[str]] = dataclasses.field(default_factory=dict)
    known: bool = False


def read_suites(repo_root: pathlib.Path) -> Suites:
    """The test targets of the registry, their source lists' units and their dependencies; nothing known without
    the two files."""
    suites = Suites()
    targets_path = repo_root / TARGETS
    lists_path = repo_root / SOURCE_LISTS
    if not targets_path.is_file() or not lists_path.is_file():
        return suites
    units: dict[str, set[str]] = {}
    current_list: str | None = None
    for raw in lists_path.read_text(encoding='utf-8-sig').splitlines():
        line = raw.rstrip()
        if line.startswith('sources '):
            current_list = line[len('sources '):].strip()
            units.setdefault(current_list, set())
            continue
        stripped = line.strip()
        if current_list is not None and stripped.startswith('unit '):
            units[current_list].add(stripped[len('unit '):].strip().replace('\\', '/'))
    target: str | None = None
    for raw in targets_path.read_text(encoding='utf-8-sig').splitlines():
        line = raw.rstrip()
        if line.startswith('target '):
            target = line[len('target '):].strip()
            continue
        stripped = line.strip()
        if target is None or not raw.startswith('    '):
            continue
        field, _, value = stripped.partition(' ')
        if field == 'depends':
            suites.links[target] = {name.strip() for name in value.split(',') if name.strip()}
        elif field == 'sources' and value.strip().startswith('@'):
            for unit in units.get(value.strip()[1:], set()):
                suites.compiling.setdefault(unit, set()).add(target)
    suites.known = True
    return suites


def compiled_problems(where: str, field: str, suite: str, case: str, definition: Definition,
                      suites: Suites) -> list[str]:
    """What is wrong with where a named case is compiled: in no suite, or, on a shell's line, in no suite that links
    that shell."""
    if not suites.known:
        return []
    targets = set()
    for file in definition.files:
        targets |= suites.compiling.get(file, set())
    if not targets:
        return [f'{where} names {suite}.{case} on its {field} line, defined in {", ".join(sorted(definition.files))}, '
                'which no suite compiles']
    library = SHELL_LIBRARIES.get(field)
    if library is not None and not any(library in suites.links.get(target, set()) for target in targets):
        return [f'{where} names {suite}.{case} on its {field} line, compiled into {", ".join(sorted(targets))}, which '
                f'does not link {library}: a case there drives no {field} window; name it on the shared line']
    return []


def case_problems(capability: Capability, field: str, name: str, cases: dict[tuple[str, str], Definition],
                  suites: Suites | None = None) -> list[str]:
    where = f'{REGISTER}:{capability.line}: {capability.name}'
    match = CASE_NAME.match(name)
    if match is None:
        return [f'{where} names {name!r} on its {field} line, which is not a case name (Suite.Case or '
                'Suite.Case/<shell>)']
    suite, case, instance = match.groups()
    if suite.startswith(DISABLED) or case.startswith(DISABLED):
        return [f'{where} names {suite}.{case} on its {field} line, a disabled case, which proves nothing']
    definition = cases.get((suite, case))
    if definition is None:
        return [f'{where} names {suite}.{case} on its {field} line, which no suite under {TESTS_ROOT} defines']
    compiled = compiled_problems(where, field, suite, case, definition, suites or Suites())
    if compiled:
        return compiled
    macro = definition.macro
    parameterised = macro == 'TEST_P'
    if instance is None:
        # A parameterised case named whole means every instance of it - on a shell's line, the one run for that shell.
        if parameterised and field in SHELLS:
            return [f'{where} names {suite}.{case}, a value-parameterised case, on its {field} line without the '
                    f'instance run for that shell; name it {suite}.{case}/{field}']
        return []
    if not parameterised:
        return [f'{where} names {name}, an instance of {suite}.{case}, which is not a value-parameterised case']
    if instance in SHELLS and instance != field:
        return [f'{where} names {name}, a case run for the {instance} shell, on its {field} line']
    if field in SHELLS and instance != field:
        return [f'{where} names {name} on its {field} line, which names the instance a case ran for that shell in: '
                f'{suite}.{case}/{field}']
    return []


def check(repo_root: pathlib.Path, required_shells: tuple[str, ...] = ()) -> list[str]:
    capabilities, problems = read_register(repo_root)
    cases = scan_cases(repo_root)
    suites = read_suites(repo_root)
    seen: dict[str, int] = {}
    for capability in capabilities:
        where = f'{REGISTER}:{capability.line}: {capability.name}'
        if not CAPABILITY_NAME.match(capability.name):
            problems.append(f'{where} is not a capability name: lowercase words joined by hyphens, an area and a '
                            'capability joined by a dot')
        if capability.name in seen:
            problems.append(f'{where} is listed twice; first at line {seen[capability.name]}')
            continue
        seen[capability.name] = capability.line
        missing = [field for field in FIELDS if field not in capability.fields]
        if missing:
            problems.append(f'{where} states no {", ".join(missing)} line')
        if 'title' in capability.fields and not capability.fields['title']:
            problems.append(f'{where} has an empty title')
        for field in ('shared',) + SHELLS:
            if field not in capability.fields:
                continue
            names = capability.cases(field)
            if len(names) != len(set(names)):
                problems.append(f'{where} names a case twice on its {field} line')
            if field == 'observatory' or field in required_shells:
                if not names:
                    problems.append(f'{where} names no case on its {field} line, and is not {PENDING}')
                    continue
                if PENDING in names:
                    if len(names) > 1:
                        problems.append(f'{where} is {PENDING} on its {field} line and names cases there too')
                    elif field in required_shells:
                        problems.append(f'{where} is still {PENDING} for the {field} shell')
                    continue
            for name in names:
                if name == PENDING:
                    problems.append(f'{where} is {PENDING} on its {field} line, which only an observatory line may be')
                    continue
                problems.extend(case_problems(capability, field, name, cases, suites))
    return problems


def summary(repo_root: pathlib.Path) -> str:
    capabilities, _ = read_register(repo_root)
    named = {field: sum(len([name for name in capability.cases(field) if name != PENDING])
                        for capability in capabilities) for field in ('shared',) + SHELLS}
    pending = sum(1 for capability in capabilities if capability.cases('observatory') == [PENDING])
    return (f'the capability register holds {len(capabilities)} capabilities and the suites define every case it '
            f'names: shared {named["shared"]}, observatory {named["observatory"]}; {pending} pending for the '
            f'observatory shell')


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--repo-root', type=pathlib.Path, default=REPO_ROOT)
    parser.add_argument('--require-shell', action='append', choices=SHELLS, default=[],
                        help='a shell every capability must name a case of: none may be pending')
    arguments = parser.parse_args(argv)
    repo_root = arguments.repo_root.resolve()
    problems = check(repo_root, tuple(arguments.require_shell))
    for problem in problems:
        print(f'ERROR: {problem}', file=sys.stderr)
    if problems:
        print(f'{len(problems)} capability register problem(s)', file=sys.stderr)
        return 1
    print(summary(repo_root))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())

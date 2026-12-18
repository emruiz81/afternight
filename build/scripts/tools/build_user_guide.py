# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Build the user guide: MkDocs, strictly, in an environment of the guide's own pinned requirements.

    python build/scripts/tools/build_user_guide.py [--dry-run]

The guide is built from docs/user-guide/mkdocs.yml into docs/user-guide/site, the folder both installers bundle and the
documentation workflow publishes. The environment is docs/user-guide/.venv, made with the Python that runs this tool
when it does not exist yet, and pip installs docs/user-guide/requirements.txt into it with --require-hashes, so every
package is the one whose hash the file pins and nothing reaches the interpreter outside the environment. The build is
strict: a warning - a broken link, a page the navigation does not name - fails it. AFTERNIGHT_GUIDE_VERSION, the version
a release builds the guide for, which its footer and home page state, passes through to MkDocs.

The steps, in order: the environment made, when it is missing; pip bootstrapped into it with ensurepip, when it has
none; the requirements installed; the guide built. --dry-run prints them and runs nothing.

Exits 0 when the guide is built, 1 when a step fails or the guide's configuration is missing.

Tests: build/scripts/tools/build_user_guide_test.py
"""

from __future__ import annotations

import argparse
import dataclasses
import os
import pathlib
import subprocess
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
GUIDE = 'docs/user-guide'


@dataclasses.dataclass
class Step:
    """One command the build runs, from the repository's root, with what it adds to the environment; `when`, if set,
    is a check the step runs only after it fails."""
    description: str
    argv: list
    environment: dict = dataclasses.field(default_factory=dict)
    when: list = None


def environment_python(environment_root, windows=None):
    """The interpreter of a virtual environment, where venv puts it on this platform."""
    windows = os.name == 'nt' if windows is None else windows
    return os.path.join(environment_root, 'Scripts', 'python.exe') if windows else \
        os.path.join(environment_root, 'bin', 'python')


def plan(repo_root, python=None, windows=None):
    """The steps that build the guide, or raise FileNotFoundError naming what the guide is missing."""
    guide = os.path.join(str(repo_root), *GUIDE.split('/'))
    for name in ('requirements.txt', 'mkdocs.yml'):
        if not os.path.isfile(os.path.join(guide, name)):
            raise FileNotFoundError('%s/%s does not exist' % (GUIDE, name))
    environment_root = os.path.join(guide, '.venv')
    interpreter = environment_python(environment_root, windows)
    steps = []
    if not os.path.isfile(interpreter):
        steps.append(Step('make the guide\'s environment at %s/.venv' % GUIDE,
                          [python or sys.executable, '-m', 'venv', environment_root]))
    steps.append(Step('bootstrap pip into the environment when it has none',
                      [interpreter, '-m', 'ensurepip', '--upgrade'], when=[interpreter, '-m', 'pip', '--version']))
    steps.append(Step('install the guide\'s hashed requirements into the environment',
                      [interpreter, '-m', 'pip', 'install', '--require-hashes', '-r', GUIDE + '/requirements.txt'],
                      {'PIP_REQUIRE_VIRTUALENV': 'true'}))
    steps.append(Step('build the guide strictly into %s/site' % GUIDE,
                      [interpreter, '-m', 'mkdocs', 'build', '-f', GUIDE + '/mkdocs.yml', '--strict']))
    return steps


def run(step, repo_root):
    environment = dict(os.environ)
    environment.update(step.environment)
    if step.when is not None:
        checked = subprocess.run(step.when, cwd=str(repo_root), env=environment, capture_output=True, check=False)
        if checked.returncode == 0:
            return 0
    return subprocess.run(step.argv, cwd=str(repo_root), env=environment, check=False).returncode


def main(argv=None, repo_root=REPO_ROOT, runner=run, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--dry-run', action='store_true', help='print the steps, and run none')
    arguments = parser.parse_args(argv)
    out = stream if stream is not None else sys.stdout
    try:
        steps = plan(repo_root)
    except FileNotFoundError as error:
        out.write('refused: %s\n' % error)
        return 1
    for step in steps:
        words = ' '.join(step.argv)
        added = ''.join('%s=%s ' % pair for pair in sorted(step.environment.items()))
        condition = ' (unless %s succeeds)' % ' '.join(step.when) if step.when else ''
        out.write('== %s\n%s%s%s\n' % (step.description, added, words, condition))
        out.flush()
        if arguments.dry_run:
            continue
        code = runner(step, repo_root)
        if code != 0:
            out.write('failed (exit code %d): %s\n' % (code, step.description))
            return 1
    if not arguments.dry_run:
        out.write('The user guide is built in %s/site.\n' % GUIDE)
    return 0


if __name__ == '__main__':
    sys.exit(main())

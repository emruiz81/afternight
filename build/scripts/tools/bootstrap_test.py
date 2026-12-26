# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for bootstrap.py: the commands each step runs, read from a versions file in a dry run on a host the test
describes, a download whose digest differs refused, the tool check, and the repository's versions file.

Run with:
    python build/scripts/tools/bootstrap_test.py
"""

from __future__ import annotations

import copy
import io
import json
import os
import pathlib
import re
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bootstrap  # noqa: E402

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
STUDIO = os.path.join('C:', os.sep, 'VS')
PINNED_APPIMAGETOOL = json.loads((REPO_ROOT / bootstrap.VERSIONS).read_text(encoding='utf-8'))['appimagetool']['sha256']
# The appimagetool a packager of before the pin downloaded as the newest of its day, which a checkout may still hold.
UNPINNED_APPIMAGETOOL = 'b90f4a8b18967545fda78a445b27680a1642f1ef9488ced28b65398f2be7add2'
PINNED_APPIMAGE_RUNTIME = json.loads((REPO_ROOT / bootstrap.VERSIONS).read_text(encoding='utf-8'))['appimage-runtime'][
    'sha256']
# The runtime appimagetool downloads when handed none: the continuous build of its day, here the one of 2026-10-19.
UNPINNED_APPIMAGE_RUNTIME = '617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46'


class FakeHost(bootstrap.Host):
    """A machine the test describes: the files it holds, what its programs print, and what a download brings."""

    def __init__(self, platform, files=(), outputs=None, programs=None, download_bytes=b'', inno=(None, None),
                 root=None, digests=None):
        super().__init__(platform)
        self.files = set(os.path.normcase(os.path.normpath(path)) for path in files)
        self.digests = {os.path.normcase(os.path.normpath(path)): digest for path, digest in (digests or {}).items()}
        self.root = os.path.normcase(os.path.normpath(root)) if root else None
        self.outputs = outputs or {}
        self.programs = programs or {}
        self.download_bytes = download_bytes
        self.inno = inno
        self.ran = []

    def exists(self, path):
        """A file the test describes, or one it wrote under its own scratch root - never the machine's own, which would
        answer for a compiler a case means to be missing wherever the machine has it."""
        normal = os.path.normcase(os.path.normpath(path))
        if normal in self.files:
            return True
        inside = self.root is not None and (normal == self.root or normal.startswith(self.root + os.sep))
        return inside and os.path.exists(path)

    def sha256(self, path):
        """The digest the test gives a file it describes, or the digest of one written under the scratch root; None for
        a file the host does not hold."""
        if not self.exists(path):
            return None
        normal = os.path.normcase(os.path.normpath(path))
        if normal in self.digests:
            return self.digests[normal]
        return bootstrap.sha256_of(path) if os.path.isfile(path) else None

    def which(self, name):
        return self.programs.get(name)

    def output(self, argv):
        program = os.path.basename(str(argv[0])).lower()
        for key, text in self.outputs.items():
            if program.startswith(key):
                return text
        return None

    def run(self, command):
        self.ran.append(command)
        return 0

    def download(self, url, destination):
        with open(destination, 'wb') as handle:
            handle.write(self.download_bytes)

    def visual_studio(self):
        return STUDIO if self.platform == 'windows' else None

    def inno_setup(self):
        return self.inno


def complete_windows_host(root, **changes):
    llvm = os.path.join(STUDIO, 'VC', 'Tools', 'Llvm', 'x64', 'bin')
    cmake = os.path.join(STUDIO, 'Common7', 'IDE', 'CommonExtensions', 'Microsoft', 'CMake')
    files = [os.path.join(llvm, name) for name in ('clang-cl.exe', 'lld-link.exe', 'llvm-lib.exe', 'clang-format.exe')]
    files += [os.path.join(cmake, 'CMake', 'bin', 'cmake.exe'), os.path.join(cmake, 'Ninja', 'ninja.exe'),
              os.path.join(root, 'vcpkg', 'scripts', 'buildsystems', 'vcpkg.cmake')]
    arguments = dict(files=files, root=root, outputs={'cmake': 'cmake version 4.3.1\n', 'ninja': '1.13.2\n',
                                           'clang-format': 'clang-format version 22.1.3\n'},
                     inno=('ISCC.exe', '6.7.1'))
    arguments.update(changes)
    return FakeHost('windows', **arguments)


def complete_linux_host(root, **changes):
    programs = {name: '/usr/bin/' + name for name in ('clang', 'clang++', 'clang-format-22', 'clang-tidy-22',
                                                       'doxygen', 'cmake', 'ninja')}
    appimagetool = os.path.join(root, 'installer', 'appimagetool-x86_64.AppImage')
    runtime = os.path.join(root, 'installer', 'appimage-runtime-x86_64')
    files = list(bootstrap.RAW_COMPILERS) + [os.path.join(root, 'vcpkg', 'scripts', 'buildsystems', 'vcpkg.cmake'),
                                             appimagetool, runtime]
    digests = {appimagetool: PINNED_APPIMAGETOOL, runtime: PINNED_APPIMAGE_RUNTIME}
    digests.update(changes.pop('digests', {}))
    arguments = dict(files=files, programs=programs, root=root, digests=digests,
                     outputs={'cmake': 'cmake version 4.5.1\n', 'ninja': '1.13.2\n',
                              'clang-format': 'Ubuntu clang-format version 22.1.0\n', 'doxygen': '1.14.0\n'})
    arguments.update(changes)
    return FakeHost('linux', **arguments)


class BootstrapCase(unittest.TestCase):
    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-bootstrap-test-')
        self.addCleanup(shutil.rmtree, self.root, True)
        self.versions = json.loads((REPO_ROOT / bootstrap.VERSIONS).read_text(encoding='utf-8'))
        # Versions no release has, so a command that carries one carries it because the file said so.
        self.versions['qt']['version'] = '9.8.7'
        self.versions['aqtinstall'] = '1.2.3'
        self.versions['python'].update(version='3.99.1', build='20990101')
        self.versions['pyside6'] = '9.8.7'
        self.versions['pip']['numpy'] = '7.7.7'
        self.write_versions(self.versions)
        os.makedirs(os.path.join(self.root, 'vcpkg', 'scripts'))
        pathlib.Path(self.root, 'vcpkg', 'scripts', 'vcpkg-tool-metadata.txt').write_text(
            'VCPKG_TOOL_RELEASE_TAG=2026-09-26\n', encoding='utf-8')

    def write_versions(self, versions):
        path = pathlib.Path(self.root, bootstrap.VERSIONS)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(versions), encoding='utf-8')

    def dry_run(self, host, *arguments):
        stream = io.StringIO()
        code = bootstrap.main(['--dry-run'] + list(arguments), host=host, repo_root=self.root, stream=stream)
        return code, stream.getvalue()


class WindowsStepTests(BootstrapCase):
    def test_every_default_step_runs_the_versions_the_file_names(self):
        code, output = self.dry_run(complete_windows_host(self.root))
        self.assertEqual(code, 0, output)
        self.assertEqual(re.findall(r'^== (\S+)', output, re.MULTILINE), ['vcpkg', 'raw', 'qt', 'python', 'tools'])
        self.assertIn('aqtinstall==1.2.3', output)
        self.assertIn('install-qt windows desktop 9.8.7 win64_msvc2022_64 -O %s' % os.path.join(self.root, 'Qt6'),
                      output)
        self.assertIn('cpython-3.99.1+20990101-x86_64-pc-windows-msvc-install_only.tar.gz', output)
        self.assertIn(self.versions['python']['sha256']['windows'], output)
        self.assertIn('numpy==7.7.7', output)
        self.assertIn('--only-binary=:all: PySide6==9.8.7 PySide6_Addons==9.8.7 PySide6_Essentials==9.8.7 '
                      'shiboken6==9.8.7', output)
        self.assertIn(os.path.join(self.root, 'python', 'python399.zip'), output)

    def test_the_pinned_set_is_installed_by_one_command_so_nothing_unpinned_is_resolved_first(self):
        output = self.dry_run(complete_windows_host(self.root), '--python')[1]
        installs = [line for line in output.splitlines() if ' -m pip install ' in line and 'PySide6==' not in line]
        self.assertEqual(len(installs), 1, installs)
        for name, version in self.versions['pip'].items():
            self.assertIn(' %s==%s' % (name, version), installs[0])

    def test_the_manifests_are_installed_each_for_its_triplet_into_its_own_tree(self):
        code, output = self.dry_run(complete_windows_host(self.root), '--vcpkg', '--raw')
        self.assertEqual(code, 0, output)
        self.assertIn('install --x-manifest-root=%s --x-install-root=%s --triplet=x64-windows'
                      % (self.root, os.path.join(self.root, 'vcpkg_installed')), output)
        raw = os.path.join(self.root, 'build', 'vcpkg', 'raw')
        self.assertIn('AN_RAW_CLANG_CL=%s' % os.path.join(STUDIO, 'VC', 'Tools', 'Llvm', 'x64', 'bin', 'clang-cl.exe'),
                      output)
        self.assertIn('--x-manifest-root=%s --x-install-root=%s --triplet=x64-windows-raw'
                      % (raw, os.path.join(raw, 'vcpkg_installed')), output)

    def test_the_opt_in_sdk_s_manifest_is_installed_for_its_own_triplet_into_its_own_tree(self):
        code, output = self.dry_run(complete_windows_host(self.root), '--opencl')
        self.assertEqual(code, 0, output)
        opencl = os.path.join(self.root, 'build', 'vcpkg', 'opencl')
        self.assertIn('--x-manifest-root=%s --x-install-root=%s --triplet=x64-windows-opencl'
                      % (opencl, os.path.join(opencl, 'vcpkg_installed')), output)

    def test_a_triplet_named_replaces_the_general_one(self):
        code, output = self.dry_run(complete_windows_host(self.root), '--vcpkg', '--triplet', 'x64-windows-release')
        self.assertEqual(code, 0, output)
        self.assertIn('--triplet=x64-windows-release', output)

    def test_the_tool_is_bootstrapped_only_when_it_is_not_the_release_the_checkout_names(self):
        tool = os.path.join(self.root, 'vcpkg', 'vcpkg.exe')
        host = complete_windows_host(self.root)
        host.files.add(os.path.normcase(os.path.normpath(tool)))
        host.outputs['vcpkg'] = 'vcpkg package management program version 2026-09-26-51bf87ca\n'
        self.assertNotIn('bootstrap-vcpkg.bat', self.dry_run(host, '--vcpkg')[1])
        host.outputs['vcpkg'] = 'vcpkg package management program version 2026-07-29-aaaaaaaa\n'
        self.assertIn('bootstrap-vcpkg.bat -disableMetrics', self.dry_run(host, '--vcpkg')[1])

    def test_the_opt_in_steps_are_run_only_when_named(self):
        output = self.dry_run(complete_windows_host(self.root))[1]
        self.assertNotIn('x64-windows-opencl', output)
        self.assertNotIn('tsan', output)

    def test_steps_of_the_other_platform_are_refused(self):
        code, output = self.dry_run(complete_windows_host(self.root), '--tsan-onetbb')
        self.assertEqual(code, 1)
        self.assertIn('ThreadSanitizer is a Linux build', output)
        code, output = self.dry_run(complete_windows_host(self.root), '--system')
        self.assertEqual(code, 1)

    def test_a_checkout_without_the_vcpkg_submodule_is_refused(self):
        host = complete_windows_host(self.root)
        host.files = {path for path in host.files if not path.endswith('vcpkg.cmake')}
        code, output = self.dry_run(host, '--vcpkg')
        self.assertEqual(code, 1)
        self.assertIn('git submodule update --init', output)

    def test_what_is_already_there_at_its_version_is_left_alone(self):
        host = complete_windows_host(self.root)
        package = os.path.join(self.root, 'Qt6', '9.8.7', 'msvc2022_64', 'lib', 'cmake', 'Qt6', 'Qt6Config.cmake')
        host.files.add(os.path.normcase(os.path.normpath(package)))
        target = pathlib.Path(self.root, 'python', 'python', 'tools_msvc')
        target.mkdir(parents=True)
        bootstrap_ = bootstrap.Bootstrap(self.root, self.versions, host)
        (target / bootstrap.STAMP).write_text(json.dumps(bootstrap_.python_stamp()), encoding='utf-8')
        output = self.dry_run(host, '--qt', '--python')[1]
        self.assertIn('== qt: already there, nothing to do', output)
        self.assertIn('== python: already there, nothing to do', output)


class LinuxStepTests(BootstrapCase):
    def test_every_default_step_runs_the_versions_the_file_names(self):
        code, output = self.dry_run(complete_linux_host(self.root))
        self.assertEqual(code, 0, output)
        self.assertEqual(re.findall(r'^== (\S+)', output, re.MULTILINE),
                         ['system', 'vcpkg', 'raw', 'qt', 'python', 'tools'])
        self.assertIn('sudo apt-get install -y build-essential', output)
        self.assertIn('--triplet=x64-linux-raw', output)
        self.assertIn('install-qt linux desktop 9.8.7 linux_gcc_64', output)
        self.assertIn('cpython-3.99.1+20990101-x86_64-unknown-linux-gnu-install_only.tar.gz', output)
        self.assertIn('CC=clang CXX=clang++ ', output)

    def test_the_raw_stack_needs_the_compiler_its_triplet_nominates(self):
        host = complete_linux_host(self.root, files=[os.path.join(self.root, 'vcpkg', 'scripts', 'buildsystems',
                                                                  'vcpkg.cmake')])
        code, output = self.dry_run(host, '--raw')
        self.assertEqual(code, 1)
        self.assertIn('/usr/bin/clang-21, the compiler the private RAW stack is built by, is not installed', output)

    def test_the_instrumented_onetbb_is_built_from_the_digest_of_the_installed_headers_version(self):
        headers = pathlib.Path(self.root, 'include', 'oneapi', 'tbb')
        headers.mkdir(parents=True)
        (headers / 'version.h').write_text('#define TBB_VERSION_MAJOR 2022\n#define TBB_VERSION_MINOR 3\n'
                                           '#define TBB_VERSION_PATCH 0\n', encoding='utf-8')
        steps = bootstrap.Bootstrap(self.root, self.versions, complete_linux_host(self.root)).tsan_onetbb(
            include_root=os.path.join(self.root, 'include'))
        text = '\n'.join(step.text() for step in steps)
        self.assertIn('v2022.3.0.tar.gz', text)
        self.assertIn(self.versions['onetbb-tsan']['sha256']['2022.3.0'], text)
        self.assertIn('-DTBB_SANITIZE=thread', text)
        (headers / 'version.h').write_text('#define TBB_VERSION_MAJOR 2030\n#define TBB_VERSION_MINOR 1\n'
                                           '#define TBB_VERSION_PATCH 0\n', encoding='utf-8')
        with self.assertRaisesRegex(bootstrap.Refused, 'pins no digest'):
            bootstrap.Bootstrap(self.root, self.versions, complete_linux_host(self.root)).tsan_onetbb(
                include_root=os.path.join(self.root, 'include'))

    def test_missing_formatters_doxygen_and_appimagetool_are_installed_at_their_pinned_versions(self):
        host = complete_linux_host(self.root, programs={'clang': '/usr/bin/clang', 'clang++': '/usr/bin/clang++'},
                                   files=list(bootstrap.RAW_COMPILERS))
        output = self.dry_run(host, '--tools')[1]
        self.assertIn('sudo apt-get install -y clang-format-22', output)
        self.assertIn('sudo apt-get install -y clang-tidy-22', output)
        self.assertIn('download Doxygen 1.14.0', output)
        self.assertIn('download appimagetool %s' % self.versions['appimagetool']['version'], output)
        self.assertIn(self.versions['appimagetool']['sha256'], output)

    def test_an_appimagetool_that_is_not_the_pinned_build_is_replaced_by_it(self):
        """A checkout keeps the appimagetool an earlier packager fetched where the pinned one belongs, so the tool is
        held to the pinned build by its digest, not by being there."""
        tool = os.path.join(self.root, 'installer', 'appimagetool-x86_64.AppImage')
        host = complete_linux_host(self.root, digests={tool: UNPINNED_APPIMAGETOOL})
        output = self.dry_run(host, '--tools')[1]
        self.assertIn('replace the appimagetool at %s, whose SHA-256 is %s' % (tool, UNPINNED_APPIMAGETOOL), output)
        self.assertIn('download appimagetool %s' % self.versions['appimagetool']['version'], output)
        self.assertIn('check its SHA-256 is %s, and keep it as %s' % (self.versions['appimagetool']['sha256'], tool),
                      output)
        self.assertNotIn('download appimagetool', self.dry_run(complete_linux_host(self.root), '--tools')[1])

    def test_the_appimage_runtime_is_held_to_its_pinned_release(self):
        """appimagetool writes a runtime at the head of every AppImage and, handed none, downloads the newest of the day
        and checks nothing; the packager hands it the pinned one, which the bootstrap keeps beside the tool."""
        runtime = os.path.join(self.root, 'installer', 'appimage-runtime-x86_64')
        pinned = self.versions['appimage-runtime']
        url = pinned['url'].format(version=pinned['version'])
        downloaded = 'download AppImage runtime %s from %s, check its SHA-256 is %s, and keep it as %s' % (
            pinned['version'], url, pinned['sha256'], runtime)
        host = complete_linux_host(self.root)
        host.files.discard(os.path.normcase(os.path.normpath(runtime)))
        self.assertIn(downloaded, self.dry_run(host, '--tools')[1])
        host = complete_linux_host(self.root, digests={runtime: UNPINNED_APPIMAGE_RUNTIME})
        output = self.dry_run(host, '--tools')[1]
        self.assertIn('replace the AppImage runtime at %s, whose SHA-256 is %s: %s'
                      % (runtime, UNPINNED_APPIMAGE_RUNTIME, downloaded), output)
        self.assertNotIn('download AppImage runtime', self.dry_run(complete_linux_host(self.root), '--tools')[1])


class DigestTests(BootstrapCase):
    def test_a_download_whose_digest_differs_is_refused_and_nothing_is_kept(self):
        host = complete_windows_host(self.root, download_bytes=b'not the release')
        stream = io.StringIO()
        code = bootstrap.main(['--python'], host=host, repo_root=self.root, stream=stream)
        self.assertEqual(code, 1)
        self.assertIn('refused:', stream.getvalue())
        self.assertIn('not the %s build/versions.json names' % self.versions['python']['sha256']['windows'],
                      stream.getvalue())
        self.assertFalse(os.path.exists(os.path.join(self.root, 'python', 'python', 'tools_msvc')))
        self.assertEqual(host.ran, [])

    def test_a_download_whose_digest_matches_is_kept(self):
        destination = os.path.join(self.root, 'file')
        host = complete_windows_host(self.root, download_bytes=b'the release')
        bootstrap.verified_download(host, 'https://example.invalid/file', destination,
                                    bootstrap.hashlib.sha256(b'the release').hexdigest())
        self.assertTrue(os.path.isfile(destination))

    def test_the_machine_reads_a_files_digest_and_none_for_a_missing_file(self):
        path = os.path.join(self.root, 'file')
        pathlib.Path(path).write_bytes(b'the release')
        machine = bootstrap.Host('linux')
        self.assertEqual(machine.sha256(path), bootstrap.hashlib.sha256(b'the release').hexdigest())
        self.assertIsNone(machine.sha256(os.path.join(self.root, 'missing')))


class ToolTests(BootstrapCase):
    def findings(self, host):
        return bootstrap.Bootstrap(self.root, self.versions, host).tool_findings()

    def test_a_complete_host_passes(self):
        self.assertEqual(self.findings(complete_windows_host(self.root))[0], [])
        self.assertEqual(self.findings(complete_linux_host(self.root))[0], [])

    def test_a_cmake_below_the_minimum_is_reported(self):
        host = complete_windows_host(self.root)
        host.outputs['cmake'] = 'cmake version 4.1.6\n'
        code, output = self.dry_run(host, '--tools')
        self.assertEqual(code, 0, output)
        problems = self.findings(host)[0]
        self.assertEqual(len(problems), 1, problems)
        self.assertIn('CMake 4.1.6', problems[0])
        self.assertIn('older than 4.2, the minimum the presets declare', problems[0])
        stream = io.StringIO()
        self.assertEqual(bootstrap.main(['--tools'], host=host, repo_root=self.root, stream=stream), 1)
        self.assertIn('older than 4.2', stream.getvalue())

    def test_the_cmake_ubuntu_26_04_packages_is_accepted(self):
        host = complete_linux_host(self.root)
        host.outputs['cmake'] = 'cmake version 4.2.3\n'
        problems, notes = self.findings(host)
        self.assertEqual(problems, [])
        self.assertIn('CMake 4.2.3', notes)

    def test_a_formatter_of_another_major_and_an_old_inno_setup_are_reported(self):
        host = complete_windows_host(self.root, inno=('ISCC.exe', '6.5.4'))
        host.outputs['clang-format'] = 'clang-format version 18.1.8\n'
        problems = self.findings(host)[0]
        self.assertTrue(any('clang-format 18 is installed and the formatter is pinned to 22' in p for p in problems))
        self.assertTrue(any('Inno Setup 6.5.4 is older than 6.6' in p for p in problems))

    def test_an_appimagetool_other_than_the_pinned_build_is_reported(self):
        tool = os.path.join(self.root, 'installer', 'appimagetool-x86_64.AppImage')
        problems = self.findings(complete_linux_host(self.root, digests={tool: UNPINNED_APPIMAGETOOL}))[0]
        self.assertEqual(len(problems), 1, problems)
        self.assertIn('%s is not appimagetool %s' % (tool, self.versions['appimagetool']['version']), problems[0])
        self.assertIn(UNPINNED_APPIMAGETOOL, problems[0])
        self.assertIn('--tools replaces it', problems[0])

    def test_an_appimage_runtime_other_than_the_pinned_one_is_reported(self):
        runtime = os.path.join(self.root, 'installer', 'appimage-runtime-x86_64')
        problems = self.findings(complete_linux_host(self.root, digests={runtime: UNPINNED_APPIMAGE_RUNTIME}))[0]
        self.assertEqual(len(problems), 1, problems)
        self.assertIn('%s is not AppImage runtime %s' % (runtime, self.versions['appimage-runtime']['version']),
                      problems[0])
        self.assertIn(UNPINNED_APPIMAGE_RUNTIME, problems[0])
        self.assertIn('--tools replaces it', problems[0])

    def test_a_missing_clang_cl_is_reported(self):
        host = complete_windows_host(self.root)
        host.files = {path for path in host.files if not path.endswith('clang-cl.exe')}
        self.assertTrue(any(p.startswith('clang-cl.exe is not installed') for p in self.findings(host)[0]))


class RepositoryVersionsTests(unittest.TestCase):
    """The repository's versions file names every version the steps read, and the definitions agree with it."""

    def setUp(self):
        self.versions = json.loads((REPO_ROOT / bootstrap.VERSIONS).read_text(encoding='utf-8'))

    def test_every_step_of_both_platforms_plans_from_it(self):
        for host in (complete_windows_host(str(REPO_ROOT)), complete_linux_host(str(REPO_ROOT))):
            bootstrap.Bootstrap(REPO_ROOT, self.versions, host).qt()
            for name in ('vcpkg', 'raw', 'python', 'tools'):
                getattr(bootstrap.Bootstrap(REPO_ROOT, copy.deepcopy(self.versions), host), name)()

    def test_the_cmake_minimum_is_the_one_the_definitions_and_the_presets_declare(self):
        minimum = self.versions['cmake']['minimum']
        presets = json.loads((REPO_ROOT / 'CMakePresets.json').read_text(encoding='utf-8'))['cmakeMinimumRequired']
        self.assertEqual('%d.%d' % (presets['major'], presets['minor']), minimum)
        self.assertRegex((REPO_ROOT / 'CMakeLists.txt').read_text(encoding='utf-8'),
                         r'cmake_minimum_required\(VERSION %s(\.\.\.[0-9.]+)?\)' % re.escape(minimum))


if __name__ == '__main__':
    unittest.main(verbosity=2)

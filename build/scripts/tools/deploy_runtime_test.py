# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for deploy_runtime.py, which puts beside a tree's binaries what they load at run time.

Run with:
    python build/scripts/tools/deploy_runtime_test.py

Each case writes a scratch tree - a few hand-made x64 images that import one another, a search directory, the files and
folders a manifest declares - and deploys a manifest of it into a scratch runnable directory.
"""

from __future__ import annotations

import json
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import deploy_runtime  # noqa: E402

TOOL = pathlib.Path(__file__).resolve().with_name('deploy_runtime.py')


def pe(imports=(), delay=()):
    """A minimal x64 image whose import table names `imports` and whose delay-load table names `delay`."""
    data = bytearray(4096)
    data[:2] = b'MZ'
    struct.pack_into('<I', data, 60, 128)
    data[128:132] = b'PE\0\0'
    struct.pack_into('<HH', data, 132, 0x8664, 1)
    struct.pack_into('<H', data, 148, 240)
    struct.pack_into('<H', data, 152, 0x20b)
    # One section, raw at 512, mapped at 4096.
    struct.pack_into('<IIII', data, 400, 3584, 4096, 3584, 512)
    imports_size = 20 * (len(imports) + 1)
    delay_size = 32 * (len(delay) + 1)
    if imports:
        struct.pack_into('<II', data, 272, 4096, imports_size)
    if delay:
        struct.pack_into('<II', data, 368, 4096 + imports_size, delay_size)
    cursor = 512 + imports_size + delay_size

    def name_at(text):
        nonlocal cursor
        encoded = text.encode('ascii') + b'\0'
        data[cursor:cursor + len(encoded)] = encoded
        rva = cursor - 512 + 4096
        cursor += len(encoded)
        return rva

    for index, name in enumerate(imports):
        struct.pack_into('<I', data, 512 + 20 * index + 12, name_at(name))
    for index, name in enumerate(delay):
        struct.pack_into('<I', data, 512 + imports_size + 32 * index + 4, name_at(name))
    return bytes(data)


def _files(root):
    return sorted(str(path.relative_to(root)).replace('\\', '/') for path in root.rglob('*') if path.is_file())


class DeployCase(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp(prefix='an-deploy-runtime-'))
        self.addCleanup(shutil.rmtree, self.root, True)
        self.search = self.root / 'vcpkg' / 'bin'
        self.search.mkdir(parents=True)
        self.destination = self.root / 'bin' / 'release'
        self.destination.mkdir(parents=True)
        (self.search / 'a.dll').write_bytes(pe(['b.dll', 'kernel32.dll']))
        (self.search / 'b.dll').write_bytes(pe(['kernel32.dll']))
        (self.search / 'unused.dll').write_bytes(pe(['kernel32.dll']))
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'Lib.dll', 'KERNEL32.dll']))
        (self.destination / 'Lib.dll').write_bytes(pe(['kernel32.dll']))
        tools = self.root / 'tools'
        tools.mkdir()
        (tools / 'handler.exe').write_bytes(pe(['kernel32.dll']))
        (tools / 'stdlib.zip').write_bytes(b'zip')
        library = self.root / 'python' / 'DLLs'
        (library / 'nested').mkdir(parents=True)
        (library / 'one.pyd').write_bytes(b'pyd')
        (library / 'nested' / 'two.txt').write_bytes(b'two')
        self.manifest = {
            'format': 1,
            'system': 'windows',
            'configuration': 'release',
            'destination': str(self.destination),
            'binaries': [str(self.destination / 'App.exe'), str(self.destination / 'Lib.dll')],
            'files': [{'source': str(tools / 'handler.exe'), 'destination': 'handler.exe'},
                      {'source': str(tools / 'stdlib.zip'), 'destination': 'stdlib.zip'}],
            'trees': [{'source': str(library), 'destination': 'PythonLib/DLLs'}],
            'search': [str(self.search)],
            'raw': None,
        }

    def deploy(self, manifest=None, raw=None):
        return deploy_runtime.deploy(manifest or self.manifest, system_library=lambda name: name == 'kernel32.dll',
                                     raw_deployer=raw)


class ManifestTests(DeployCase):
    def test_a_manifest_deploys_exactly_its_files(self):
        self.deploy()
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll', 'PythonLib/DLLs/nested/two.txt',
                                                    'PythonLib/DLLs/one.pyd', 'a.dll', 'b.dll', 'handler.exe',
                                                    'stdlib.zip'])

    def test_a_declared_library_is_deployed_by_its_name_once(self):
        self.manifest['libraries'] = [str(self.search / 'unused.dll'), str(self.search / 'unused.dll'), '']
        result = self.deploy()
        self.assertIn('unused.dll', _files(self.destination))
        self.assertEqual(sum(1 for path in result.copied if path.endswith('unused.dll')), 1)

    def test_a_declared_library_the_tree_built_is_not_copied(self):
        self.manifest['libraries'] = [str(self.destination / 'Lib.dll')]
        result = self.deploy()
        self.assertFalse(any(path.endswith('Lib.dll') for path in result.copied))
        self.assertNotIn(str(self.destination / 'Lib.dll'), [str(source) for source, _ in result.planned])

    def test_a_missing_declared_library_fails_the_step(self):
        self.manifest['libraries'] = [str(self.search / 'gone.dll')]
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('gone.dll', str(raised.exception))

    def test_a_missing_source_fails_the_step_and_copies_nothing(self):
        self.manifest['files'].append({'source': str(self.root / 'tools' / 'gone.dll'), 'destination': 'gone.dll'})
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('gone.dll', str(raised.exception))
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll'])

    def test_a_missing_folder_fails_the_step(self):
        self.manifest['trees'][0]['source'] = str(self.root / 'python' / 'Gone')
        with self.assertRaises(deploy_runtime.DeployError):
            self.deploy()
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll'])

    def test_a_binary_that_was_not_built_fails_the_step(self):
        self.manifest['binaries'].append(str(self.destination / 'Missing.exe'))
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('Missing.exe', str(raised.exception))

    def test_a_second_run_copies_only_what_changed(self):
        self.deploy()
        self.assertEqual(self.deploy().copied, [])
        (self.search / 'b.dll').write_bytes(pe(['kernel32.dll']) + b'a newer build')
        self.assertEqual([pathlib.Path(path).name for path in self.deploy().copied], ['b.dll'])

    def test_an_owned_folder_is_mirrored(self):
        self.manifest['owned'] = ['PythonLib']
        self.deploy()
        (self.root / 'python' / 'DLLs' / 'nested' / 'two.txt').unlink()
        result = self.deploy()
        self.assertNotIn('PythonLib/DLLs/nested/two.txt', _files(self.destination))
        self.assertEqual(len(result.removed), 1)

    def test_a_folder_no_deployment_owns_is_never_swept(self):
        """Two deployments write one runnable tree - the engine loop's and the whole tree's - and a folder one of them
        copies into may hold what the other put there; only the deployment that owns a folder replaces it whole."""
        self.deploy()
        (self.root / 'python' / 'DLLs' / 'nested' / 'two.txt').unlink()
        (self.destination / 'PythonLib' / 'DLLs' / 'theirs.txt').write_bytes(b'another deployment\'s')
        result = self.deploy()
        self.assertIn('PythonLib/DLLs/nested/two.txt', _files(self.destination))
        self.assertIn('PythonLib/DLLs/theirs.txt', _files(self.destination))
        self.assertEqual(result.removed, [])

    def test_an_owned_folder_is_replaced_whole(self):
        """The bundled extensions: a package the checkout no longer holds goes, and a placeholder is never deployed."""
        source = self.root / 'extensions'
        for package in ('echo', 'preview'):
            (source / package).mkdir(parents=True)
            (source / package / 'extension.json').write_bytes(b'{}')
        (source / '.gitkeep').write_bytes(b'')
        stale = self.destination / 'extensions' / 'stale_package'
        stale.mkdir(parents=True)
        (stale / 'extension.json').write_bytes(b'{}')
        self.manifest['trees'].append({'source': str(source), 'destination': 'extensions'})
        self.manifest['owned'] = ['extensions']
        self.deploy()
        self.assertEqual([path for path in _files(self.destination) if path.startswith('extensions/')],
                         ['extensions/echo/extension.json', 'extensions/preview/extension.json'])
        self.assertFalse(stale.exists())

    def test_trees_into_one_owned_folder_are_merged_the_later_one_winning(self):
        """The bundled runtime's packages and the extension SDK go into one site-packages folder, the SDK copied last."""
        packages, sdk = self.root / 'site-packages', self.root / 'modules'
        (packages / 'PySide6').mkdir(parents=True)
        (packages / 'PySide6' / '__init__.py').write_bytes(b'pyside')
        (packages / 'shared.py').write_bytes(b'the runtime\'s')
        (sdk / 'afternight').mkdir(parents=True)
        (sdk / 'afternight' / '__init__.py').write_bytes(b'sdk')
        (sdk / 'shared.py').write_bytes(b'the sdk\'s')
        self.manifest['trees'] += [{'source': str(packages), 'destination': 'PythonLib/Lib/site-packages'},
                                   {'source': str(sdk), 'destination': 'PythonLib/Lib/site-packages'}]
        self.manifest['owned'] = ['PythonLib']
        self.deploy()
        site = self.destination / 'PythonLib' / 'Lib' / 'site-packages'
        self.assertEqual(sorted(str(path.relative_to(site)).replace('\\', '/') for path in site.rglob('*')
                                if path.is_file()), ['PySide6/__init__.py', 'afternight/__init__.py', 'shared.py'])
        self.assertEqual((site / 'shared.py').read_bytes(), b'the sdk\'s')
        self.assertEqual(self.deploy().removed, [])

    def test_an_owned_folder_keeps_the_binaries_of_the_tree(self):
        """On Linux the docking framework is built into lib/, which the deployment owns."""
        library = self.destination / 'lib'
        library.mkdir()
        (library / 'libdocking.so.4').write_bytes(b'built')
        (library / 'libdocking.so.4.debug').write_bytes(b'its symbols')
        (library / 'left.so').write_bytes(b'from an earlier deployment')
        self.manifest['system'] = 'linux'
        self.manifest['binaries'].append(str(library / 'libdocking.so.4'))
        self.manifest['owned'] = ['lib']
        result = self.deploy()
        self.assertEqual(sorted(path.name for path in library.iterdir()), ['libdocking.so.4', 'libdocking.so.4.debug'])
        self.assertEqual([pathlib.Path(path).name for path in result.removed], ['left.so'])

    def test_an_empty_folder_is_made(self):
        self.manifest['folders'] = ['accessiblebridge']
        self.deploy()
        self.assertTrue((self.destination / 'accessiblebridge').is_dir())

    def test_a_required_source_that_is_missing_fails_the_step_and_copies_nothing(self):
        """The bundled runtime the application provisions extension environments from must hold its Qt binding."""
        self.manifest['required'] = [str(self.root / 'python' / 'site-packages' / 'PySide6')]
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('PySide6', str(raised.exception))
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll'])

    def test_a_copy_that_fails_fails_the_step(self):
        """Every copy is checked: a file that cannot be written - here a folder stands where it goes - stops the
        deployment with its name, rather than the first program that loads it."""
        (self.destination / 'handler.exe').mkdir()
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('handler.exe', str(raised.exception))

    @unittest.skipIf(os.name == 'nt', 'a file mode is a POSIX file system\'s')
    def test_a_program_is_deployed_executable_on_linux(self):
        """A program a binary starts - Crashpad's handler - may be installed without its execute bit."""
        self.manifest['system'] = 'linux'
        handler = self.root / 'tools' / 'handler.exe'
        handler.chmod(0o644)
        self.manifest['files'][0]['program'] = True
        self.deploy()
        self.assertEqual((self.destination / 'handler.exe').stat().st_mode & 0o777, 0o755)
        self.assertEqual((self.destination / 'stdlib.zip').stat().st_mode & 0o111, 0)

    @unittest.skipIf(os.name == 'nt', 'a file mode is a POSIX file system\'s')
    def test_a_program_copied_without_its_execute_bit_is_made_executable(self):
        """A copy left by an earlier deployment has the source's size and time, and is still not runnable."""
        self.manifest['system'] = 'linux'
        handler = self.root / 'tools' / 'handler.exe'
        handler.chmod(0o644)
        self.deploy()
        self.manifest['files'][0]['program'] = True
        self.deploy()
        self.assertEqual((self.destination / 'handler.exe').stat().st_mode & 0o777, 0o755)


class ImportTests(DeployCase):
    def test_an_import_no_source_holds_fails_the_step_and_copies_nothing(self):
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'nowhere.dll']))
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('nowhere.dll', str(raised.exception))
        self.assertIn('App.exe', str(raised.exception))
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll'])

    def test_an_import_of_an_import_is_deployed(self):
        self.deploy()
        self.assertTrue((self.destination / 'b.dll').is_file())

    def test_a_library_the_tree_builds_without_a_record_holds_its_imports_and_needs_its_own(self):
        """A third-party project built in the tree - the docking framework - writes its library where the tree's own
        go, and only a linked library's run-time list names it: it is a binary of the tree, held where it is."""
        (self.destination / 'Docking.dll').write_bytes(pe(['b.dll', 'kernel32.dll']))
        (self.destination / 'App.exe').write_bytes(pe(['Docking.dll', 'Lib.dll', 'kernel32.dll']))
        self.manifest['libraries'] = [str(self.destination / 'Docking.dll')]
        self.deploy()
        self.assertEqual(_files(self.destination), ['App.exe', 'Docking.dll', 'Lib.dll',
                                                    'PythonLib/DLLs/nested/two.txt', 'PythonLib/DLLs/one.pyd',
                                                    'b.dll', 'handler.exe', 'stdlib.zip'])

    def test_a_library_of_the_tree_that_was_not_built_fails_the_step(self):
        self.manifest['libraries'] = [str(self.destination / 'Docking.dll')]
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('Docking.dll', str(raised.exception))

    def test_a_library_loaded_on_demand_may_be_absent(self):
        (self.destination / 'Lib.dll').write_bytes(pe(['kernel32.dll'], delay=['OnDemand.dll']))
        self.deploy()
        self.assertNotIn('OnDemand.dll', _files(self.destination))

    def test_a_library_loaded_on_demand_is_deployed_when_a_search_directory_holds_it(self):
        (self.destination / 'Lib.dll').write_bytes(pe(['kernel32.dll'], delay=['unused.dll']))
        self.deploy()
        self.assertIn('unused.dll', _files(self.destination))

    def test_the_visual_cpp_runtime_is_never_taken_from_a_search_directory(self):
        (self.search / 'vcruntime140.dll').write_bytes(pe(['kernel32.dll']))
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'vcruntime140.dll']))
        deploy_runtime.deploy(self.manifest, raw_deployer=None,
                              system_library=lambda name: name in ('kernel32.dll', 'vcruntime140.dll'))
        self.assertNotIn('vcruntime140.dll', _files(self.destination))

    def test_the_raw_runtime_is_deployed_first_and_satisfies_imports(self):
        calls = []

        def raw(configuration, destination, trees):
            calls.append((configuration, pathlib.Path(destination), trees))
            library = pathlib.Path(destination) / 'private_raw.dll'
            library.write_bytes(pe(['kernel32.dll']))
            return [library]

        self.manifest['raw'] = {'triplet': 'x64-windows', 'private': 'raw/x64-windows-raw', 'general': 'x64-windows'}
        (self.destination / 'Lib.dll').write_bytes(pe(['private_raw.dll']))
        self.deploy(raw=raw)
        self.assertEqual(calls, [('release', self.destination, self.manifest['raw'])])

    def test_an_import_a_run_provides_is_neither_deployed_nor_refused(self):
        """An instrumented tree's binaries import the sanitizer's runtime, which the campaign runner puts on their path
        from the toolset that built them: the deployment leaves it to the run, even where a search folder holds it."""
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'clang_rt.asan_dynamic-x86_64.dll']))
        (self.search / 'clang_rt.asan_dynamic-x86_64.dll').write_bytes(pe(['kernel32.dll']))
        self.manifest['provided'] = ['clang_rt.asan_dynamic-x86_64.dll']
        self.deploy()
        self.assertNotIn('clang_rt.asan_dynamic-x86_64.dll', _files(self.destination))
        (self.search / 'clang_rt.asan_dynamic-x86_64.dll').unlink()
        self.deploy()
        del self.manifest['provided']
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy()
        self.assertIn('clang_rt.asan_dynamic-x86_64.dll', str(raised.exception))

    def test_imports_are_not_walked_on_linux(self):
        self.manifest['system'] = 'linux'
        (self.destination / 'App.exe').write_bytes(b'\x7fELF not a windows image')
        self.deploy()
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll', 'PythonLib/DLLs/nested/two.txt',
                                                    'PythonLib/DLLs/one.pyd', 'handler.exe', 'stdlib.zip'])


class QtTests(DeployCase):
    """On Windows Qt is deployed by its own tool, windeployqt, over the binaries that import it."""

    def setUp(self):
        super().setUp()
        self.qt = self.root / 'Qt' / 'bin'
        self.qt.mkdir(parents=True)
        for name in ('Qt6Core.dll', 'Qt6Concurrent.dll'):
            (self.qt / name).write_bytes(pe(['kernel32.dll']))
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'Lib.dll', 'Qt6Core.dll']))
        self.manifest['qt'] = {'deploy': str(self.qt / 'windeployqt.exe'), 'libraries': str(self.qt),
                               'plugins': ['qminimal', 'qoffscreen']}
        self.runs = []

    def windeployqt(self, writes=('Qt6Core.dll',), code=0):
        def run(command):
            self.runs.append(command)
            for name in writes:
                (self.destination / name).write_bytes((self.qt / name).read_bytes())
            return code, 'windeployqt said this'
        return run

    def deploy(self, manifest=None, raw=None, run_qt=None):
        return deploy_runtime.deploy(manifest or self.manifest, system_library=lambda name: name == 'kernel32.dll',
                                     raw_deployer=raw, run_qt=run_qt or self.windeployqt())

    def test_windeployqt_runs_once_over_the_binaries_that_import_qt(self):
        (self.destination / 'Tool.exe').write_bytes(pe(['Qt6Core.dll']))
        self.manifest['binaries'].append(str(self.destination / 'Tool.exe'))
        self.deploy()
        self.assertEqual(len(self.runs), 1)
        command = self.runs[0]
        self.assertEqual(command[0], str(self.qt / 'windeployqt.exe'))
        self.assertIn('--no-translations', command)
        self.assertEqual(command[command.index('--include-plugins') + 1], 'qminimal,qoffscreen')
        self.assertEqual([pathlib.Path(argument).name for argument in command if argument.endswith(('.exe', '.dll'))
                          and argument != command[0]], ['App.exe', 'Tool.exe'])
        self.assertIn('Qt6Core.dll', _files(self.destination))

    def test_a_qt_library_a_target_declares_is_left_to_windeployqt(self):
        """Qt's package declares every module a target links - Qt Concurrent among them, whose functions are all in its
        headers - and windeployqt deploys what the binaries import."""
        self.manifest['libraries'] = [str(self.qt / 'Qt6Concurrent.dll'), str(self.qt / 'Qt6Core.dll')]
        result = self.deploy()
        self.assertNotIn('Qt6Concurrent.dll', _files(self.destination))
        self.assertFalse(any(str(source).startswith(str(self.qt)) for source, _target in result.planned))

    def test_without_a_binary_that_imports_qt_windeployqt_does_not_run(self):
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'Lib.dll']))
        self.deploy()
        self.assertEqual(self.runs, [])

    def test_a_windeployqt_failure_fails_the_step(self):
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy(run_qt=self.windeployqt(writes=(), code=1))
        self.assertIn('windeployqt said this', str(raised.exception))

    def test_a_qt_library_windeployqt_did_not_deploy_fails_the_step(self):
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy(run_qt=self.windeployqt(writes=()))
        self.assertIn('Qt6Core.dll', str(raised.exception))


class LinuxTests(DeployCase):
    """The Linux half: the library closure into lib/, the launcher, and the guard against a running tree."""

    def setUp(self):
        super().setUp()
        self.manifest['system'] = 'linux'
        self.system = self.root / 'usr' / 'lib'
        self.system.mkdir(parents=True)
        self.qt = self.root / 'Qt' / 'lib'
        self.qt.mkdir(parents=True)
        for folder, name in ((self.system, 'libfftw3f.so.3'), (self.system, 'libX11.so.6'),
                             (self.system, 'libQt6Core.so.6'), (self.qt, 'libQt6Core.so.6'), (self.qt, 'libQt6Xcb.so.6'),
                             (self.system, 'libc.so.6'), (self.system, 'libxcb.so.1')):
            (folder / name).write_bytes(('%s of %s' % (name, folder.parent.name)).encode())
        self.plugins = self.root / 'Qt' / 'plugins' / 'platforms'
        self.plugins.mkdir(parents=True)
        (self.plugins / 'libqxcb.so').write_bytes(b'plugin')
        (self.destination / 'lib').mkdir()
        (self.destination / 'lib' / 'libdocking.so.4').write_bytes(b'built')
        self.manifest['binaries'].append(str(self.destination / 'lib' / 'libdocking.so.4'))
        self.manifest['trees'].append({'source': str(self.plugins), 'destination': 'plugins/platforms'})
        self.manifest['files'].append({'source': str(self.qt / 'libQt6Xcb.so.6'), 'destination': 'lib/libQt6Xcb.so.6'})
        self.manifest['closure'] = {'roots': [str(self.destination / 'App.exe')], 'copies': [],
                                    'into': 'lib', 'plugins': 'plugins', 'qt': str(self.qt)}
        self.needs = {
            'App.exe': ['libc.so.6', 'libfftw3f.so.3', 'libQt6Core.so.6', 'Lib.dll', 'libdocking.so.4'],
            'libqxcb.so': ['libxcb.so.1', 'libQt6Core.so.6'],
            'libQt6Xcb.so.6': ['libX11.so.6'],
        }
        self.asked = []

    def needed(self, path, library_path):
        """What `ldd` resolves for one file: the build's Qt first on the library path, then the run path's folders."""
        self.asked.append((pathlib.Path(path).name, library_path))
        resolved = []
        for name in self.needs.get(pathlib.Path(path).name, []):
            for folder in (self.qt, self.destination, self.destination / 'lib', self.system):
                if (folder / name).is_file():
                    resolved.append(str(folder / name))
                    break
        return resolved

    def deploy(self, manifest=None, raw=None, processes=()):
        return deploy_runtime.deploy(manifest or self.manifest, system_library=lambda name: False, raw_deployer=raw,
                                     needed=self.needed, processes=lambda: list(processes))

    def test_the_closure_goes_into_lib_with_the_builds_qt_and_without_the_c_runtime(self):
        self.deploy()
        library = sorted(path.name for path in (self.destination / 'lib').iterdir())
        self.assertEqual(library, ['Lib.dll', 'libQt6Core.so.6', 'libQt6Xcb.so.6', 'libX11.so.6', 'libdocking.so.4',
                                   'libfftw3f.so.3', 'libxcb.so.1'])
        self.assertEqual((self.destination / 'lib' / 'libQt6Core.so.6').read_bytes(), b'libQt6Core.so.6 of Qt')
        self.assertEqual((self.destination / 'lib' / 'libdocking.so.4').read_bytes(), b'built')
        self.assertTrue(all(library_path == str(self.qt) for _name, library_path in self.asked))

    def test_the_closure_reads_the_plugins_and_what_lib_holds(self):
        """A plugin's needs, and those of a library deployed into lib/ by name, are deployed beside them."""
        self.deploy()
        asked = {name for name, _library_path in self.asked}
        self.assertTrue({'App.exe', 'libqxcb.so', 'libQt6Xcb.so.6'} <= asked)
        self.assertIn('libxcb.so.1', os.listdir(self.destination / 'lib'))
        self.assertIn('libX11.so.6', os.listdir(self.destination / 'lib'))

    def test_a_binary_the_closure_names_is_copied_into_lib_too(self):
        self.manifest['closure']['copies'] = [str(self.destination / 'Lib.dll')]
        self.needs['App.exe'].remove('Lib.dll')
        self.deploy()
        self.assertIn('Lib.dll', os.listdir(self.destination / 'lib'))

    def test_without_a_closure_no_library_is_read(self):
        del self.manifest['closure']
        self.deploy()
        self.assertEqual(self.asked, [])

    def test_the_launcher_is_written_from_its_template_for_the_configurations_program(self):
        template = self.root / 'run.sh.in'
        template.write_bytes(b'#!/bin/bash\nexec "${SCRIPT_DIR}/@AFTERNIGHT_PROGRAM@" "$@"\n')
        self.manifest['configuration'] = 'debug'
        self.manifest['launcher'] = {'template': str(template), 'destination': 'run_AfterNight_d.sh',
                                     'program': 'AfterNight_d'}
        self.deploy()
        launcher = self.destination / 'run_AfterNight_d.sh'
        self.assertEqual(launcher.read_bytes(), b'#!/bin/bash\nexec "${SCRIPT_DIR}/AfterNight_d" "$@"\n')
        if os.name != 'nt':
            self.assertEqual(launcher.stat().st_mode & 0o111, 0o111)
        self.assertEqual(self.deploy().copied, [])

    def test_the_repository_launcher_starts_the_program_it_is_written_for(self):
        """The application's launcher, from its template in cmake/templates: a Linux script that ends by starting the
        configuration's program beside it."""
        template = TOOL.parents[3] / 'cmake' / 'templates' / 'run_AfterNight.sh.in'
        self.manifest['launcher'] = {'template': str(template), 'destination': 'run_AfterNight_d.sh',
                                     'program': 'AfterNight_d'}
        self.deploy()
        text = (self.destination / 'run_AfterNight_d.sh').read_bytes()
        self.assertTrue(text.startswith(b'#!/bin/bash\n'))
        self.assertNotIn(b'\r', text)
        self.assertNotIn(b'@AFTERNIGHT_PROGRAM@', text)
        self.assertTrue(text.endswith(b'exec "${SCRIPT_DIR}/AfterNight_d" "$@"\n'))

    def test_the_guard_refuses_while_a_process_of_the_tree_runs(self):
        running = [(4242, str(self.destination / 'App.exe')), (77, '/usr/bin/AfterNight')]
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy(processes=running)
        self.assertIn('4242', str(raised.exception))
        self.assertNotIn('77', str(raised.exception))
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll', 'lib/libdocking.so.4'])

    def test_the_guard_refuses_while_a_deleted_executable_of_the_tree_runs(self):
        with self.assertRaises(deploy_runtime.DeployError) as raised:
            self.deploy(processes=[(4243, str(self.destination / 'App.exe') + ' (deleted)')])
        self.assertIn('4243', str(raised.exception))

    def test_a_process_outside_the_tree_does_not_stop_the_deployment(self):
        self.deploy(processes=[(77, str(self.root / 'elsewhere' / 'App.exe'))])
        self.assertIn('lib/libfftw3f.so.3', _files(self.destination))

    def test_the_guard_does_not_run_on_windows(self):
        self.manifest['system'] = 'windows'
        del self.manifest['closure']
        (self.destination / 'App.exe').write_bytes(pe(['a.dll', 'Lib.dll']))
        deploy_runtime.deploy(self.manifest, system_library=lambda name: name == 'kernel32.dll',
                              processes=lambda: [(4242, str(self.destination / 'App.exe'))])

    @unittest.skipIf(os.name == 'nt', 'a symbolic link is a POSIX file system\'s here')
    def test_a_link_in_a_tree_is_deployed_as_a_link(self):
        """The bundled runtime names its library by its link names, which stay links rather than copies of it."""
        (self.plugins / 'libqalias.so').symlink_to('libqxcb.so')
        self.deploy()
        deployed = self.destination / 'plugins' / 'platforms' / 'libqalias.so'
        self.assertTrue(deployed.is_symlink())
        self.assertEqual(os.readlink(deployed), 'libqxcb.so')


class CommandLineTests(DeployCase):
    def run_tool(self):
        # The tool reads the host's own system libraries, so a Windows manifest is deployed only on Windows.
        self.manifest['system'] = 'windows' if sys.platform == 'win32' else 'linux'
        manifest = self.root / 'runtime.json'
        manifest.write_text(json.dumps(self.manifest), encoding='utf-8')
        return subprocess.run([sys.executable, str(TOOL), '--manifest', str(manifest)], capture_output=True,
                              text=True, check=False)

    def test_a_manifest_is_deployed_from_the_command_line(self):
        # Every import here is held by the scratch tree or is the system's own. Only Windows walks the imports, so the
        # library an import of an import names is deployed there alone.
        result = self.run_tool()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertTrue((self.destination / 'handler.exe').is_file())
        self.assertEqual((self.destination / 'b.dll').is_file(), sys.platform == 'win32')

    def test_a_failure_exits_one_and_says_why(self):
        self.manifest['files'][0]['source'] = str(self.root / 'tools' / 'gone.exe')
        result = self.run_tool()
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('gone.exe', result.stdout + result.stderr)

    def test_a_manifest_of_another_format_is_refused(self):
        self.manifest['format'] = 2
        result = self.run_tool()
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()

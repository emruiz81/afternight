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

    def test_a_folder_is_mirrored(self):
        self.deploy()
        (self.root / 'python' / 'DLLs' / 'nested' / 'two.txt').unlink()
        result = self.deploy()
        self.assertNotIn('PythonLib/DLLs/nested/two.txt', _files(self.destination))
        self.assertEqual(len(result.removed), 1)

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

        def raw(configuration, destination, triplet):
            calls.append((configuration, pathlib.Path(destination), triplet))
            library = pathlib.Path(destination) / 'private_raw.dll'
            library.write_bytes(pe(['kernel32.dll']))
            return [library]

        self.manifest['raw'] = {'triplet': 'x64-windows'}
        (self.destination / 'Lib.dll').write_bytes(pe(['private_raw.dll']))
        self.deploy(raw=raw)
        self.assertEqual(calls, [('release', self.destination, 'x64-windows')])

    def test_imports_are_not_walked_on_linux(self):
        self.manifest['system'] = 'linux'
        (self.destination / 'App.exe').write_bytes(b'\x7fELF not a windows image')
        self.deploy()
        self.assertEqual(_files(self.destination), ['App.exe', 'Lib.dll', 'PythonLib/DLLs/nested/two.txt',
                                                    'PythonLib/DLLs/one.pyd', 'handler.exe', 'stdlib.zip'])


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

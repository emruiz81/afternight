# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""The Linux deployment guard of deploy_runtime.py, against real processes: a process blocks the deployment of a
runnable tree when its executable is in the tree, deleted or not, and never because an argument names the tree."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
import uuid

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import deploy_runtime  # noqa: E402


@unittest.skipUnless(sys.platform.startswith('linux') and os.path.isdir('/proc'), 'Linux /proc required')
class LinuxDeployGuardTests(unittest.TestCase):
    def setUp(self):
        self.tree = Path(tempfile.mkdtemp(prefix='an-deploy-guard-'))
        self.addCleanup(shutil.rmtree, self.tree, True)

    def guard(self):
        deploy_runtime.refuse_while_the_tree_runs(self.tree, deploy_runtime.linux_processes)

    def test_an_argument_that_names_the_tree_does_not_block_deployment(self):
        """A compiler's include and output paths name the tree; only an executable there is a process of it."""
        process = subprocess.Popen([sys.executable, '-c', 'import time; print("ready", flush=True); time.sleep(60)',
                                    '-I' + str(self.tree / ('AfterNightGuard' + uuid.uuid4().hex))],
                                   stdout=subprocess.PIPE, text=True)
        try:
            self.assertEqual(process.stdout.readline().strip(), 'ready')
            self.guard()
        finally:
            process.terminate(); process.wait(timeout=5); process.stdout.close()

    def test_a_running_executable_of_the_tree_blocks_deployment(self):
        executable = self.tree / ('AfterNightGuard' + uuid.uuid4().hex)
        shutil.copy2(sys.executable, executable)
        # A copied interpreter looks for its library beside itself; an embedded one, like the project's own, finds
        # none there and exits before the guard can see it.
        environment = dict(os.environ, PYTHONHOME='%s:%s' % (sys.base_prefix, sys.base_exec_prefix))
        process = subprocess.Popen([str(executable), '-c', 'import time; time.sleep(60)'], env=environment)
        try:
            for _ in range(100):
                if Path(f'/proc/{process.pid}/exe').resolve() == executable:
                    break
                time.sleep(.01)
            else:
                self.fail('Test process did not start its executable')
            with self.assertRaises(deploy_runtime.DeployError) as raised:
                self.guard()
            self.assertIn(str(process.pid), str(raised.exception))
            # An unlinked executable is still running and must continue to block deployment.
            executable.unlink()
            with self.assertRaises(deploy_runtime.DeployError) as raised:
                self.guard()
            self.assertIn(str(process.pid), str(raised.exception))
        finally:
            process.terminate(); process.wait(timeout=5)


if __name__ == '__main__':
    unittest.main()

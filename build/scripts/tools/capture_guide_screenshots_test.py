# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for the way capture_guide_screenshots.ps1 takes a window's picture.

Run with any Python on Windows, in a session with a desktop:
    python build/scripts/tools/capture_guide_screenshots_test.py

The script's C# source is compiled as the script compiles it, by Windows PowerShell 5.1, and takes the picture of a
small window the test paints, outside the screen: no AfterNight is started. Elsewhere the module is skipped, since the
script runs on Windows alone.
"""

from __future__ import annotations

import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

TOOL = pathlib.Path(__file__).resolve().parent / 'capture_guide_screenshots.ps1'
POWERSHELL = shutil.which('powershell.exe') if sys.platform == 'win32' else None

# A window whose client area holds one square of CELL pixels for each of the 4096 colors from (0, 0, 0) to (15, 15, 15),
# COLUMNS to a row. What it prints is a line for each color that did not come back, and then how many it read.
DRIVER = r"""
param([string]$Tool)
$ErrorActionPreference = 'Stop'
foreach ($name in 'UIAutomationClient', 'UIAutomationTypes', 'System.Drawing', 'System.Windows.Forms') {
    Add-Type -AssemblyName $name
}
$text = [System.IO.File]::ReadAllText($Tool)
$from = $text.IndexOf('$source = @' + "'") + 12
$source = $text.Substring($from, $text.IndexOf("`n'@", $from) - $from)
Add-Type -TypeDefinition $source -ReferencedAssemblies UIAutomationClient, UIAutomationTypes, WindowsBase, System.Drawing -Language CSharp
Add-Type -ReferencedAssemblies System.Drawing, System.Windows.Forms -TypeDefinition @'
using System.Drawing;
using System.Windows.Forms;
public sealed class DarkColors : Form
{
    public const int Cell = 4, Columns = 128;
    public DarkColors()
    {
        FormBorderStyle = FormBorderStyle.None;
        AutoScaleMode = AutoScaleMode.None;
        ShowInTaskbar = false;
        StartPosition = FormStartPosition.Manual;
        Location = new Point(-3000, -3000);
        ClientSize = new Size(Columns * Cell, 4096 / Columns * Cell);
    }
    protected override bool ShowWithoutActivation { get { return true; } }
    public static Color At(int index) { return Color.FromArgb(index >> 8, (index >> 4) & 15, index & 15); }
    protected override void OnPaint(PaintEventArgs e)
    {
        for (int index = 0; index < 4096; ++index)
        {
            using (SolidBrush brush = new SolidBrush(At(index)))
                e.Graphics.FillRectangle(brush, index % Columns * Cell, index / Columns * Cell, Cell, Cell);
        }
    }
}
'@
$window = New-Object DarkColors
$window.Show()
$window.Refresh()
[System.Windows.Forms.Application]::DoEvents()
$shots = New-Object AnScreenshots -ArgumentList (Get-Process -Id $PID)
$picture = $shots.Picture($window.Handle)
"size $($picture.Width)x$($picture.Height)"
for ($index = 0; $index -lt 4096; ++$index) {
    $x = ($index % 128) * 4 + 2
    $y = [Math]::Floor($index / 128) * 4 + 2
    $read = $picture.GetPixel($x, $y)
    $drawn = [DarkColors]::At($index)
    if ($read.ToArgb() -ne $drawn.ToArgb()) {
        "lost $($drawn.R),$($drawn.G),$($drawn.B) read $($read.R),$($read.G),$($read.B)"
    }
}
'read 4096'
$picture.Dispose()
$window.Close()
"""


@unittest.skipUnless(POWERSHELL, 'Windows PowerShell 5.1 runs on Windows alone')
class WindowPicture(unittest.TestCase):
    def test_every_dark_color_comes_back_as_it_was_drawn(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            driver = pathlib.Path(folder) / 'driver.ps1'
            driver.write_text(DRIVER, encoding='ascii')
            # A PowerShell 7 above this process names its own modules, which Windows PowerShell cannot load.
            environment = {name: value for name, value in os.environ.items() if name.upper() != 'PSMODULEPATH'}
            done = subprocess.run([POWERSHELL, '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
                                   str(driver), '-Tool', str(TOOL)],
                                  capture_output=True, text=True, timeout=120, env=environment, check=False)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        self.assertEqual(done.stdout.split('\n')[:-1], ['size 512x128', 'read 4096'], done.stderr)


if __name__ == '__main__':
    unittest.main()

---
kind: reference
summary: >-
  AfterNightCLI turns one image file into a stretched picture without opening AfterNight.
search: [cli, terminal, batch convert, script]
---
# Command line

AfterNightCLI reads one file, [stretches](glossary.md#stretch) it so that a dark image shows, and writes the result:

```text
AfterNightCLI m31.fits m31.jpg
```

The name you give the result decides its format: [FITS](glossary.md#fits), [XISF](glossary.md#xisf), TIFF, PNG or JPEG. It
can read those and camera raw files. A file that already has that name is replaced.

## Where it is

- **Windows:** in the folder where AfterNight is installed. Unless you chose another, that is
  `%LOCALAPPDATA%\Programs\AfterNight`, or `C:\Program Files\AfterNight` when it is installed for every user.
- **Linux:** inside the AppImage. Run `./AfterNight-<version>-x86_64.AppImage --appimage-extract` once, and then use
  `squashfs-root/usr/bin/AfterNightCLI`.

## Options

Put options before the file names, as in `AfterNightCLI --sample-type uint16 m31.fits m31.tif`.

| Option | What it does |
| --- | --- |
| `--sample-type` | How each value is stored: `uint8`, `uint16`, `uint32`, `float32`, `float64`, or `source` to keep the input's. |
| `--threads` | The most processor threads to use. 0 uses all of them. |
| `--memory-mib` | The most memory to use, in megabytes. 0 leaves it to AfterNight. |
| `--version` | Shows the version. |
| `--help` | Shows every option and what each exit code means. |

## Convert a whole folder

In PowerShell on Windows, from the folder that holds the files:

```powershell
$cli = "$env:LOCALAPPDATA\Programs\AfterNight\AfterNightCLI.exe"
Get-ChildItem *.fits | ForEach-Object { & $cli $_.Name ($_.BaseName + ".png") }
```

On Linux:

```bash
for f in *.fits; do squashfs-root/usr/bin/AfterNightCLI "$f" "${f%.fits}.png"; done
```

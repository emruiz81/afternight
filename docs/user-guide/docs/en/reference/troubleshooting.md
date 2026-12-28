---
kind: reference
search: [crash, does not start, error, problem, report a bug, black image, image is black, slow, freezes, out of memory, disk full, log, session console, console, log file]
---
# Troubleshooting

Find what you see, and what to do about it.

## The common ones

| You see | What to do |
| --- | --- |
| The image is black | It is linear. Choose **Autostretch** in the toolbar under it. See [View an image](../interface/image-viewer.md#see-a-linear-image). |
| The saved picture is black | Autostretch is not saved. Stretch the image with [Histogram Transformation](../processes/stretching/histogram-transformation.md), then save. |
| The menus are gone | Press ++alt++. **Always show the menu bar** in the [settings](../interface/settings-dialog.md) keeps them visible. |
| A menu or a process is gray | Click your image first. A color process needs a color image. |
| The column at the right is gone | Click **Show or hide the readout** at the bottom right. |
| A process changed the wrong image | Press ++ctrl+z++. The active image is the one named at the bottom left. |
| A process changed everything, and you have a mask | Check **Image > Mask > Enable Mask**. Processes that change the size ignore masks. |
| A process you know is missing | Some have a new name or were replaced. See [What's new in 2.0](../getting-started/coming-from-1-1.md#processes-that-are-gone). |
| "Another process is executing for this image" | Wait for it, or cancel it. |

## AfterNight does not start

| You see | What to do |
| --- | --- |
| Nothing happens | It may be open already: look at the taskbar. If not, your processor may lack [AVX2](glossary.md#avx2), which AfterNight needs. |
| A missing file or DLL | Install AfterNight again. |
| Linux: "Permission denied" | Make the file executable: `chmod +x` and its name. |
| Linux: an error about FUSE or GLIBC | See [Install AfterNight](../getting-started/installation.md#if-it-does-not-start). |

## It is slow, or the disk is full

| You see | What to do |
| --- | --- |
| The preview is slow | Check **Preview area**, and make the frame small. |
| The whole computer is slow | The images need more memory than you have. Close images you do not need. |
| "the request does not fit the memory budget" | Set **Memory Limit** to **Auto** in the [settings](../interface/settings-dialog.md#processing), and start AfterNight again. |
| The disk is full | Undo steps and stacks need room. Free some space, or choose another **Location** under **Temporary Files** in the settings. |
| Many folders called `AN_SESSION_` | Check **Clear temporary files on exit** in the settings. |

## Files

| You see | What to do |
| --- | --- |
| "File open error" | Read the reason. The file is damaged, or it is of a kind AfterNight cannot read. See [the formats](../interface/saving-and-exporting.md#every-format). |
| "Unsupported File Type" | One of the files you picked is no image. Pick the others only. |
| "Could NOT save file" | The name needs an ending such as `.fits` or `.jpg`, or the folder cannot be written. |
| The colors of a raw file are wrong | The file states the wrong filter pattern. Choose the right one in [Debayer](../processes/calibration/debayer.md). |

## Stacking

| You see | What to do |
| --- | --- |
| No files are added | They are not images AfterNight can read, or they are inside a video. |
| "Missing flat calibration match" | No flat fits these lights: another filter, size or night. |
| Lights were left out | Too few stars were found, or clouds passed. The [report](../processes/stacking-integration/integration-report.md) says why for each one. |
| The run ends in seconds | It used the earlier results in the same folder. Check **Reprocess existing** to compute them again. |
| "Workflow Failed" | Read the last lines of the log in the run. What was done before is kept. |

## Plate solving, StarNet2 and DeepSNR

| You see | What to do |
| --- | --- |
| A plate solve fails | See [Plate Solve](../processes/registration-alignment/plate-solving.md#if-it-fails). |
| "Catalog download failed" | Check your internet connection and the space on the disk, then try again. |
| StarNet2 or DeepSNR cannot be used | Install the program, then choose **Detect** in the [settings](../interface/settings-dialog.md#external-tools). |
| "not a color filter array mosaic" | The image is not in color yet. Use [Debayer](../processes/calibration/debayer.md) first. |

An extension that does not work is in [Extensions](../extensions/using-extensions.md#if-one-does-not-work).

## See what happened

Click **Console** at the bottom right. It lists everything AfterNight did, with the errors.

```figure
image: ../assets/images/interface/log-viewer.webp
alt: The Session Console open under an image, with its buttons and its level.
```

- Set **Show >=** to **error** to see only what failed.
- ++ctrl+f++ searches it, and ++ctrl+s++ saves it to a file.
- It holds this session only. The log file keeps the earlier ones: choose **Open Log Directory** in the
  [settings](../interface/settings-dialog.md#logging).

## Report a problem

Open an issue on [GitHub](https://github.com/emruiz81/afternight/issues) and say:

1. What you did, step by step.
2. What you saw. Copy the whole message.
3. Your version: **Information > About AfterNight**, at the top right.
4. Your computer: **Information > System Information**, if the program is slow or closes by itself.
5. The lines of the console around the error.
6. For a stack, the report: **Save As...** makes one file of it.

Read the files before you send them. They can name you, your folders and where you observe. Never send your
Astrometry.net key.

If AfterNight closed by itself, it left a file on your computer that ends in `.dmp`. It is never sent anywhere. Do not
attach it to the issue, because it can hold parts of your work: say that you have it.

| System | Folder |
| --- | --- |
| Windows | `%LOCALAPPDATA%\AfterNight\CrashDumps\reports` |
| Linux | `~/.local/share/AfterNight/CrashDumps/pending` |

## Start from zero

To put every setting back, choose **Reset All to Defaults** in the settings.

To start as on the first day, close AfterNight and rename its folder: `%LOCALAPPDATA%\AfterNight` on Windows,
`~/.local/share/AfterNight` on Linux. It holds your settings, your extensions and your list of recent files. Your images
are not in it.

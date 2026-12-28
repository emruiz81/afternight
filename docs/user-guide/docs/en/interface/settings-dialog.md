---
kind: interface
menu: Edit > Settings...
search: [preferences, options, gpu, temporary files, settings, dark theme, light theme, font size, accent color, night mode, appearance, colors]
---
# Settings

Holds what applies to the whole application, not to one image.

```figure
image: ../assets/images/interface/settings-dialog.webp
alt: >-
  The Settings window: a search box over the list of ten pages at the left, the settings of the page General at the
  right, and Reset All to Defaults, Apply, Cancel and OK at the bottom.
```

1. Press ++ctrl+comma++, or choose **Settings** at the bottom left of the main window.
2. Choose a page, or type what you look for in **Search settings...**.
3. Change what you need, then choose **OK**.

**Cancel** leaves everything as it was. **Reset Page** brings back the defaults of one page, and **Reset All to
Defaults** those of every page.

## General

| Setting | What it does |
| --- | --- |
| Default Save Format | The file type offered first when you save an image. |
| Recent Files Limit, Recent Processes Limit | How many recent files and processes the lists keep. |
| Confirm before closing unsaved images | Asks before you lose a change you did not save. |
| Clear temporary files on exit | Deletes the working files when AfterNight closes. |
| Check for extension updates on startup | Tells you when an extension has a new version. |
| Location | The folder of the working files. Choose a fast disk with plenty of room. |
| Export Settings..., Import Settings... | Saves your settings to a file, and reads them back on another computer. Keep the file private: it can hold your Astrometry.net key. |

**Language** and **Check for AfterNight updates on startup** do nothing yet.

## Projects

| Setting | What it does |
| --- | --- |
| Default location | The folder where new [projects](projects.md) go. |
| Create a project for every integration job | Gives each integration run a project in its output folder. |
| History compression | How the undo steps are stored. **Zstandard (smallest)** saves disk and is slower. |
| Ask to compact a history above | The size, in GB, at which a project offers to shrink its undo steps. |
| Open the last project on startup | Starts where you left off. |

## Interface

The colors change at once, so you can try them. **Cancel** brings the old ones back.

| Setting | What it does |
| --- | --- |
| Color preset | Sets the three colors below together. |
| Theme | Dark, light, or as your system. |
| Contrast | How strongly the text stands out in the dark theme. |
| Accent, Surface tint, Tint strength | The color of the buttons, and a light color over the window. |
| Density | **Comfortable** makes the text and the buttons larger. |
| Night | Turns everything red to protect your night vision, as ++ctrl+shift+n++ does. |
| Start in Night | Without it, every start is in the normal colors. |
| Enable UI animations | Small movements of the window. |
| Always show the menu bar | Off, the menus show when you press ++alt++. |
| Mouse Wheel Zoom Sensitivity | How far one step of the wheel zooms. |
| Hold Ctrl key to zoom with mouse wheel | The wheel zooms only while you hold ++ctrl++. |
| Use system file browser | Off, AfterNight shows its own open and save windows. |
| Lock dock layout by default | Images in a new workspace cannot be moved by accident. |
| Remember window size and position | Off, the main window starts maximized. |

## Processing

| Setting | What it does |
| --- | --- |
| Max Threads | How much of the processor AfterNight uses. **Auto** uses all of it. |
| Updates per second while dragging | How often a preview follows a slider. Lower it on a slow computer. |
| Memory Limit | The most memory, in MB, that images may use. **Auto** sets no limit. A low limit refuses large stacks. |

The threads and the memory limit change the next time AfterNight starts. **Enable GPU Acceleration** and **Preferred
GPU** do nothing yet.

## Raw Images

These apply to the next camera raw file you open.

| Setting | What it does |
| --- | --- |
| Mode | The white balance. **Daylight** is the usual choice, **Camera As-Shot** uses what the camera recorded, and **Custom** takes three values of your own. |
| Auto-rotate based on EXIF orientation | Turns the picture the way the camera was held. |
| Demosaic Algorithm | How the color is worked out from the sensor. **Bilinear (Fast, Low Quality)** is quick and soft. The others are slower and sharper. |

## Plate Solving

The internal solver needs only a [Gaia catalog](#catalogs-data). The others are programs or a website you set up here.

| Setting | What it does |
| --- | --- |
| Default solver | The solver tried first. If it fails, the others follow. |
| Search radius | How far to look, in degrees, from where the image should be. |
| Downsample | Shrinks the image for ASTAP and Astrometry.net. Higher is faster and misses faint stars. |
| Timeout | How long one solver may take, in seconds. |
| Executable | The ASTAP program. **Detect** looks for it. |
| Local solve-field, Local index files | Astrometry.net on your own computer, on Linux only. |
| Web API key | The key of your nova.astrometry.net account. Your image is uploaded to the website to be solved. |

## Catalogs & Data

The internal plate solver and Photometric Color Calibration need a Gaia catalog:

1. Choose **Download Catalog...**, then the catalog marked "(Recommended)", about 1 GB. A larger one helps only where
   stars are few.
2. Choose **Download**, and **Close** when it ends.
3. Choose **OK**.

| Setting | What it does |
| --- | --- |
| Catalog root, Catalog pack | The folder of the catalogs, and the one in use. |
| Evict | Deletes the folder that the line under **Catalog root** names, with everything in it, without asking. |
| Download Full Offline Catalog... | Gets all the data of Spectrophotometric Color Calibration, 42 GB, to work without the internet. Without it, each image downloads only what it needs. |
| Verify & Repair | Repairs that data. |
| Delete Selected, Delete All Downloaded Catalogs... | Deletes that data. |

**Cancel** does not undo a download or a deletion.

## Export

These apply to the images you save.

| Setting | What it does |
| --- | --- |
| Default Compression (TIFF) | **ZIP/Deflate** makes smaller files and loses nothing. **JPEG** loses detail. |
| Default Compression (XISF) | Nothing is lost with any choice. **LZ4** is the fastest and **Zstandard** the smallest, but older programs cannot read Zstandard. |
| Shuffle the bytes of each sample before compressing | Makes compressed XISF files smaller. |
| Checksum | Detects a damaged XISF file when you open it. Saving is slower. |
| Quality | The quality of a JPEG. Never keep your only copy as a JPEG. |
| Compression Level | Higher makes smaller PNG files, more slowly. |
| Embed EXIF metadata in exported files | Writes the camera and the date into TIFF, PNG and JPEG files. |

**Embed processing history in FITS header** does nothing yet.

## External Tools

| Setting | What it does |
| --- | --- |
| StarNet2 | The program that removes stars, version 2.5.3 or newer. |
| DeepSNR | The program that removes noise, version 1.2.0 or newer. |

Install the program, then choose **Detect**. If it is not found, choose the folder button and pick the program. A green
line says that it is ready.

## Logging

| Setting | What it does |
| --- | --- |
| Directory | The folder of the log. **Open Log Directory** shows it. |
| Minimum Level | How much the log says. Choose **Debug** to record a problem you want to report. |
| Maximum File Size, Maximum Files to Keep | How much disk the log may take. |

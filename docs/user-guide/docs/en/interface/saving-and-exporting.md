---
kind: interface
menu:
  - File > Open
  - File > Save as...
  - Image > Sequence > Export...
search: [save as jpeg, export jpg, save as tiff, save as png, share a picture, save, export, raw files, file types, supported formats, file formats, fits, xisf, cr2, nef, dng, make a video]
---
# Open and save files

AfterNight opens the files of astronomy, of cameras and of videos, and saves in ten formats.

- **Open:** press ++ctrl+o++, or drop files on the window. You can open several at once.
- **Save:** press ++ctrl+shift+s++ and type a name. **Its ending chooses the format:** `galaxy.jpg` makes a JPEG.

## Which format to save

| You want to | Use |
| --- | --- |
| Go on working later | `.fits` or `.xisf`. Nothing is lost. |
| Continue in another photo program | `.tif` |
| Share it | `.jpg`, or `.png` without loss of quality |

!!! warning "A shared picture must be stretched first"
    **Autostretch** changes only what you see. If the saved file is black, stretch the image with a process such as
    [Histogram Transformation](../processes/stretching/histogram-transformation.md), and save again.

## Every format

| Format | File names | Open | Save |
| --- | --- | --- | --- |
| FITS | `.fit` `.fits` `.fts` | Yes | Yes. Every kind of data. |
| XISF | `.xisf` | Yes | Yes. Every kind of data. |
| TIFF | `.tif` `.tiff` | Yes | Yes. Every kind of data. |
| PNG | `.png` | Yes | Yes. 8 or 16 bits. |
| JPEG | `.jpg` `.jpeg` | Yes | Yes. 8 bits, with some loss. |
| Camera raw | `.cr2` `.cr3` `.crw` `.nef` `.arw` `.sr2` `.srf` `.dng` `.raf` `.orf` `.pef` `.raw` `.x3f` `.dcr` `.k25` `.kdc` `.erf` `.mrw` | Yes | No |
| SER video | `.ser` | Yes | Yes, a sequence. |
| Video | `.avi` `.mp4` `.mov` `.mkv` `.webm` | Yes | Yes, a sequence. 8 bits. |
| MPEG video | `.mpg` `.mpeg` | Yes | No |
| List of images | `.anseq` | Yes | Yes, a sequence. |

## Raw files of a color camera

AfterNight asks "Open CFA file":

- **Yes** shows it in color. Choose this to look at a picture.
- **No** keeps the raw data. Choose this for a frame that you will calibrate. To make it color later, use
  [Debayer](../processes/calibration/debayer.md).

To stack raw files you do not have to open them: add them in
[Image Integration Lite](../processes/stacking-integration/image-integration-lite.md).

## Make a video

Open a [sequence](sequences.md) and choose **Image > Sequence > Export...**.

```figure
image: ../assets/images/interface/saving-and-exporting.webp
alt: >-
  The Export Sequence window: the format, the codec, the file name, the frames per second, Autostretch, and the size.
```

| Setting | What it does |
| --- | --- |
| Output Format, Codec | **MP4** with **h264** plays everywhere. **SER** keeps the full quality. |
| Output File Name | The file. Choose **...** to name it. |
| FPS | Frames per second. |
| Autostretch | Makes dark frames visible in the video. |
| Debayer CFA | Makes the frames of a color camera color. |
| Resize | Another size, such as **Full HD**. **Fit** adds black bars and **Fill** cuts the edges. |

## Good to know

- What only the screen shows is not saved: Autostretch, masks and the names of objects. To save the names, use
  [Annotate Image](annotate-image.md).
- A JPEG loses quality every time you save it. Keep a FITS, XISF or TIFF of your work.
- Raw frames that are not in color yet cannot be saved as PNG or JPEG.
- The quality of JPEG files and the compression of the others are in the [settings](settings-dialog.md), on the page
  **Export**.
- If saving fails, the old file is still there.
- "File open error" gives the reason. Most often the file is damaged, or the camera is not known yet.

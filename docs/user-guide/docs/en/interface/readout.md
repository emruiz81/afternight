---
kind: interface
menu:
  - Image > Information > Histogram
  - Image > Information > Statistics
  - Image > Information > Summary
  - Image > Information > FITS Header
  - Image > Information > EXIF Viewer
  - Image > Information > Astrometry Info
  - View > Readout
search: [histogram, statistics, median, noise level, exif, metadata, keywords, fits header, header, exposure, clipping, dimensions, readout, summary]
---
# Image information

The column at the right shows the facts of your image: its histogram, its statistics, where in the sky it is, and its
size.

```figure
image: ../assets/images/interface/readout.webp
alt: >-
  The column with its four parts, Histogram, Statistics, Astrometry and Image, each with small buttons at its top right.
```

- Click the title of a part to fold it.
- **Collapse the readout column**, at the top, folds the whole column to one button. The same button opens it.
- If the column is missing, click **Show or hide the readout** at the bottom right of the window. It shows beside your
  images only, not on **Home**.
- The numbers are those of the image itself, not of what Autostretch shows.
- They are dimmed for a moment while they are measured again.
- A button that opens an empty window means that the file does not hold that information.

## Histogram

The left edge is black and the right edge is white. **Clipping Low** and **Clipping High** are the shares of the image
that are pure black and pure white: detail there is lost.

| Button | What it does |
| --- | --- |
| **Open the Histogram window** | A larger histogram, which can show one color alone. |
| **Zoom in**, **Zoom out**, **Zoom reset** | Enlarges the plot, to see a narrow peak. |
| **Show grid**, **Show clipping info**, **Draw histogram areas** | Changes how it is drawn. |
| **Absolute scales** | Draws each color at its own height, so that a weak one shows. |
| **Plot resolution** | More levels show finer detail. |

## Statistics

| Name | What it tells you |
| --- | --- |
| **Median** | The brightness of the sky background. |
| **MAD**, **StdDev** | How much the values vary. **MAD** is mostly noise; stars raise **StdDev**. |
| **Mean**, **Min**, **Max** | The average, the darkest and the brightest value. |

**Range** changes the scale: 0 to 1, 0 to 255 or 0 to 65535. **Open Image Statistics** shows more, such as **BG Noise**,
the noise of the background. For a sequence, the numbers are those of the frame you see.

## Astrometry

After a [plate solve](../processes/registration-alignment/plate-solving.md), it shows the center of the image, its scale
and its rotation.

| Button | What it does |
| --- | --- |
| **Plate Solve** | Finds where in the sky the image is. |
| **Annotate...** | Makes [a picture with the names of the objects](annotate-image.md). |
| **Info** | All the numbers of the solution. |
| **Grid**, **Annotations**, **Star labels**, **Detected stars**, **SIP map** | Drawn [over the image](astrometry-overlays.md). |
| **Astrometry Settings** | How they look. |

## Image

The size, the format and the memory of the image. Three buttons say more:

| Button | What it shows |
| --- | --- |
| **FITS Header** | What the capture program wrote into the file: the camera, the exposure, the filter. |
| **EXIF Viewer** | The same from an ordinary camera. |
| **Summary** | Everything in one list, which you can copy. |

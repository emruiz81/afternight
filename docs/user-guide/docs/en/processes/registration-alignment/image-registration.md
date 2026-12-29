---
kind: process
menu: Process > Preprocess > Image Registration
search: [align frames, align images, register, comet, registration, alignment, star alignment]
preview: none
sequences: false
masks: none
external: >-
  Optional: a configured plate solver for Auto-solve unsolved frames, and a Gaia catalog installed in the settings for
  Enrich with Gaia catalog
glance:
  state: >-
    Calibrated linear lights of one target, before normalization and stacking.
derived: true
---
# Image Registration

Aligns your frames on their stars, so that they can be stacked.

```figure
image: ../../assets/images/processes/registration-alignment/image-registration.webp
alt: >-
  The Image Registration task: a preview of the selected frame at the left, the registration and alignment settings at
  the right, and the list of frames with their status, stars and FWHM under them.
```

1. Calibrate your frames first, with [Image Calibration](../calibration/image-calibration.md).
2. Open Image Registration, choose **Add** and pick the frames.
3. Choose **Browse** and pick an empty folder.
4. Right-click a sharp frame in the list and choose **Set as reference**. The others are aligned to it.
5. Choose **Register**. Each row then says **Registered** or **Failed**.
6. Choose **Align**.

The aligned frames are new files with `_reg` in their names. A color camera's frames are in color now. Next, stack them
with [Image Stacking](../stacking-integration/image-stacking.md).

## Settings

### Registration

| Setting | What it does |
| --- | --- |
| Method | **Star Matching** suits almost everything. **Phase Correlation** is for frames without stars that are only shifted. **Comet / Asteroid Tracking** follows a comet. |
| Transformation | How a frame may be bent to fit. **Homography** suits most images. Try **Polynomial 2** if the corners of a wide field do not line up. |
| Reference | The frame the others are aligned to: its row number, or **Auto** for the best one. |
| Min Star Pairs | How many stars must match. Lower it if good frames fail. |
| Max Stars per Frame | How many stars are used. Raise it for a crowded field. |
| Auto-solve unsolved frames | Plate solves the frames that need it. Off by default. |
| Enrich with Gaia catalog | Measures the brightness of the stars against a catalog, for its zero point in the list. Off by default. |
| Chromatic aberration correction | Lines up red and blue before the stars are found. It does not change the aligned files, so leave it off. |
| Skip already-registered frames | Reuses what an earlier run found. On by default. |
| Clear Registered Data | Forgets what earlier runs found. |

### Alignment

| Setting | What it does |
| --- | --- |
| Standard / Mosaic / Intersection | The size of the result: that of the reference, everything any frame covers, or only what every frame covers. |
| Interpolation | How pixels are moved. **Auto** suits most images. |
| Extended Settings... | Opens every setting, with those of comets and mosaics. |

For a mosaic, choose **Mosaic** in **Extended Settings...** before you choose **Register**.

### Frame List

| Setting | What it does |
| --- | --- |
| Add, Add Folder | Adds frames to the list. |
| Remove, Remove Failed, Clear All | Takes frames out of the list. The files stay on your disk. |
| Move frame up, Move frame down | Changes the order of the list. |
| Next Failed | Goes to the next frame that failed. |
| Blink Compare... | Shows the selected frames one after another, to find bad ones. |

### Quality Thresholds

| Setting | What it does |
| --- | --- |
| Min Stars, Max FWHM, Max Eccentricity | The fewest stars, the largest stars and the longest stars you accept. |
| Apply Thresholds, Reset | Excludes the frames outside these limits, or forgets the limits. |

### A comet

1. Set **Method** to **Comet / Asteroid Tracking**.
2. Open **Extended Settings...** and choose **Track Comet...**.
3. Click the core of the comet in the first frame and choose **Mark**. Do the same in the last one.
4. Choose **OK**, then **Register**.

The comet stays still in the new files, and the stars trail. Stack them with **Comet Mode** at **Comet** in Image
Stacking.

## Good to know

- An aligned file of the same name is replaced without a question. Use one empty folder for each set.
- If **Align** is gray, a setting changed: choose **Register** again.
- If many frames fail, choose a sharper reference first, then lower **Min Star Pairs**.
- Black edges come from frames that are shifted or turned. Choose **Intersection**, or crop the stack.
- **Delete From Disk** in the list's menu deletes your file. **Remove** does not.

Credits: the star detection is adapted from [Siril](https://siril.org), by Francois Meyer and team free-astro, and the
debayer methods from [RawTherapee](https://github.com/Beep6581/RawTherapee), as
[librtprocess](https://github.com/CarVac/librtprocess) packages it, both under GPL-3.0-or-later. **Phase Correlation**
uses [FFTW](https://www.fftw.org), by Matteo Frigo and Steven G. Johnson, under GPL-2.0-or-later. Star data from [Gaia
Data Release 3](https://www.cosmos.esa.int/gaia), by ESA/Gaia/DPAC.

---
kind: process
menu: Process > Preprocess > Image Calibration
search: [darks, dark frames, flats, flat frames, bias frames, master dark, calibrate, calibration, vignetting, dust, hot pixels]
preview: none
sequences: false
masks: none
external: none
glance:
  state: >-
    Raw linear lights as the camera wrote them, grayscale, a color-filter mosaic or RGB, before the debayer,
    registration and stacking.
derived: false
---
# Image Calibration

Removes the camera's own marks from your lights, with a master dark, flat and bias.

```figure
image: ../../assets/images/processes/calibration/image-calibration.webp
alt: >-
  The Image Calibration task: a preview of the selected light at the left, the bias, dark and flat masters and the
  output settings at the right, and the list of lights under them.
```

1. Make the masters first, with [Image Stacking](../stacking-integration/image-stacking.md).
2. Open Image Calibration, choose **Add Files** and pick your lights. Take only lights with the same exposure and the
   same filter.
3. Check **Dark Master**, and choose its file with the **...** button.
4. Check **Flat Master**, and choose its file in the same way.
5. Choose the **...** button of the output directory and pick an empty folder.
6. Choose **Calibrate Images**.

Each light is written as a new file with `_cal` in its name. Your lights are never changed. Next, align the new files
with [Image Registration](../registration-alignment/image-registration.md).

To calibrate, align and stack in one run, use [Image Integration
Lite](../stacking-integration/image-integration-lite.md) instead.

| Master | What it removes |
| --- | --- |
| Dark | The glow and the hot pixels of the sensor. |
| Flat | Dark corners and the shadows of dust. |
| Bias | The sensor's constant level. Your dark usually holds it already. |

## Settings

### Masters

| Setting | What it does |
| --- | --- |
| Bias Master | Subtracts the bias. Leave it off when you use a dark made from raw dark frames: it holds the bias already. |
| Dark Master | Subtracts the dark. Use a dark with the exposure, the gain and the temperature of your lights. |
| Enable dark optimization | Finds how strong the dark has to be for each light. For a dark that does not match the lights. Off by default. |
| Dark scaling | How strongly the dark is subtracted. Default **1.00**. |
| Enable cosmetic correction | Replaces the hot and the cold pixels that the dark shows. Off by default. |
| Cold sigma, Hot sigma | How far from its surroundings a pixel must be to count as cold or hot. Lower replaces more pixels. |
| Auto-estimate | Counts the pixels these two values would replace. |
| Flat Master | Divides by the flat. |
| Normalize flat master automatically | Keeps the brightness of your lights. On by default. |

### Output & Execution

| Setting | What it does |
| --- | --- |
| Use source filename | Names each new file after its light. On by default. |
| Suffix | Is added to the name. Default **_cal**. |
| Format | The file format. **FITS (Recommended)** suits every camera. |
| Precision | **32-bit float** is enough. |
| Pedestal (16-bit codes) | Adds a constant, for lights so dark that they would fall below zero. |
| Calibrate Images | Starts the run. |

### Light Frames

| Setting | What it does |
| --- | --- |
| Add Files, Add Folder | Adds lights to the list. |
| Remove Selected, Clear All | Takes them out of the list. The files stay on your disk. |
| Move frame up, Move frame down | Changes the order of the list. |

Choose a row to see its light in the preview.

## Good to know

- A file of the same name in the output folder is replaced without a question. Use an empty folder.
- Calibrate a color camera's files before you debayer them. The result is still a mosaic: Image Registration debayers
  it.
- All files need the same size, and the masters must come from the same camera.
- If the result is too dark, you subtracted the bias twice: uncheck **Bias Master**.
- Calibrate your flats too, with a bias or with darks of the flats' own exposure, before you stack them.

```figure
images:
  - image: ../../assets/images/processes/calibration/image-calibration-before.webp
    alt: >-
      The whole raw light in color under the label AUTOSTRETCH, NGC 253 small and tilted in the middle among many
      stars, the background green and brighter around the center, and a pale glow at the right edge. The top of the
      view's toolbar shows at the foot, at 18.29 %.
    label: Before
  - image: ../../assets/images/processes/calibration/image-calibration-after.webp
    alt: >-
      The same light calibrated, the background an even neutral gray from corner to corner and the glow at the right
      edge gone, the galaxy and the stars as they were.
    label: After
```

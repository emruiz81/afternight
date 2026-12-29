---
kind: process
menu: Process > Preprocess > Image Stacking
search: [stack, combine frames, sigma clipping, drizzle, master dark, master flat, master bias]
preview: none
sequences: false
masks: none
external: none
glance:
  state: >-
    Raw bias or dark frames, flat frames calibrated by the bias, or calibrated and registered linear lights.
derived: true
---
# Image Stacking

Combines many frames into one image with less noise.

```figure
image: ../../assets/images/processes/stacking-integration/image-stacking.webp
alt: >-
  The Image Stacking task: a preview of the selected frame at the left, the stacking settings and the output at the
  right, and the list of frames and their groups under them.
```

1. Choose **Add Files** and pick the frames. Lights must be calibrated and aligned already.
2. Choose the settings of the table below.
3. Choose **Browse** and pick a folder for the result.
4. Choose **Stack Images**.

| You stack | Normalization | Rejection Method |
| --- | --- | --- |
| Bias or dark frames | **None** | **Winsorized Sigma Clipping** |
| Flat frames | **Multiplicative** | **Winsorized Sigma Clipping** |
| Lights | **Additive With Scaling** | **Winsorized Sigma Clipping** |
| Two frames | As above | **None** |

The stack opens when it is ready. A stack of lights looks almost black: choose **Autostretch** under the image to see
it.

## Settings

### Stacking Settings

| Setting | What it does |
| --- | --- |
| Method | How the frames are combined. **Average** gives the least noise. **Median** helps when you have only a few frames. |
| Normalization | Brings the frames to one brightness before they are combined. |
| Weighting | Lets better frames count more: by their star size, noise, number of stars or exposure. |
| Scale Estimator | How the brightness of a frame is measured. **IKSS** suits most images. |
| Comet Mode | **Comet** stacks the frames that Image Registration aligned on a comet. |
| Configure Local Normalization... | The settings of **Local** normalization, for a sky whose gradient changes during the night. |

### Rejection Settings

| Setting | What it does |
| --- | --- |
| Rejection Method | Leaves out what is in one frame only: satellites, airplanes, hot pixels. |
| Sigma Low, Sigma High | Lower rejects more. Lower **Sigma High** a little if a trail remains. |
| Save rejection maps | Also writes a picture of what was left out. Off by default. |
| Merge rejection maps | One picture for the dark and the bright pixels together. On by default. |

### Output

| Setting | What it does |
| --- | --- |
| Name Template | The name of the result. `$filter` becomes the filter of the frames. |
| 64-bit | Writes a larger, more precise file. You do not need it. |
| Open after stacking | Opens the result. On by default. |
| Sum exposure times | Writes the total exposure in the file. Off by default. |

### Frames

| Setting | What it does |
| --- | --- |
| Add Files, Add Folder | Adds frames to the list. |
| Remove Selected, Clear All | Takes them out of the list. The files stay on your disk. |
| Move frame up, Move frame down | Changes the order of the list, and nothing in the stack. |

### Frame Groups

| Setting | What it does |
| --- | --- |
| Filter, Session, Exposure | Makes one stack for each filter, each night or each exposure. |
| Tolerance | How different two exposures may be and still go together. |

### Advanced

| Setting | What it does |
| --- | --- |
| Limit Memory Usage, Max Memory | How much memory a stack may use. Raise it if a large stack is slow. |
| Debayer CFA | Makes a color image of a stacked mosaic. Leave it off for bias, dark and flat frames. |
| Pattern | The color pattern of the camera. **Auto** reads it from the files. |

## Good to know

- This task does not align anything. Frames that do not line up give soft or double stars, without a warning.
- A result of the same name is replaced without a question. Give your bias, dark and flat masters different names.
- Rejection needs at least three frames, and works much better with ten or more.
- To weight by the stars, pick the folder where Image Registration wrote its files.
- If only some frames are the wrong size, the run stops: take them out of the list.

```figure
images:
  - image: ../../assets/images/processes/stacking-integration/image-stacking-before.webp
    alt: >-
      One bias at 100 percent, a dark gray covered with coarse grain from pixel to pixel and a few single white
      pixels.
    label: Before
  - image: ../../assets/images/processes/stacking-integration/image-stacking-after.webp
    alt: >-
      The master bias at 100 percent, a lighter, even gray almost free of grain, with a few single light and dark
      pixels left.
    label: After
```

Credits: the auto-adaptive average is adapted from [DeepSkyStacker](https://github.com/deepskystacker/DSS), by Luc
Coiffier, David C. Partridge, Michael A. Covington, Simon C. Smith and the DeepSkyStacker contributors, under the BSD
3-Clause License. The rejection methods follow those of [Siril](https://siril.org).

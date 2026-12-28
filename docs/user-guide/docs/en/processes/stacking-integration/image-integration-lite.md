---
kind: process
menu: Process > Preprocess > Image Integration Lite
search: [stack, how to stack, stack my frames, stacking]
preview: none
sequences: false
masks: none
external: >-
  Optional: a plate solver set up in the settings, for Plate solve final masters
glance:
  state: >-
    The raw frames of one target, grayscale or a color-filter mosaic, before any calibration.
derived: true
---
# Image Integration Lite

Turns the frames of one target into finished stacks, one for each filter.

```figure
image: ../../assets/images/processes/stacking-integration/image-integration-lite.webp
alt: >-
  Image Integration Lite with 64 lights and 150 flats added: the list of frames at the left, the output folder and the
  settings at the right, Run Integration at the bottom.
```

1. Choose **Browse** and pick an empty folder for the results, with plenty of room.
2. Choose **Add Folder** and pick the folder of your lights. Do the same for any flats, darks and bias frames.
3. Check the **Type** column. To correct a type, select the rows and choose **Change Type**.
4. Read the line at the top. If it is red, it says what is missing.
5. Choose **Run Integration**.

The stacks open when the run ends. They look almost black: choose **Autostretch** under the image to see them. Your frames are never changed. For a first run, follow
[Stack your first image](../../getting-started/quick-start.md).

## Settings

The defaults suit most images.

### Setup

| Setting | What it does |
| --- | --- |
| Output | Where the results go. |
| Reprocess existing outputs | Computes everything again instead of reusing what is still valid. |
| Open results when complete | Opens the stacks at the end. |
| Limit memory usage | The most memory one stack may use. Lower is slower. |
| CPU Threads | How much of the processor to use. |

### Calibration

| Setting | What it does |
| --- | --- |
| Matching | Which dark each light gets. **Automatic** takes the closest exposure, within 20%. **Strict metadata match**, only the same one. |
| Optimize dark frames | Scales a dark that is close to its light but not equal. |
| Normalize master flat | Leave it on. |

### Registration

| Setting | What it does |
| --- | --- |
| Transform | Try **Polynomial 2** if the corners do not line up. |
| Auto-select reference | Picks the frame to line the others up with. Leave it on. |
| Auto crop to common area | Cuts off the borders that some frames do not cover. |

### Normalization

| Setting | What it does |
| --- | --- |
| Lights | Brings the frames to the same brightness. **Local Normalization** also evens out changing gradients, and is slower. |

### Stacking

| Setting | What it does |
| --- | --- |
| Method | **Average** gives the least noise, and is the only one that uses **Rejection**. |
| Rejection | Removes satellite trails and hot pixels. **Auto** suits any number of frames. |
| Sigma Low, Sigma High | Lower removes more. They show when you choose a method yourself. |
| Weighting | Lets the better frames count more. |
| Plate solve final masters | Finds where in the sky the picture is. |
| Enable drizzle, Drizzle scale, Drizzle pixfrac | Makes a larger, finer picture from many dithered frames. Needs much more time and disk. |

### Frames

| Setting | What it does |
| --- | --- |
| Add as | The type of the next files you add. For dark flats choose **Dark Flat**: **Auto-detect** takes them for darks. |
| Add Files | Adds single files. |
| Clear All | Empties the list. No file is deleted. |

## Good to know

- Add one target at a time.
- Do not debayer color frames first.
- Add bias frames or dark flats with your flats. Without them, flats can brighten the corners too much.
- The list is lost when you close the page. **Open Full Process** takes it to
  [Image Integration](image-integration.md), which can save it and has every setting.

Credits: the run uses code adapted from Siril, RawTherapee, DeepSkyStacker and the STScI drizzle library.
**About > About AfterNight** names their authors and licenses.

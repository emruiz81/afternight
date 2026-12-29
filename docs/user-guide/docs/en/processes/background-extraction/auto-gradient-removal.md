---
kind: process
menu: Process > Background Modelization > Auto Gradient Removal
search: [remove gradient, light pollution, automatic background extraction, vignetting]
preview: static
sequences: false
masks: post-blend
external: none
glance:
  state: >-
    A calibrated, stacked and cropped linear master, before color calibration and the stretch.
derived: true
---
# Auto Gradient Removal

Finds the uneven glow of light pollution or moonlight by itself, and removes it.

```figure
image: ../../assets/images/processes/background-extraction/auto-gradient-removal.webp
alt: >-
  The settings of Auto Gradient Removal: the protection of bright structures, the correction mode with its preview, and
  the images to create.
```

1. Open Auto Gradient Removal on your stack, before you stretch it.
2. Choose **Preview**. The view shows the corrected image.
3. Set **Preview display** to **Gradient model**. It must show a smooth glow, with no trace of your nebula or galaxy.
4. If it does show the object, raise **Scale** or lower **Threshold**, and choose **Preview** again.
5. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Scale | How broad the glow is. Raise it if the model shows your object. Lower it if some glow remains. |
| Smoothness | Makes the model smoother. |
| Downsample | Higher is quicker. The result keeps its full size. |
| Simplified polynomial model | Uses a simple tilted or curved surface. Good for a plain gradient from one side to the other. Off by default. |
| Polynomial degree | How much that surface may bend. |
| Protect bright structures | Keeps nebulae and galaxies out of the model. On by default. |
| Threshold | How bright something must be to be protected. Lower protects more. |
| Amount | How far around it the protection reaches. |
| Mode | **Subtraction** removes a glow. **Division** corrects dark corners. |
| Create gradient model image | Also opens the glow that was removed, as an image. Off by default. |
| Create protection mask image | Also opens the protected areas, as an image. Off by default. |

**Preview display** switches the view between the corrected image, the gradient model and the protection mask, where
white is protected.

## Good to know

- Crop the ragged edges of the stack first.
- It can take a faint, wide nebula for glow. Always look at the gradient model before **Apply**.
- If a large object fills the frame, use [Background Extraction](background-extraction.md) and place the samples
  yourself.

```figure
images:
  - image: ../../assets/images/processes/background-extraction/auto-gradient-removal-before.webp
    alt: The stack before, with a glow across one side.
    label: Before
  - image: ../../assets/images/processes/background-extraction/auto-gradient-removal-after.webp
    alt: The same stack with an even, dark background.
    label: After
```

Credits: adapted from [AutoGradientRemoval](https://gitlab.com/free-astro/siril-scripts), a Siril script by Cyril
Richard, under GPL-3.0-or-later.

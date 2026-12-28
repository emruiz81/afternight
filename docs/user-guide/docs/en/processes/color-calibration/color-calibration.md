---
kind: process
menu: Process > Color Calibration > Color Calibration
search: [white balance, fix the colors, color balance]
preview: none
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stacked and cropped linear RGB master after gradient removal and before the stretch, with a field of stars or a
    galaxy to take as white.
derived: false
---
# Color Calibration

Balances the colors of an image from a part of it that should be white.

```figure
image: ../../assets/images/processes/color-calibration/color-calibration.webp
alt: >-
  The settings of Color Calibration: the white reference with its limits and its region, the manual white balance, and
  the background reference.
```

1. Open Color Calibration on your color stack, before you stretch it.
2. Under **White Reference**, check **Region of interest**, choose **From Selection** and drag a rectangle over many
   stars, away from the nebula. A whole galaxy works too.
3. Under **Background Reference**, do the same over empty sky.
4. Choose **Apply**.

If your image is plate-solved, [Photometric Color Calibration](photometric-cc.md) is easier and more exact: it takes the
colors of the stars from a catalog.

## Settings

### White Reference

| Setting | What it does |
| --- | --- |
| Reference image | The image the white is measured in. Leave it at the target image. |
| Lower Limit, Upper Limit | Leaves out what is darker or brighter. Lower **Upper Limit** to leave out star cores that are plain white. |
| Region of interest | Measures inside a rectangle only. Off by default. |
| Left, Top, Width, Height | The place and the size of the rectangle, in pixels. |
| From Selection | Draws the rectangle with the mouse. |
| Manual White Balance | Uses your own values and measures no white. Off by default. |
| Red, Green, Blue | Your values. Lower the color that is too strong. |
| Output White Reference Mask | Also opens an image of what was measured, in white. Off by default. |

### Background Reference

| Setting | What it does |
| --- | --- |
| Reference image, Lower Limit, Upper Limit, Region of interest | The same, for the sky. |
| Output Background Reference Mask | Also opens an image of the sky that was measured, in white. Off by default. |

## Good to know

- Choose a region for both. With the defaults the whole image counts as white, the nebula too.
- Remove the gradient and crop the ragged edges first.
- There is no preview. If you do not like the result, press ++ctrl+z++.
- If the sky is colored afterward, run [Background Neutralization](background-neutralization.md).

```figure
images:
  - image: ../../assets/images/processes/color-calibration/color-calibration-before.webp
    alt: The stack before, with a color cast.
    label: Before
  - image: ../../assets/images/processes/color-calibration/color-calibration-after.webp
    alt: The same stack with white stars.
    label: After
```

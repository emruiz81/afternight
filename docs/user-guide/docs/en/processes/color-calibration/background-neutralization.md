---
kind: process
menu: Process > Color Calibration > Background Neutralization
search: [neutral background, gray background, sky color]
preview: none
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A linear RGB master after gradient removal, before the color calibration that sets the channels' gains.
derived: true
---
# Background Neutralization

Makes the sky background a neutral gray.

```figure
image: ../../assets/images/processes/color-calibration/background-neutralization.webp
alt: >-
  The settings of Background Neutralization: Reference image, Lower Limit, Upper Limit, and the region of interest with
  its position, its size and From Selection.
```

1. Open Background Neutralization on your color stack, before you stretch it.
2. Check **Region of interest**, choose **From Selection** and drag a rectangle over empty sky.
3. Choose **OK**.

## Settings

| Setting | What it does |
| --- | --- |
| Reference image | The image the sky is measured in. Leave it at the target image. |
| Lower Limit | Leaves out what is darker, such as black borders. |
| Upper Limit | Leaves out what is brighter: stars and nebula. |
| Region of interest | Measures the sky inside a rectangle only. Off by default. |
| Left, Top, Width, Height | The place and the size of the rectangle, in pixels. |
| From Selection | Draws the rectangle with the mouse. |

## Good to know

- Remove the gradient first. This process shifts the whole image and cannot even out a glow.
- There is no preview. If you do not like the result, press ++ctrl+z++.
- If one color still stands out, undo, raise **Upper Limit** and try again.
- It corrects the sky only. For the colors of the stars, run a color calibration next.

```figure
images:
  - image: ../../assets/images/processes/color-calibration/background-neutralization-before.webp
    alt: The stack before, with a colored sky.
    label: Before
  - image: ../../assets/images/processes/color-calibration/background-neutralization-after.webp
    alt: The same stack with a gray sky.
    label: After
```

Credits: adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team free-astro, under
GPL-3.0-or-later.

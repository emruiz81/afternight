---
kind: process
menu: Process > Intensity Transformations > ArcSinh Stretch
search: [asinh, stretch, keep star colors]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A linear master, mono or RGB, after background correction and color calibration.
derived: true
---
# ArcSinh Stretch

Stretches a dark stack and keeps the colors of the stars.

```figure
image: ../../assets/images/processes/stretching/arcsinh-stretch.webp
alt: >-
  The settings of ArcSinh Stretch: a histogram with its clipping figures, Stretch Factor, Black Point and Human-weighted
  luminance.
```

1. Open ArcSinh Stretch on your image.
2. Raise **Stretch Factor** until the faint parts show.
3. Raise **Black Point** until the background is dark again. Stop before **Clipping Low** rises.
4. Raise **Stretch Factor** once more if the image got too dark, and choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Stretch Factor | How strong the stretch is. Higher shows fainter parts. |
| Black Point | What is below becomes black. Set too high, it erases faint detail. |
| Human-weighted luminance | Judges brightness as the eye does, with green counting most. On by default. |

## Good to know

- Remove the gradient and calibrate the colors first.
- Star cores that are already white stay white: no stretch brings their color back.
- If the background turns a washed-out gray, raise **Black Point**.

```figure
images:
  - image: ../../assets/images/processes/stretching/arcsinh-stretch-before.webp
    alt: The stack before the stretch, black but for the brightest stars.
    label: Before
  - image: ../../assets/images/processes/stretching/arcsinh-stretch-after.webp
    alt: The same stack after the stretch, with colored stars.
    label: After
```

Credits: adapted from [Siril](https://siril.org), by Francois Meyer and team free-astro, under GPL-3.0-or-later, and
from [GeneralisedHyperbolicStretch](https://github.com/mikec1485/GHS), by Mike Cranfield, under GPL-3.0.

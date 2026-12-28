---
kind: process
menu: Process > Intensity Transformations > Histogram Transformation
search: [stretch, levels, histogram, midtones, black point]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated linear master, mono or RGB, after gradient removal, color calibration and every measurement,
    deconvolution or noise reduction that needs linear data.
derived: true
---
# Histogram Transformation

Stretches a dark stack into a picture you can see.

```figure
image: ../../assets/images/processes/stretching/histogram-transformation.webp
alt: >-
  The settings of Histogram Transformation: the histogram of the result above the one of the image, with a handle for
  each of the three values, and under them Channel, the two auto-stretch buttons, Shadows, Highlights and Midtones.
```

1. Open Histogram Transformation on your image. In the lower histogram the image is a thin peak at the left.
2. Raise **Shadows** until its handle touches the foot of the peak. Stop while **Clipped** is near zero.
3. Lower **Midtones** until the faint parts show in the preview.
4. Choose **Apply**.

To let AfterNight choose the values, press **Auto-stretch linked channels**, the first button beside **Channel**, then
**Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Channel | What to stretch: all colors together, or one alone. |
| Auto-stretch linked channels | Stretches every color the same way, which keeps the color balance. |
| Auto-stretch channels independently | Stretches each color on its own, which evens out a color cast. |
| Shadows | What is below becomes black. Set too high, it erases faint detail. |
| Highlights | What is above becomes white. Leave it at 1 to protect the stars. |
| Midtones | Lower is brighter. |

## Good to know

- Finish the steps that need the unstretched image first: gradient removal, color calibration and noise reduction.
- Stretch once. Undo and try again rather than stretching twice.
- A mask on the image limits the stretch to what it selects.

```figure
images:
  - image: ../../assets/images/processes/stretching/histogram-transformation-before.webp
    alt: The stack before the stretch, black but for the brightest stars.
    label: Before
  - image: ../../assets/images/processes/stretching/histogram-transformation-after.webp
    alt: The same stack after the stretch, a red nebula across a field of stars.
    label: After
```

Credits: the auto-stretch is adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team
free-astro, under GPL-3.0-or-later.

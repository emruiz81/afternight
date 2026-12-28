---
kind: process
menu: Process > Intensity Transformations > Statistical Stretch
search: [stretch, automatic stretch]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A linear master, mono or RGB, after gradient removal and color calibration.
derived: true
---
# Statistical Stretch

Stretches a dark stack by itself: you say how bright the background should be.

```figure
image: ../../assets/images/processes/stretching/statistical-stretch.webp
alt: >-
  The settings of Statistical Stretch: a histogram, Target Median, Linked Stretch, Black Point Sigma, No Black Clipping
  and Normalize Image.
```

1. Open Statistical Stretch on your image. The preview already shows it stretched.
2. Move **Target Median** until the background is as bright as you want.
3. For a color image, try **Linked Stretch** on and off, and keep the one with the better colors.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Target Median | How bright the background becomes. Lower is darker. |
| Linked Stretch | On, all colors get the same stretch, which keeps the color balance. Off, each color gets its own, which evens out a color cast. Off by default. |
| Black Point Sigma | How much of the dark end is cut. Lower gives more contrast and loses more faint detail. |
| No Black Clipping | Makes sure nothing is cut to black. Off by default. |
| Normalize Image | Makes the brightest pixel white. Off by default. |
| Apply Curves Adjustment | Adds a curve that lifts the nebula above the background. |
| Curves Boost | How strong that curve is. Start low. |

The line under **Curves Boost** counts the pixels that turn black. If there are many, raise **Black Point Sigma**.

## Good to know

- Remove the gradient and calibrate the colors first.
- After **Apply**, the preview stretches the image again. Close the task: your image has the first stretch only.
- To set the stretch by hand, use [Histogram Transformation](histogram-transformation.md).

```figure
images:
  - image: ../../assets/images/processes/stretching/statistical-stretch-before.webp
    alt: The stack before the stretch, black but for the brightest stars.
    label: Before
  - image: ../../assets/images/processes/stretching/statistical-stretch-after.webp
    alt: The same stack after the stretch, with the nebula across the field.
    label: After
```

Credits: adapted from the Statistical Stretch of [Seti Astro Suite Pro](https://github.com/setiastro/setiastrosuitepro),
by Franklin Marek, under GPL-3.0.

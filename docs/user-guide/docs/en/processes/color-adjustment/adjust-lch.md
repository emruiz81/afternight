---
kind: process
menu: Process > Adjustments > Lightness/Chroma/Hue
search: [lch, cielab, chroma]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched RGB image after color calibration, whose colors need a last adjustment. A linear image is accepted too,
    and its result is recorded as nonlinear all the same.
derived: false
---
# Lightness/Chroma/Hue

Changes the colors of an image and keeps its brightness as the eye sees it.

```figure
image: ../../assets/images/processes/color-adjustment/adjust-lch.webp
alt: >-
  The settings of Lightness/Chroma/Hue: a histogram with its clipping figures, and the sliders Hue, Chroma and
  Lightness.
```

1. Open Lightness/Chroma/Hue on a stretched color image.
2. Raise **Chroma** a little for stronger colors.
3. Move **Hue** only if the colors lean the wrong way.
4. Choose **Apply**.

It does the same job as [Hue/Saturation/Lightness](adjust-hsl.md), but stronger colors do not look brighter or darker.

## Settings

| Setting | What it does |
| --- | --- |
| Hue | Turns every color. Right moves red toward yellow, left toward magenta. |
| Chroma | Makes the colors stronger or weaker. All the way left is gray. |
| Lightness | Makes the image brighter or darker and keeps its colors. |

## Good to know

- Go slowly: a **Chroma** of 10 is already strong.
- Stronger colors bring out the color noise of the background. A mask keeps the sky as it is.
- Calibrate the colors first. This process does not correct a color cast.

```figure
images:
  - image: ../../assets/images/processes/color-adjustment/adjust-lch-before.webp
    alt: The nebula before the change, with pale colors.
    label: Before
  - image: ../../assets/images/processes/color-adjustment/adjust-lch-after.webp
    alt: The same nebula with stronger colors at the same brightness.
    label: After
```

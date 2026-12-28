---
kind: process
menu: Process > Adjustments > Hue/Saturation/Lightness
search: [hsl, change a color, saturation]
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
# Hue/Saturation/Lightness

Changes the colors of an image: which color, how strong and how light.

```figure
image: ../../assets/images/processes/color-adjustment/adjust-hsl.webp
alt: >-
  The settings of Hue/Saturation/Lightness: a histogram with its clipping figures, and the sliders Hue, Lightness and
  Saturation.
```

1. Open Hue/Saturation/Lightness on a stretched color image.
2. Raise **Saturation** a little for stronger colors.
3. Move **Hue** only if the colors lean the wrong way.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Hue | Turns every color around the color wheel. Right moves red toward yellow, left toward magenta. |
| Lightness | Moves the whole image toward white or black. |
| Saturation | Makes the colors stronger or weaker. All the way left is gray. |

## Good to know

- Go slowly: a **Saturation** of 10 is already strong.
- Stronger colors bring out the color noise of the background. A mask keeps the sky as it is.
- To change one color only, use [Color Saturation](color-saturation.md).
- Calibrate the colors first. This process does not correct a color cast.

```figure
images:
  - image: ../../assets/images/processes/color-adjustment/adjust-hsl-before.webp
    alt: The nebula before the change, with pale colors.
    label: Before
  - image: ../../assets/images/processes/color-adjustment/adjust-hsl-after.webp
    alt: The same nebula with stronger colors.
    label: After
```

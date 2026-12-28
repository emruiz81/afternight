---
kind: process
menu: Process > Color Spaces > Colorize
search: [tint, color a grayscale image]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, or one plane of it, after calibration and color calibration. A linear image is accepted, and its
    result is recorded as nonlinear all the same.
derived: false
---
# Colorize

Gives an image a single color of your choice.

```figure
image: ../../assets/images/processes/color-composition/colorize.webp
alt: >-
  The settings of Colorize: Method, Hue, Saturation and Use lightness.
```

1. Open Colorize on a stretched image.
2. Move **Hue** to the color you want.
3. Lower **Saturation** for a paler color.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Method | **HSV** keeps the detail of bright parts better. **HSI** gives another brightness. |
| Hue | The color, in degrees: 0 is red, 120 green and 240 blue. |
| Saturation | How strong the color is. At 0 the image is gray. |
| Use lightness | Colors a color image from its brightness alone. Check it to get exactly the hue you set. Off by default. |

## Good to know

- A grayscale image becomes a color one.
- If the preview is nearly black, the image is not stretched. Stretch it first.
- A soft mask colors a part of the image only.

```figure
images:
  - image: ../../assets/images/processes/color-composition/colorize-before.webp
    alt: The grayscale image before.
    label: Before
  - image: ../../assets/images/processes/color-composition/colorize-after.webp
    alt: The same image in one color.
    label: After
```

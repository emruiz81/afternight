---
kind: process
menu: Process > Adjustments > Brightness/Contrast
search: [brighten, darken, contrast]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, mono or RGB, whose tones need a small last correction. A linear image is accepted too, and its
    result is recorded as nonlinear all the same.
derived: false
---
# Brightness/Contrast

Makes a stretched image a little brighter or darker, with more or less contrast.

```figure
image: ../../assets/images/processes/color-adjustment/adjust-brightness-contrast.webp
alt: >-
  The settings of Brightness/Contrast: a histogram with its clipping figures, Brightness, Contrast and Channel.
```

1. Open Brightness/Contrast on your image.
2. Move **Brightness** first. Right is brighter.
3. Move **Contrast**. Right makes dark parts darker and bright parts brighter.
4. Choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Brightness | Makes everything brighter or darker by the same amount. |
| Contrast | Spreads the tones apart, or brings them together. |
| Channel | What to change. Leave it at **RGB** for the whole image. |

## Good to know

- Small values are enough: try between -10 and 10.
- Watch **Clipping Low** and **Clipping High** in the histogram. When they rise, detail is turning black or white.
- To make a dark stack visible, stretch it with [Histogram Transformation](../stretching/histogram-transformation.md).

```figure
images:
  - image: ../../assets/images/processes/color-adjustment/adjust-brightness-contrast-before.webp
    alt: The stretched nebula before the change, a little flat.
    label: Before
  - image: ../../assets/images/processes/color-adjustment/adjust-brightness-contrast-after.webp
    alt: The same nebula with a darker sky and more contrast.
    label: After
```

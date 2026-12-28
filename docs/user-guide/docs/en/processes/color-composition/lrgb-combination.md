---
kind: process
menu: Process > Color Spaces > LRGB Combination
search: [add luminance, lrgb]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A color image and a luminance image of one target, registered and cropped alike, and both stretched so that their
    backgrounds have about the same lightness.
derived: false
---
# LRGB Combination

Gives a color image the detail of a luminance image.

```figure
image: ../../assets/images/processes/color-composition/lrgb-combination.webp
alt: >-
  The settings of LRGB Combination: the luminance image, the weight of each channel, and the lightness and saturation of
  the result.
```

1. Stretch both images until their backgrounds look alike. Align them and crop them the same way.
2. Open LRGB Combination on the color image.
3. Choose the luminance image in **Luminance**.
4. Lower **Saturation** if the colors look weak.
5. Choose **Apply**.

## Settings

### Images

| Setting | What it does |
| --- | --- |
| Luminance | The image with the detail. |
| RGB | The image with the color. It is the one that changes. |

### Channel Weights

| Setting | What it does |
| --- | --- |
| Lightness | How much of the luminance to use. At 1, all of it. |
| Red, Green, Blue | Lower one to take some of that color out. |

### Transfer Functions

| Setting | What it does |
| --- | --- |
| Lightness | Lower is brighter. |
| Saturation | Lower gives stronger colors. |

## Good to know

- If the result is too dark or too bright, stretch the luminance again to match the color image.
- Doubled stars or colored edges mean that the two images are not aligned.
- Calibrate the colors first.

```figure
images:
  - image: ../../assets/images/processes/color-composition/lrgb-combination-before.webp
    alt: The color image before, soft and noisy.
    label: Before
  - image: ../../assets/images/processes/color-composition/lrgb-combination-after.webp
    alt: The same image with the detail of the luminance.
    label: After
```

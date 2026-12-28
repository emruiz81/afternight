---
kind: process
menu: Process > Color Spaces > NBRGB Combination
search: [add ha to rgb, hargb, narrowband]
preview: real-time
sequences: false
masks: post-blend
external: none
glance:
  state: >-
    A linear color master and linear narrowband masters of one target, registered and cropped alike, with gradients
    removed and their levels brought together.
derived: false
---
# NBRGB Combination

Adds narrowband detail, such as Ha, to an ordinary color image.

```figure
image: ../../assets/images/processes/color-composition/nbrgb-combination.webp
alt: >-
  The settings of NBRGB Combination: the RGB image and its bandwidth, the narrowband image, the bandwidth and the scale
  of each color, and the limits of the fit.
```

1. Open NBRGB Combination on your color stack, before you stretch it.
2. Choose your Ha stack in **Red**. If you have OIII, choose it in **Green** and **Blue**.
3. Type the **Bandwidth** of each narrowband filter, in nanometers. It is written on the filter.
4. Raise **Scale** for more of the nebula, or lower it for less.
5. Choose **Apply**. The result opens as a new image.

## Settings

| Setting | What it does |
| --- | --- |
| RGB | The color image. It does not change. |
| RGB bandwidth | The width of the red, green and blue filters, in nanometers. |
| Red, Green, Blue | The narrowband image to add to each color, the width of its filter, and how strongly to add it. |
| Reject low, Reject high | Leaves very dark and very bright pixels out of the calculation. Lower **Reject high** if star cores change color. |
| Non Linear rescale | Leave it off for images that are not stretched. Off by default. |

To see one of the narrowband images in the preview, choose **NBr**, **NBg** or **NBb** in **Preview**.

## Good to know

- Align the images and crop them the same way first.
- Remove the gradient of each image first.
- Add Ha a little at a time: a **Scale** near 1 is a good start.
- For a picture from narrowband alone, use [Narrowband Palette Composer](narrowband-palette-composer.md).

```figure
images:
  - image: ../../assets/images/processes/color-composition/nbrgb-combination-before.webp
    alt: The color image before.
    label: Before
  - image: ../../assets/images/processes/color-composition/nbrgb-combination-after.webp
    alt: The same image with the Ha regions stronger.
    label: After
```

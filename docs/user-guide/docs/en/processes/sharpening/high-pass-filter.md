---
kind: process
menu: Process > Details > High Pass
search: [high pass filter, sharpen, detail layer]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched copy of an image after noise reduction, from which you want a detail layer to blend with the image
    afterward.
derived: false
---
# High Pass

Turns the image into a gray layer that holds only its fine detail.

```figure
image: ../../assets/images/processes/sharpening/high-pass-filter.webp
alt: >-
  The settings of High Pass: the Radius slider.
```

1. Duplicate your image, and open High Pass on the duplicate.
2. Lower **Radius** until only the detail you want is left.
3. Choose **Apply**.
4. Lay the gray layer over your image with [Image Blend](../analysis/image-blend.md) to sharpen it.

## Settings

| Setting | What it does |
| --- | --- |
| Radius | The size of the detail to keep, in pixels. Lower keeps only the finest. |

## Good to know

- It does not sharpen by itself. For that in one step, use [Unsharp Mask](unsharp-mask.md).
- Reduce the noise first: noise counts as fine detail.

```figure
images:
  - image: ../../assets/images/processes/sharpening/high-pass-filter-before.webp
    alt: The image before.
    label: Before
  - image: ../../assets/images/processes/sharpening/high-pass-filter-after.webp
    alt: The gray layer with its fine detail.
    label: After
```

---
kind: process
menu: Process > Mask Generation > Range Selection
search: [range mask, luminance mask, mask from brightness]
preview: real-time
sequences: true
masks: none
external: none
glance:
  state: >-
    Any image whose structures of interest sit at known values, most often a stretched image, from which a mask for
    later work is wanted.
derived: false
---
# Range Selection

Makes a mask from the brightness of an image: of the nebula, or of the sky.

```figure
image: ../../assets/images/processes/masking/range-selection.webp
alt: >-
  The settings of Range Selection: Lower limit, Upper limit, Link Range Limits, Fuzziness, Smoothness, Screening,
  Lightness and Invert.
```

1. Open Range Selection on a stretched image.
2. Raise **Lower limit** until the sky turns black. What stays white is selected.
3. Raise **Smoothness** to about 5 for soft edges.
4. Choose **OK**. The mask opens as a new image.
5. On the image to protect, choose **Image > Mask > Select Mask** and pick the mask.

White is where the next process works. Check **Invert** to swap the two.

## Settings

| Setting | What it does |
| --- | --- |
| Lower limit | What is darker turns black. |
| Upper limit | What is brighter turns black. |
| Link Range Limits | Moves both limits together. Off by default. |
| Fuzziness | Makes the change from white to black gradual. |
| Smoothness | Blurs the mask, in pixels. |
| Screening | Keeps the brightness of the image inside the mask. Off by default. |
| Lightness | Makes one gray mask from a color image. On by default. |
| Invert | Swaps black and white. Off by default. |

## Good to know

- Use a stretched image. In one that is not, almost everything is close to black.
- For the stars alone, use [Star Mask](../star-operations/star-mask.md). To paint a mask, use [Mask
  Drawing](mask-drawing.md).

```figure
images:
  - image: ../../assets/images/processes/masking/range-selection-before.webp
    alt: The image before.
    label: Before
  - image: ../../assets/images/processes/masking/range-selection-after.webp
    alt: The mask made from it, white on the nebula.
    label: After
```

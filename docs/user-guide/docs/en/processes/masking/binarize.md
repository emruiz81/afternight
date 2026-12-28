---
kind: process
menu: Process > Intensity Transformations > Binarize
search: [threshold, black and white]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A duplicate, a mask or a classification image whose cutoff you know. The threshold works the same on linear and
    stretched data.
derived: false
---
# Binarize

Turns an image black and white, with nothing between.

```figure
image: ../../assets/images/processes/masking/binarize.webp
alt: >-
  The settings of Binarize: Selection, and the thresholds RGB/K, Green and Blue.
```

1. Open Binarize on your image, or better on a duplicate of it.
2. Move **RGB/K** until what you want is white and the rest is black.
3. Choose **Apply**.

Use it to give a soft mask a hard edge.

## Settings

| Setting | What it does |
| --- | --- |
| Selection | One threshold for all colors, or one for each. |
| RGB/K | What is as bright as this, or brighter, turns white. Higher leaves less white. |
| Green, Blue | The thresholds of green and blue, when each color has its own. |

## Good to know

- A color image can end up with pure red, green or blue spots. For a mask, convert the duplicate to grayscale first.
- If some parts stay gray, a mask is on the image. Turn it off and apply again.
- To make a mask from a range of tones, use [Range Selection](range-selection.md).

```figure
images:
  - image: ../../assets/images/processes/masking/binarize-before.webp
    alt: The image before, with all its gray levels.
    label: Before
  - image: ../../assets/images/processes/masking/binarize-after.webp
    alt: The same image after, in black and white only.
    label: After
```

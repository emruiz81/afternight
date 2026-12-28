---
kind: process
menu: Process > Morphology > Morphological Transformation
search: [erode, dilate, shrink stars, grow a mask]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A mask, or a duplicate of an image, whose bright or dark structures must grow, shrink or be cleaned, linear or
    stretched.
derived: false
---
# Morphological Transformation

Makes bright areas smaller or larger: stars, or the white part of a mask.

```figure
image: ../../assets/images/processes/masking/morphological-transformation.webp
alt: >-
  The settings of Morphological Transformation: Operator, Iterations, Amount, Selection, Size, the grid with its
  buttons, and Channel.
```

1. Open Morphological Transformation on your image or mask.
2. In **Operator**, choose **Erosion (Minimum)** to shrink bright areas, or **Dilation (Maximum)** to grow them.
3. Choose **Circular structure**. For a stronger effect, choose a larger **Size** first.
4. Lower **Amount** if the effect is too strong, and choose **Apply**.

## Settings

| Setting | What it does |
| --- | --- |
| Operator | Erosion shrinks bright areas, dilation grows them. An opening removes small bright specks, a closing fills small dark gaps. |
| Iterations | Repeats the effect. |
| Amount | How much of the effect to keep. |
| Selection | With **Morphological Selection**: 0 shrinks, 1 grows, 0.5 is between. |
| Size | How far the effect reaches. |
| Clear grid, Fill grid, Invert | Changes the whole grid at once. Click a cell to change it alone. |
| Circular structure, Diamond structure, Cross structure, Diagonal structure | Draws a shape in the grid. |
| Channel | What to change. |

## Good to know

- To make the stars of a picture smaller, use [Star Reduction](../star-operations/star-reduction.md) instead.
- After you change **Size**, choose the shape again.
- If the result has gray edges, set **Amount** to 1.

```figure
images:
  - image: ../../assets/images/processes/masking/morphological-transformation-before.webp
    alt: The mask before.
    label: Before
  - image: ../../assets/images/processes/masking/morphological-transformation-after.webp
    alt: The same mask with its white areas changed.
    label: After
```

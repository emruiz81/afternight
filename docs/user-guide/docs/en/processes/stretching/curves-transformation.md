---
kind: process
menu: Process > Intensity Transformations > Curves Transformation
search: [curves, contrast curve, s curve]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A stretched image, mono or RGB, ready for its contrast, saturation or color balance to be finished. A gentle first
    stretch is possible, but nothing here is derived from the image's statistics.
derived: false
---
# Curves Transformation

Changes brightness, contrast or color with a curve you draw.

```figure
image: ../../assets/images/processes/stretching/curves-transformation.webp
alt: >-
  The settings of Curves Transformation: the curve over the histogram of the image, Show guide, Show histogram,
  Interpolation and Channel.
```

1. Open Curves Transformation on a stretched image.
2. Drag a point of the line up to brighten those tones, or down to darken them. The left of the plot is the dark part of
   the image, the right the bright part.
3. Click the line where it must stay as it is. The new point holds it.
4. Choose **Apply**.

Right-click a point to remove it. For more contrast, draw a gentle S: a little down at the left and a little up at the
right.

## Settings

| Setting | What it does |
| --- | --- |
| Show guide | Shows the straight line of an unchanged image. On by default. |
| Show histogram | Shows the image's histogram behind the curve. On by default. |
| Interpolation | How the line bends between points. **Cubic** is the smoothest. **Monotone Cubic** never swings past a point. |
| Channel | What the curve changes. **RGB** is the whole image. |

Useful choices of **Channel**:

| To change | Choose |
| --- | --- |
| Brightness and contrast | **RGB** |
| Brightness, with less effect on the colors | **CIE L* (Lightness)** |
| How strong the colors are | **HSL Saturation** or **CIE c\*** |
| One color | **Red**, **Green** or **Blue** |

## Good to know

- Small moves are enough. A steep line brings out noise, a flat one loses detail.
- **Apply** clears the curve, and the history does not keep its points. Duplicate the image first if you want to compare
  two curves.
- A mask limits the curve to what it selects: the nebula and not the sky, for example.

```figure
images:
  - image: ../../assets/images/processes/stretching/curves-transformation-before.webp
    alt: The stretched nebula before the curve, a little flat.
    label: Before
  - image: ../../assets/images/processes/stretching/curves-transformation-after.webp
    alt: The same nebula after a gentle S curve, with more contrast.
    label: After
```

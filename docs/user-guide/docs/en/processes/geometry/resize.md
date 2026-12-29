---
kind: process
menu: Process > Geometry > Resize
search: [scale, make smaller, change size, enlarge]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    Any image: a calibrated, registered linear image for a resize you will measure, or a duplicate of a finished picture
    for its display size.
derived: false
---
# Resize

Makes the image larger or smaller, to the size in pixels you choose.

```figure
image: ../../assets/images/processes/geometry/resize.webp
alt: >-
  The settings of Resize: the original and the new width and height, their percentages, Keep aspect ratio,
  Interpolation, and the image's current and new size in memory.
```

1. Open Resize on your image.
2. Type the new **Width** or **Height** under **Target Px**, or a percentage under **% Adjust**. The other side follows.
3. Choose **OK**.

On a sequence, every frame gets the same size.

## Settings

| Setting | What it does |
| --- | --- |
| Original Px | Shows the size of the image now. |
| Width, Height | The new size, in pixels or as a percentage. |
| Keep aspect ratio | Changes both sides together. On by default. |
| Interpolation | How the new pixels are computed. Auto suits most images. If stars get dark rings, choose **Bilinear**. |
| Current Size, New Size | Shows the memory the image takes before and after. |

## Good to know

- Enlarging adds no detail. It only makes the image heavier to work on.
- Resize once, from the full-size image. Each resize softens the picture a little.
- To go back to the full size, use Undo. Resizing back does not restore the detail.
- To reduce noise by joining pixels, use [Integer Resample](integer-resample.md).
- Debayer a raw color frame first.

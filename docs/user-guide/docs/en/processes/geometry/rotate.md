---
kind: process
menu: Process > Geometry > Rotate
search: [turn, straighten]
preview: static
sequences: true
masks: none
external: none
glance:
  state: >-
    Any image, preferably debayered, whose framing needs a turn other than a quarter or a half turn.
derived: false
---
# Rotate

Turns the image by any angle, and can crop the result.

```figure
image: ../../assets/images/processes/geometry/rotate.webp
alt: >-
  The settings of Rotate: Rotation Angle with its slider, Resize image, Interpolation, and the Crop section with the
  position and the size of the rectangle.
```

1. Open Rotate on your image.
2. Type the **Rotation Angle**. A positive angle turns the image clockwise. The view shows it turned.
3. Check **Resize image** to keep the corners.
4. Check **Crop** and drag the frame to leave out the black corners.
5. Choose **OK**.

## Settings

| Setting | What it does |
| --- | --- |
| Rotation Angle | The turn, in degrees. |
| Resize image | Makes the picture larger, so no corner is cut. Off by default. |
| Interpolation | How the new pixels are computed. Leave it at Auto. If stars get dark rings, choose **Bilinear**. |
| Crop | Keeps only the part inside the frame. Off by default. |
| Pos X, Pos Y, Width, Height | The place and the size of the frame, in pixels. |
| Current Size, New Size | Shows the memory the image takes before and after. |

## Good to know

- For a quarter or a half turn, use **Image > Fast Geometry** instead: it loses nothing.
- Turn the image once. Each turn softens it a little, and turning back does not restore it.
- Debayer a raw color frame first.
- If you need exact coordinates near the corners, run [Plate Solve](../registration-alignment/plate-solving.md) again.

```figure
images:
  - image: ../../assets/images/processes/geometry/rotate-before.webp
    alt: The nebula turned 10 degrees, with black corners and the crop frame drawn over it.
    label: Before
  - image: ../../assets/images/processes/geometry/rotate-after.webp
    alt: The turned nebula after the crop, with no black corner.
    label: After
```

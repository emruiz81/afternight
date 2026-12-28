---
kind: process
menu: Process > Geometry > Crop
search: [cut, remove borders, trim edges]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    Any image, linear or not: a stacked master whose edges registration left ragged, or a finished picture to frame
    for export.
derived: false
---
# Crop

Cuts the image to a rectangle.

```figure
image: ../../assets/images/processes/geometry/crop.webp
alt: >-
  The settings of Crop: Pos X, Pos Y, Width and Height, the New Selection button, and the image's current and new size
  in memory.
```

1. Open Crop on your image.
2. Choose **New Selection** and drag a rectangle on the image. Drag its edges to adjust it.
3. Choose **OK**.

The rest of the image is removed. ++ctrl+z++ brings it back. On a sequence, every frame is cut the same way.

## Settings

| Setting | What it does |
| --- | --- |
| Pos X, Pos Y | The top-left corner of the rectangle, in pixels. |
| Width, Height | The size of the result, in pixels. |
| New Selection | Draws the rectangle with the mouse. |
| Current Size, New Size | Shows the memory the image takes before and after. |

## Good to know

- Crop the ragged edges of a stack before you remove its gradient.
- A plate solution stays valid after a crop.
- **OK** is gray while the rectangle is the whole image.

```figure
images:
  - image: ../../assets/images/processes/geometry/crop-before.webp
    alt: The whole picture of a nebula, with a frame around its middle.
    label: Before
  - image: ../../assets/images/processes/geometry/crop-after.webp
    alt: The part that was inside the frame, filling the view.
    label: After
```

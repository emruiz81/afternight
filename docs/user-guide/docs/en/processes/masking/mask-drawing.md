---
kind: process
menu: Process > Mask Generation > Mask Drawing
search: [paint a mask, draw a mask, brush]
preview: real-time
sequences: true
masks: none
external: none
glance:
  state: >-
    Any image the mask is for, linear or stretched, shown under a display that lets you see the structures you outline.
derived: false
---
# Mask Drawing

Paints a mask by hand, over your image.

```figure
image: ../../assets/images/processes/masking/mask-drawing.webp
alt: >-
  The settings of Mask Drawing: the six tools, with Shape chosen, and the settings of the brush.
```

1. Open Mask Drawing on the image the mask is for.
2. Drag over the image to paint. What you paint turns red.
3. For a large area, choose **Shape**, pick an **Ellipse** or a **Polygon**, raise **Feather** for a soft edge, and draw
   it.
4. Choose **OK**. The mask opens as a new image.
5. On the image to protect, choose **Image > Mask > Select Mask** and pick the mask.

The painted part is where the next process works.

## Settings

### Tools

| Setting | What it does |
| --- | --- |
| Brush, Eraser | Paints, or takes paint away. |
| Shape | Draws a shape. For a polygon, click each corner and double-click the last one. |
| Edit | Moves, resizes and turns the shapes you drew. |
| Fill | Fills the area you click. |
| Gradient | Drag to make a soft change from one side to the other. |
| Undo, Redo, Clear | Takes back a step, does it again, or starts over. |

### Brush and shapes

| Setting | What it does |
| --- | --- |
| Tip Shape, Size | The form and the width of the brush. The keys `[` and `]` change the size. |
| Hardness | Lower gives a softer edge. |
| Opacity, Flow | Lower paints more weakly. |
| Spacing, Stabilization | How dense a stroke is, and how much it smooths a shaky hand. |
| Blend Mode | How new paint joins what is there. |
| Shape, Feather | The shape to draw, and how soft its edge is. |
| Filled | Fills the shape. Unchecked, only its outline is drawn. On by default. |

### Mask

| Setting | What it does |
| --- | --- |
| Mask View | The color the mask is shown in. **Grayscale** shows the mask itself. |
| Import Mask... | Starts from a file. It replaces what you painted. |
| Export Mask... | Saves the mask to a file. |

## Good to know

- Closing the page without **OK** discards the drawing.
- The size of the brush is in pixels of the image. Zoom in for fine work.
- To make a mask from brightness, use [Range Selection](range-selection.md). For the stars, use [Star
  Mask](../star-operations/star-mask.md).

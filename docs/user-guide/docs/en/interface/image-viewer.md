---
kind: interface
menu: Image > View
search: [autostretch, black image, image is black, dark image, zoom, linear image, screen stretch, full screen, lens, pixel value]
---
# View an image

Zoom, make a dark image visible, and look at single pixels. Nothing here changes the image.

```figure
image: ../assets/images/interface/image-viewer.webp
alt: >-
  A picture of a nebula shown with Autostretch, with the toolbar over its lower edge: the zoom buttons, the channel,
  Linear and Autostretch, a gear, a star and three dots.
```

## See a linear image

A new stack is linear and looks black, but your data is there. Choose **Autostretch** in the toolbar under the image.
Choose **Linear** to see the image as it is.

The saved file still looks black in other programs. To make the change real, use a process such as
[Histogram Transformation](../processes/stretching/histogram-transformation.md).

## Zoom and move

- Turn the mouse wheel to zoom. Drag with the middle button to move.
- Press ++f11++ to give the image the whole window, and again to go back.

| In the toolbar | What it does |
| --- | --- |
| **Fit To Window** | Shows the whole image. |
| **Zoom Out**, **Zoom In** | Makes the picture smaller or larger. |
| **Zoom 100%** | Shows every pixel. Judge noise and sharpness here. |
| **Maximize image view** | The same as ++f11++. |
| **View Channel** | Shows one color, or the lightness, in gray. |
| **Display Mode** | **Linear** or **Autostretch**. |
| **Autostretch Settings** | How strong Autostretch is. |
| **Show Astrometry** | Shows the [grid and the names](astrometry-overlays.md) over a plate-solved image. |
| **More** | The menu of the image. A right-click on the picture opens it too. |

## Read a pixel

Hold the left button on the picture. A lens shows that part enlarged, with the position and the values. In
**Autostretch**, the values are those of the stretched picture: choose **Linear** first to read the real ones.

## Adjust Autostretch

Choose the gear in the toolbar.

| Setting | What it does |
| --- | --- |
| Target Background | How bright the sky is. |
| Shadows Clipping | How dark the darkest parts are. Further from zero keeps more faint detail. |
| Linked channels | On, the colors are the real ones. Off, each color is stretched alone, which hides a color cast. |
| Saturation, Brightness, Contrast | Changes the look further. |
| Apply Stretch | Changes the image itself, after a question. ++ctrl+z++ takes it back. |

## Good to know

- After [Color Calibration](../processes/color-calibration/color-calibration.md), check **Linked channels**. Without it
  you hardly see the change.
- If the wheel does not zoom, **Hold Ctrl key to zoom with mouse wheel** is on in the [settings](settings-dialog.md).

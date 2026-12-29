---
kind: interface
search: [grid, object names, coordinates, overlay, star names, equatorial grid]
---
# Astrometry overlays

Shows a grid of coordinates and the names of objects over your image, while you work.

```figure
image: ../assets/images/interface/astrometry-overlays.webp
alt: >-
  A picture of a nebula with a grid of coordinates and the names of objects over it, and the Astrometry part of the
  column at the right with its five buttons.
```

1. [Plate-solve](../processes/registration-alignment/plate-solving.md) your image, if it is not solved yet.
2. At the right of the image, under **Astrometry**, click what you want to see.
3. Click **Show Astrometry**, the star in the toolbar under the image, to hide everything and to show it again.

They are never part of the image. To save a picture with the names, use [Annotate Image](annotate-image.md).

## What you can show

| Button | Key | What it draws |
| --- | --- | --- |
| **Grid** | ++ctrl+1++ | Lines of right ascension and declination. |
| **Annotations** | ++ctrl+2++ | Galaxies, nebulae and clusters, with their names. |
| **Star labels** | ++ctrl+3++ | The names of the bright stars. |
| **Detected stars** | ++ctrl+4++ | The stars that the plate solve found. |
| **SIP map** | ++ctrl+5++ | Arrows that show how your optics bend the image. They are much longer than the real shift: the largest one is written in the corner. |

The keys work after you click the image, while **Show Astrometry** is on.

## Change how they look

Choose **Astrometry Settings**, the small button at the top right of **Astrometry**.

| Choice | What it does |
| --- | --- |
| **Level of Detail** | How many objects and stars are named. |
| **Labels** | The catalog name, the common name, or both. |
| **Palette** | The colors. |
| **Text Size** | The size of the names. |

## Good to know

- Zoom in to see the names of smaller objects.
- Point at the image to read the coordinates at the bottom of the window.
- If a name is not on its object, the plate solution is wrong. Solve the image again.
- If the buttons are missing, the image is not solved, or it is a sequence.

Credits: NGC 2000.0 by R. W. Sinnott, from CDS/VizieR, and the HYG Database 4.2 by Astronexus, CC BY-SA 4.0.

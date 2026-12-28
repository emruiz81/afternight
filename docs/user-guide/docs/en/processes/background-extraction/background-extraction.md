---
kind: process
menu: Process > Background Modelization > Background Extraction
search: [remove gradient, light pollution, flatten background]
preview: static
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated, stacked and cropped linear master, before color calibration and the stretch.
derived: true
---
# Background Extraction

Removes the uneven glow of light pollution or moonlight, from points of empty sky that you choose.

```figure
image: ../../assets/images/processes/background-extraction/background-extraction.webp
alt: >-
  The settings of Background Extraction: the grid of samples and its tolerance, the interpolation method, the
  correction, and the output of the background model.
```

1. Open Background Extraction on your stack, before you stretch it.
2. Choose **Generate Samples**. Small yellow squares appear over the sky.
3. Right-click every square on a nebula, a galaxy or a bright star to remove it. Click empty sky to add one.
4. Choose **Preview**, and set **Preview Display** to **Gradient model**. It must show a smooth glow, with no trace of
   your object.
5. Choose **Apply**.

To have AfterNight do it all by itself, use [Auto Gradient Removal](auto-gradient-removal.md).

## Settings

| Setting | What it does |
| --- | --- |
| Samples per Line | How many squares the grid has across the image. |
| Grid Tolerance | How bright a place may be and still get a square. Lower it if squares land on the nebula. |
| Generate Samples | Places the grid. It replaces the squares you have. |
| Clear Samples | Removes every square. |
| Interpolation Method | **RBF** follows a glow that bends. **Polynomial** makes a simpler surface, good for a plain gradient. |
| Smoothing | With **RBF**, higher makes a smoother model. |
| Degree Order | With **Polynomial**, how much the surface may bend. Start with 1 or 2. |
| Correction | **Subtraction** removes a glow. **Division** corrects dark corners. |
| Output Background Model | Also opens the glow that was removed, as an image. Off by default. |
| Add dither | Avoids faint bands in the result. Off by default. |

## Good to know

- Crop the ragged edges of the stack first.
- A few well-placed squares work better than many. Keep them off everything that is not empty sky.
- In a field full of faint nebula, use **Polynomial** with a **Degree Order** of 1.
- On a sequence, the same squares serve every frame.

```figure
images:
  - image: ../../assets/images/processes/background-extraction/background-extraction-before.webp
    alt: The stack before, with a glow across one side.
    label: Before
  - image: ../../assets/images/processes/background-extraction/background-extraction-after.webp
    alt: The same stack with an even, dark background.
    label: After
```

Credits: adapted from [Siril](https://gitlab.com/free-astro/siril), by Francois Meyer and team free-astro, under
GPL-3.0-or-later.

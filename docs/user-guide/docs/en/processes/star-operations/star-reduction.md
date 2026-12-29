---
kind: process
menu: Process > Star Processing > Star Reduction
search: [smaller stars, reduce stars, shrink stars]
preview: real-time
sequences: true
masks: post-blend
external: Optional StarNet2 2.5.3 or newer, to generate the starless image
glance:
  state: >-
    A stretched master, with a starless image made from it at the same stage of processing.
derived: true
---
# Star Reduction

Makes the stars smaller, so the nebula or the galaxy stands out.

```figure
image: ../../assets/images/processes/star-operations/star-reduction.webp
alt: >-
  The settings of Star Reduction: the reduction method with its mode and iterations, and the images to create.
```

1. Open Star Reduction on a stretched image.
2. Choose **Generate starless view** and run Starnet++. The image without stars is chosen for you.
3. Raise **Iterations** for smaller stars.
4. If faint stars vanish, choose **Initialize small star protection**.
5. Choose **OK**. The result opens as a new image.

It needs an image without stars to work from. If you have one already, choose it in **Starless image**.

## Settings

| Setting | What it does |
| --- | --- |
| Starless image | The same image without its stars. |
| Generator | The process that removes the stars. |
| Generate starless view | Opens that process. |
| Initialize small star protection | Makes a mask that keeps the small stars. |
| Enable small star protection | Uses that mask. Off by default. |
| Reduction method | **Star Method** suits most images. **Halo Method** reduces the glow around stars. **Lightness Method** is gentler on bright parts. |
| Stretch factor | With **Transfer Method** and **Halo Method**: lower gives smaller stars. |
| Mode | How strong the effect is. |
| Iterations | Repeats the effect. |

### Output

| Setting | What it does |
| --- | --- |
| Reduce stars on target image | Changes your image. Off by default. |
| Create new star-reduced image | Opens the result as a new image. On by default. |
| Image id | The name of the new image. |
| Create reduced-stars-only image | Also opens what was taken away. On by default. |
| Enable reverse stretch | Takes those stars out in another way. Off by default. |
| Stars id | The name of that image. |

## Good to know

- Make the starless image from this very image, after the stretch. One that is cropped or stretched differently gives a
  wrong result.
- Look at the starless image at 100 %. Any nebula it lost is reduced like a star.
- Keep **Stretch factor** below 0.5. Above it, stars grow.
- If bright stars lose their color, use **Lightness Method** with **Mode** at **Soft**.

```figure
images:
  - image: ../../assets/images/processes/star-operations/star-reduction-before.webp
    alt: The image before, with many bright stars.
    label: Before
  - image: ../../assets/images/processes/star-operations/star-reduction-after.webp
    alt: The same image with smaller stars.
    label: After
```

Credits: adapted from [StarReduction](https://cosmicphotons.com/scripts/), by Mike Cranfield of Cosmic Photons with
methods by Bill Blanshan, under GPL-3.0.

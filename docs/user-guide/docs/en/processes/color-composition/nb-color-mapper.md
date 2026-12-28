---
kind: process
menu: Process > Color Spaces > NB Color Mapper
search: [narrowband, sho, hoo, map narrowband to color]
preview: real-time
sequences: false
masks: post-blend
external: none
glance:
  state: >-
    Registered linear narrowband masters of one target, cropped alike, with gradients removed and their levels brought
    together.
derived: true
---
# NB Color Mapper

Makes a color image from narrowband stacks, each in a color you choose.

```figure
image: ../../assets/images/processes/color-composition/nb-color-mapper.webp
alt: >-
  The settings of NB Color Mapper: Midtones and Blackpoint, and the list of layers with Add and Remove.
```

1. Open your stacks. Make the first one active and open NB Color Mapper.
2. Raise **Blackpoint** and lower **Midtones** until the nebula shows.
3. Drag in the wheel to choose the color.
4. Choose **Add**, choose the next stack in **Image**, and give it its own stretch and color.
5. Choose **Apply**. The color image opens as a new one.

Your stacks do not change.

## Settings

Click a layer in the list to change its settings.

| Setting | What it does |
| --- | --- |
| Midtones, Blackpoint | Stretches the layer. |
| Add, Remove | Adds a layer, or removes the selected one. |
| Image | The stack of the layer. |
| Include layer | Shows the layer in the result. On by default. |
| Hue | The color, in degrees: 0 is red, 120 green and 240 blue. |
| Saturation | How strong the color is. |

### Modifier

A layer can be changed by another one before it is colored.

| Setting | What it does |
| --- | --- |
| Mode | What the other layer does: **Add**, **Multiply** or **Boost**. |
| With layer | The other layer. |
| Factor | How strong the change is. |
| Invert modifier | Uses the dark parts of the other layer. Off by default. |
| Median offset | Leaves out the background of the other layer. Off by default. |

### Background and output

| Setting | What it does |
| --- | --- |
| Enable | Makes the background a neutral gray. Off by default. |
| Rescale high | Uses the full range up to white. Off by default. |
| Lower sigma, Upper sigma | What counts as background. |
| STF target | How bright the background becomes when the result is stretched. |
| Preview STF | Stretches the preview only. |
| Apply STF to combined output | Stretches the result too. |
| Create colorized layer images | Also opens each layer in its color. Off by default. |

## Good to know

- Align the stacks and crop them the same way first.
- For Ha and OIII, start with a **Hue** of 0 and 180, and a **Saturation** of 1.
- To adjust one layer, uncheck **Include layer** on the others for a moment.
- **Apply** resets the selected layer. Note its values if you want them again.
- For ready-made colors, use [Narrowband Palette Composer](narrowband-palette-composer.md).

```figure
images:
  - image: ../../assets/images/processes/color-composition/nb-color-mapper-before.webp
    alt: The first stack, in gray.
    label: Before
  - image: ../../assets/images/processes/color-composition/nb-color-mapper-after.webp
    alt: The color image made from the layers.
    label: After
```

Credits: adapted from [NBColorMapper](https://cosmicphotons.com/scripts/), by Mike Cranfield of Cosmic Photons, under
GPL-3.0.

---
kind: process
menu: Process > Multiscale > Multiscale Linear Transform
search: [wavelets, mlt, sharpen, reduce noise]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    A calibrated and stacked linear master, after gradient removal and color calibration, for noise reduction by scale.
    Detail work by scale suits a stretched image too.
derived: false
---
# Multiscale Linear Transform

Splits the image by size of detail, so you can sharpen or smooth each size on its own.

```figure
image: ../../assets/images/processes/multiscale/multiscale-linear.webp
alt: >-
  The settings of Multiscale Linear Transform: the linear mask, the k-sigma thresholding and the deringing of a layer.
```

The table lists the layers. Layer 1 holds the finest detail and most of the noise. Each layer after it holds larger
structures.

To reduce noise in a stack:

1. Open Multiscale Linear Transform and zoom to 100 %.
2. Click Layer 1. Check **Noise Reduction** and raise **Threshold (σ)** until the grain fades.
3. Do the same on Layer 2, with a lower threshold.
4. Choose **Apply**.

To sharpen a stretched image, click Layer 2 or 3 and raise **Bias** to about 0.05.

## Settings

### Layers

| Setting | What it does |
| --- | --- |
| Algorithm | How the image is split. The default suits most images. |
| Detail Layers | How many layers there are. |
| Layer Spacing, Linear Scale | How the sizes grow from one layer to the next. |
| Scaling Function | How soft the split is, with **Starlet Transform**. |
| Amount | How much of the whole effect to keep. |
| Enable All, Disable All, Reset Biases | Turns every layer on or off, or clears the sharpening of all of them. |
| Channel | What to change. |

### Selected layer

| Setting | What it does |
| --- | --- |
| Enabled | Uncheck it to remove the layer from the image. On by default. |
| Bias | Above 0 sharpens the layer, below 0 softens it. Small values are enough. |
| Noise Reduction | Removes the grain of this size. Off by default. |
| Threshold (σ) | How strong that is. |
| Amount, Iterations | How much of it to keep, and how often to repeat it. |
| Copy to All, Reset Layer | Gives every layer the same settings, or clears those of this one. |

### Noise in all layers

| Setting | What it does |
| --- | --- |
| k-Sigma Thresholding | Removes the grain of every layer at once. Off by default. |
| Threshold (k) | How strong that is. |
| Soft Threshold | Gives a smoother result. On by default. |
| Use MRS | Measures the noise more carefully. Off by default. |
| Linear Mask | Cleans the dark parts and spares the bright ones. Off by default. |
| Amplification, Smoothness | How wide and how soft that mask is. |
| Inverted | Uncheck it to clean the bright parts instead. On by default. |

### Rings and range

| Setting | What it does |
| --- | --- |
| Deringing | Reduces rings around stars after sharpening. Off by default. |
| Dark, Bright | How much of the dark and of the bright rings goes. |
| Output Deringing Maps | Also opens what was removed, as images. Off by default. |
| Mode, Breakpoint | Brightens the largest structures. Leave it at **None** before the stretch. |
| Low Range, High Range | Makes room at the dark and the bright end, if detail is cut there. |

## Good to know

- Reduce noise before the stretch, and sharpen after it.
- To see what a layer holds, uncheck it and look at what disappears.

```figure
images:
  - image: ../../assets/images/processes/noise-reduction/noise-crop-before.webp
    alt: The image before.
    label: Before
  - image: ../../assets/images/processes/multiscale/multiscale-linear-after.webp
    alt: The same image with less noise.
    label: After
```

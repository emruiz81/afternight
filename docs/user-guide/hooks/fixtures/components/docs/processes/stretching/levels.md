---
kind: process
menu: Process > Stretching > Levels
preview: real-time
sequences: true
masks: post-blend
external: none
glance: {state: A linear master after its color work.}
derived: true
---
# Levels

Sets where black, the middle and white fall.

```figure
image: ../../assets/window.png
alt: The Levels window, its controls on the left and the curve above the preview on the right.
pins:
  - {n: 1, x: 15, y: 20}
  - {n: 2, x: 22.5, y: 89}
```

1. Lower **Midpoint** (1) until the faint signal shows and the background stays dark.
2. Choose **Apply** (2).

## Settings

| Setting | What it does |
| --- | --- |
| Black point | Higher maps more samples to black. Default **0.00**. |
| Midpoint | Lower brightens the middle of the range. |
| Channel | **RGB** moves the three channels together. |

### Clipping

| Setting | What it does |
| --- | --- |
| Clip highlights | Shows clipped highlights in the preview. On by default. |

```figure
images:
  - image: ../../assets/before.png
    alt: The linear master, almost black with a few stars.
    label: Before
  - image: ../../assets/after.png
    alt: The stretched master, the disc of the object visible.
    label: After
```

## Good to know

- Remove gradients first: a stretch makes them harder to remove.
- [Soft Stretch](soft-stretch.md) is a gentler curve for the same step.

Credits: a made-up process, by nobody.

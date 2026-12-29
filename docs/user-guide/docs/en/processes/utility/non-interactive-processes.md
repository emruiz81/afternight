---
kind: process
menu:
  - Image > Actions
  - Image > Extract Channel
  - Image > Convert Format
  - Image > Fast Geometry
  - Image > Mask
  - Image > Sequence
  - Process > Adjustments
search: [flip, mirror, rotate 90, convert to grayscale, grayscale, invert, split channels, extract channel, 16-bit,
  32-bit, one-click commands, instant commands]
preview: none
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    Any image or sequence, linear or not. Channels, components and pixel types are data management and no substitute for
    calibration. A mirror or a turn belongs before the plate solve.
derived: false
---
# One-click commands

Commands that act on the active image as soon as you choose them.

```figure
image: ../../assets/images/processes/utility/non-interactive-processes.webp
alt: >-
  The Image menu open over a color image, with its Convert Format submenu and the number formats it offers.
```

1. Click the image to change.
2. Press ++alt++ to show the menu bar, and choose the command from **Image** or **Process**. Most of them are also in
   the menu you get when you right-click the image.
3. Press ++ctrl+z++ to take a change back.

## Settings

These commands have no settings.

### Change the image

| Command | What it does |
| --- | --- |
| **Image > Fast Geometry > Horizontal Mirror**, **Vertical Mirror** | Flips the image left to right, or top to bottom. |
| **Image > Fast Geometry > Rotate 180º**, **Rotate 90º Left**, **Rotate 90º Right** | Turns the image and loses nothing. |
| **Process > Adjustments > Negative Transformation** | Makes dark bright and bright dark. |
| **Process > Adjustments > Convert to RGB** | Makes a color image of a gray one. It still looks gray. |
| **Process > Adjustments > Convert to Grayscale** | Removes the color. |
| **Image > Actions > Rename** | Gives the image another name. |

### Make a new image

| Command | What it does |
| --- | --- |
| **Image > Actions > Duplicate** | Opens a copy. |
| **Image > Extract Channel** | Opens red, green, blue or another part of the image as a gray one: **CIE L\*** is its lightness, for example. |
| **Image > Convert Format** | Opens a copy in another number format. Use **Convert to 32 bit float** to work on an image, and **Convert to unsigned 16 bit** for a program that needs it. |

### Sequences

| Command | What it does |
| --- | --- |
| **Image > Sequence > Extract Frame** | Opens the frame you see as an image. |
| **Image > Sequence > Convert to SER**, **Convert to Image List** | Changes how the frames are stored: one file, or one file for each. |
| **Image > Sequence > Export...** | Saves the sequence as a video or as another file. |

## Good to know

- Mirror or turn an image before you plate solve it.
- To copy a range of frames, use [Extract Sequence](extract-sequence.md).
- **Image > Mask** chooses, removes, inverts and shows the mask of an image. See [Masks](../../interface/masks.md).

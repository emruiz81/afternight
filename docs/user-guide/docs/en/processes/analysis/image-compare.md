---
kind: process
menu: Process > Utilities > Image Compare
search: [before and after, blink, compare two images]
preview: real-time
sequences: false
masks: none
external: none
glance:
  state: >-
    Two versions of one image on the same pixel grid: before and after a process, two processing choices, or two
    registered frames.
derived: false
---
# Image Compare

Shows two images in the same place, so you can see what changed.

```figure
image: ../../assets/images/processes/analysis/image-compare.webp
alt: >-
  The settings of Image Compare: the histogram of the second image, the buttons of the five views, Gain, Blink Interval,
  the figures of the difference, and Image 2.
```

1. Open Image Compare on the first image.
2. Choose the second one in **Image 2**.
3. Choose a view below.

To compare before and after, make a duplicate of the image before you run a process.

## Settings

| Setting | What it does |
| --- | --- |
| Image 1, Image 2 | The two images. They do not change. |
| Toggle mode (click to switch between images) | Shows one image. Hold ++space++ to see the other. |
| Horizontal split (side by side with draggable divider) | Shows one on the left and one on the right. Drag the line between them. |
| Vertical split (top/bottom with draggable divider) | Shows one above the other. |
| Difference (how far apart the two images are, times Gain) | Shows only what differs. Equal parts are black. |
| Gain | Makes small differences brighter. |
| Blink (the two images in turn, at Blink Interval) | Shows them in turn. A star that jumps shows that the images are not aligned. |
| Blink Interval | How long each one shows, in milliseconds. |

## Good to know

- Both images need the same width and height.
- To compare brightness, set **Display Mode** to **Linear**. **Autostretch** makes the two look alike.

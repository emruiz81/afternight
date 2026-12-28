---
kind: process
menu: Process > Color Spaces > Channel Composition
search: [combine channels, rgb combination, merge channels]
preview: real-time
sequences: true
masks: none
external: none
glance:
  state: >-
    Red, green and blue masters of one target, registered and cropped alike and still linear, or the three components of
    another color model as Extract Channel stores them.
derived: false
---
# Channel Composition

Makes one color image from three grayscale ones: red, green and blue.

```figure
image: ../../assets/images/processes/color-composition/channel-composition.webp
alt: >-
  The settings of Channel Composition: Color Space at RGB, the boxes Red, Green and Blue, and Linear Match.
```

1. Open your three stacks, then open Channel Composition.
2. Choose a stack in each of **Red**, **Green** and **Blue**.
3. Choose **OK**. The color image opens as a new one.

Your three stacks do not change.

## Settings

| Setting | What it does |
| --- | --- |
| Color Space | What the three images are. Leave it at **RGB** for red, green and blue. |
| Red, Green, Blue | The three images. |
| Linear Match | Brings green and blue to the same level as red. Check it if the stacks differ a lot in brightness. Off by default. |

## Good to know

- Align the three stacks and crop them the same way first.
- For Ha, OIII and SII, use [Narrowband Palette Composer](narrowband-palette-composer.md).
- To put back channels taken from an image, choose the **Color Space** they came from and fill all three boxes.
- Calibrate the colors next.

```figure
images:
  - image: ../../assets/images/processes/color-composition/channel-composition-before.webp
    alt: The red stack, in gray.
    label: Before
  - image: ../../assets/images/processes/color-composition/channel-composition-after.webp
    alt: The color image made from the three stacks.
    label: After
```

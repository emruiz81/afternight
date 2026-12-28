---
kind: process
menu: Process > Color Calibration > Linear Match
search: [linear fit, match channels]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    Linear masters of one field, registered and cropped alike, before they are combined or stacked together.
derived: false
---
# Linear Match

Brings an image to the same brightness and contrast as another one.

```figure
image: ../../assets/images/processes/color-calibration/linear-match.webp
alt: >-
  The settings of Linear Match: Reference Image, Reject low and Reject high.
```

1. Open Linear Match on the image to change.
2. In **Reference Image**, choose the image it should match.
3. Choose **Apply**.

Use it on the red, green and blue stacks of a mono camera before you combine them, with the best of the three as the
reference.

## Settings

| Setting | What it does |
| --- | --- |
| Reference Image | The image to match. It does not change. |
| Reject low | Leaves out what is darker. |
| Reject high | Leaves out what is brighter. Lower it if bright stars fill the field. |

## Good to know

- Use stacks that are not stretched, aligned and cropped the same way.
- Both images need the same number of channels.
- It does not calibrate color. Do that after you combine the channels.

```figure
images:
  - image: ../../assets/images/processes/color-calibration/linear-match-before.webp
    alt: The image before, darker than its reference.
    label: Before
  - image: ../../assets/images/processes/color-calibration/linear-match-after.webp
    alt: The same image after, as bright as its reference.
    label: After
```

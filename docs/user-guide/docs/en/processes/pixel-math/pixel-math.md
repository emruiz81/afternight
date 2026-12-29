---
kind: process
menu: Process > Pixel Math > Pixel Math
search: [formula, expression, calculate]
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  state: >-
    Any image. Arithmetic on the signal belongs on linear images, and every result is recorded as nonlinear, whatever
    the expression computes.
derived: false
controls_ignore:
  - label: outputModeSelector
    reason: >-
      The control has no label in the window; the page says what its two choices do, in the text over the table of the
      result.
---
# Pixel Math

Calculates a new image from a formula you write.

```figure
image: ../../assets/images/processes/pixel-math/pixel-math.webp
alt: >-
  The settings of Pixel Math: a formula in the RGB/K tab, Use a single RGB/K expression, Import and Export, and the
  lists of functions and operators.
```

1. Open your images, then open Pixel Math on the one to change.
2. Type a formula in **RGB/K**. `$T` is the image you opened it on, and any other image has the name of its tab.
3. To keep the original, choose **Create new image** under the formula.
4. Choose **Apply**.

The formula is calculated for every pixel. Black is 0 and white is 1.

Some formulas to start with:

| To | Type |
| --- | --- |
| Average two images | `($T + other) / 2` |
| Subtract an image | `$T - other` |
| Add stars back by a screen | `~(~$T * ~stars)` |
| Take the brighter of two images | `max($T, other)` |
| Mix 70 % of one with 30 % of another | `0.7 * $T + 0.3 * other` |
| Make the image darker or brighter | `$T * 0.5` or `$T * 2` |
| Make a mask of what is brighter than 0.3 | `iif($T > 0.3, 1, 0)` |
| Turn dark into bright | `~$T` |
| Combine Ha with red | `max($T, Ha)` for red, `$T` for green and for blue |
| Keep every value between 0 and 1 | `clamp($T, 0, 1)` |

Put the name of your own image in place of `other`, `stars` and `Ha`.

[Pixel Math Functions](pixel-math-reference.md) lists everything a formula can hold.

## Settings

### The formula

| Setting | What it does |
| --- | --- |
| RGB/K | The formula of all colors, or of a gray image. |
| Use a single RGB/K expression | Uses that one formula for every color. On by default. |
| G, B, A | With the box above off, the formulas of green, blue and transparency. **RGB/K** is then the one of red. |
| Local Symbols (Comma separated list) | Names of your own, such as `k = 0.3`, to use in the formula. |
| Global Symbols (Comma separated list) | The same, but a formula cannot change them. |
| Import, Export | Opens or saves the formulas and their settings. |

Double-click a name in the lists of functions, operators and symbols to put it in the formula.

### The result

The result replaces your image, or opens as a new one if you choose **Create new image**.

| Setting | What it does |
| --- | --- |
| Rescale result | Fits the result between the two bounds. Off by default. |
| Lower bound, Upper bound | The darkest and the brightest value of the result. |
| New Image Id | The name of the new image. |
| Width, Height | Its size. 0 is the size of your image. |
| Color space, Color format | Its channels and its number format. |

## Good to know

- Align the images and crop them the same way first. An image of another size is stretched to fit, not aligned.
- An image can be used only if its name starts with a letter and holds letters, digits and `_`. Right-click the image
  and rename it if it does not.
- Names are case-sensitive: `Ha` is not `ha`.
- If a mask is on the image, the result is blended through it. Turn it off if your formula uses the mask itself.
- Values above 1 or below 0 are kept, not cut. Use `clamp`, or check **Rescale result**.

---
kind: reference
search: [pixel math functions, formula, operators]
---
# Pixel Math Functions

Everything a formula of [Pixel Math](pixel-math.md) can hold.

Black is 0 and white is 1. Names are case-sensitive, and a decimal is written with a point: `0.5`.

## Images

| Write | It is |
| --- | --- |
| `$T` | The image you change |
| `$A` | The active image |
| `$M` | The mask of the image |
| `name` | The open image of that name |
| `name[0]` | One color of it: 0 is red, 1 green and 2 blue |

## Operators

| Write | It gives |
| --- | --- |
| `a + b`, `a - b`, `a * b`, `a / b` | The sum, the difference, the product, the quotient |
| `a -- b` | How far apart the two are, never negative |
| `a ^ b` | `a` to the power `b` |
| `a % b` | The remainder of `a / b` |
| `~a` | `1 - a`, the negative of an image |
| `a < b`, `a <= b`, `a > b`, `a >= b` | 1 if it is true, 0 if not |
| `a == b`, `a != b` | 1 if they are equal, or different |
| `a && b`, `a || b`, `!a` | And, or, not |
| `a; b` | Two steps: `b` is the result |
| `v = a` | Stores `a` in a local symbol `v`. Also `+=`, `-=`, `--=`, `*=`, `/=`, `%=` and `^=`. |
| `// text` | A note |

Use parentheses to set the order: `($T + other) / 2`.

## Choose and limit

| Function | It gives |
| --- | --- |
| `iif(test, a, b)` | `a` if the test is true, `b` if not |
| `clamp(x, a, b)` | `x`, kept between `a` and `b`. Also `range`. |
| `mtf(m, x)` | `x` brightened or darkened, as with **Midtones** in a stretch. `m` below 0.5 is brighter. |

## Math

| Function | It gives |
| --- | --- |
| `abs(x)`, `sign(x)` | The size of `x`, or its sign |
| `sqrt(x)`, `exp(x)` | The square root, or e to the power `x` |
| `ln(x)`, `log(x)`, `log2(x)` | The natural, base-10 or base-2 logarithm |
| `ceil(x)`, `floor(x)`, `trunc(x)` | A whole number: above, below, or without the fraction |
| `sin(x)`, `cos(x)`, `tan(x)` | The sine, cosine and tangent, in radians. Also `asin`, `acos`, `atan`, `atan2(y, x)`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh` and `atanh`. |
| `fac(x)`, `ncr(n, r)`, `npr(n, r)` | The factorial, combinations, permutations |
| `pi()`, `e()` | The two constants |

## Compare several values

`max(a, b)`, `min(a, b)`, `sum(a, b)`, `mean(a, b)` and `med(a, b, c)` take as many values as you give them, up to 64:
the largest, the smallest, the sum, the average and the middle one. `var`, `sdev`, `asqr`, `ssqr`, `mad` and `bwmv` work
the same way.

## Measure a whole image

| Function | It gives |
| --- | --- |
| `min($T)`, `max($T)` | The darkest and the brightest value |
| `mean($T)`, `med($T)` | The average, and the median |
| `sdev($T)`, `var($T)` | How much the values vary |
| `mad($T)`, `adev($T)`, `bwmv($T)` | The same, less disturbed by stars. Also `mdev`. |
| `noise($T)` | An estimate of the noise |
| `asqr($T)`, `ssqr($T)` | The average and the sum of the squares |
| `w($T)`, `h($T)`, `n($T)` | Its width, its height and its number of channels |
| `iscolor($T)` | 1 for a color image |

## Parts of a color

| Function | It gives |
| --- | --- |
| `CIEL($T)` | The lightness. Also `CIEa`, `CIEb`, `CIEc` and `CIEh`. |
| `CIEY($T)` | The luminance. Also `CIEX` and `CIEZ`. |
| `HSLh($T)`, `HSLs($T)`, `HSLl($T)` | Hue, saturation and lightness |
| `HSVh($T)`, `HSVs($T)`, `HSVv($T)` | Hue, saturation and value |
| `YCbCrY($T)`, `YCbCrCb($T)`, `YCbCrCr($T)` | Luma, blue and red difference |

## Places in the image

| Function | It gives |
| --- | --- |
| `x()`, `y()` | The column and the row, from 0 |
| `X()`, `Y()` | The same, from 0 at one edge to 1 at the other |
| `c()` | The color: 0 is red, 1 green and 2 blue |
| `inrect(x0, y0, w, h)` | 1 inside a rectangle, 0 outside |
| `inellipse(xc, yc, rx, ry)` | 1 inside an ellipse, 0 outside |
| `pixel(name, x, y)` | The value of an image at one place |

## Examples

A soft change from the left edge to the right one, to use as a mask:

```text
X()
```

A stretch from the image's own values, with `b, m` typed as local symbols:

```text
b = max(0, med($T) - 2.8 * 1.4826 * mad($T));
m = mtf(0.25, med($T) - b);
mtf(m, clamp(($T - b) / (1 - b), 0, 1))
```

An image divided by another, safe where the other is black:

```text
iif(other != 0, $T / other, 0)
```

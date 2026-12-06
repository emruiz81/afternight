---
kind: process
stage: finish
menu: Process > Details > Local Contrast Enhancement
summary: >-
  Raises contrast at a broad scale by enlarging each sample's difference from a wide Gaussian blur, with separate
  gains for the bright and the dark side.
data_in: nonlinear
data_out: nonlinear
destructive: true
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  enabled: >-
    An image or a sequence view is active, no Local Contrast Enhancement task is open on it yet, and no task that
    needs the image for itself is open on it. The task opens as a page of its own, beside other tasks.
  inputs: >-
    One grayscale or RGB image or sequence with finite samples between 0 and 1, and an optional mask on its view.
  outputs: >-
    The same view, replaced, with one history step. Its size, channels and pixel type are kept, its samples are held
    between 0 and 1, and its recorded processing state is left as it was. No file is written.
  state: >-
    A stretched image, after noise reduction, whose broad structures - nebula and dust lanes - need more contrast.
derived: true
---
# Local Contrast Enhancement

Local Contrast Enhancement raises contrast at a broad scale. It blurs each channel with a wide Gaussian, enlarges the
difference between every sample and that blur, and adds it back, with one gain for what is brighter than its
surroundings and another for what is darker. It is unsharp masking with a large radius: it lifts nebula against dust
lanes, and it is neither [deconvolution](../../reference/glossary.md#deconvolution) nor histogram equalization.

**Apply** replaces the image or [sequence](../../reference/glossary.md#sequence) with the enhanced one, keeps its size
and [pixel type](../../reference/glossary.md#pixel-type), and adds one step to its
[history](../../reference/glossary.md#history). AfterNight's engine computes the samples.

```figure
image: ../../assets/images/processes/sharpening/local-contrast-enhancement.webp
alt: >-
  The Local Contrast Enhancement task's column. It opens with the compact readout of the preview, then, under the
  header, Preview ticked and Preview area unticked beside the Processed toggle, and Target Image and Channel at RGB. A
  histogram with three colored peaks near the left has the lines Clipping Low and Clipping High in its corner, over
  its toolbar. Below, Spatial Radius at 80.00, Weight at 0.50, Darkness Level and Lightness Level at 1.00 with their
  sliders, and the top of Amount, cut by the footer, where Reset, Close and Apply stand.
caption: >-
  Local Contrast Enhancement on a stretched master with its default values, the preview on and the preview area off.
```

## Before you start

- [Stretch](../../reference/glossary.md#stretch) the image and reduce its noise first. The process enlarges noise and
  leftover defects along with the structure.
- **Apply** replaces the image. Its history keeps the step before: duplicate the image when you want to compare.
- Bring the samples between 0 and 1, and replace any sample that is not a finite number. The result is held between
  0 and 1, so a floating-point sample outside that range is cut to it, and a 64-bit image is computed in 32-bit
  precision.
- A raw color-filter mosaic is enhanced as one grayscale plane, which strengthens its pattern:
  [debayer](../../reference/glossary.md#debayer) it first. The frames of a sequence follow its view's automatic
  debayer setting.
- A [mask](../../reference/glossary.md#mask) on the view blends the result with the original after **Amount**.

## Steps

1. **Open the task.** Make the stretched image the active one and choose **Process > Details > Local Contrast
   Enhancement**, or find it in the [command palette](../../interface/command-palette.md) with ++ctrl+k++. The [task](../../reference/glossary.md#task)
   opens as a page: the canvas at the left shows a framed area in the middle of the image already enhanced, the
   column at the right holds its controls, and **Apply** is enabled at once.
2. **Choose what to enhance.** Leave **Channel** at **RGB** to enhance every channel. Choose **CIE L* (Lightness)**
   to enhance the lightness alone when colored rims appear.
3. **Choose what the preview covers.** Keep **Preview area** ticked while you try values, and untick it to see the
   whole image: a wide blur near the area's edges sees nothing of the image around it.
4. **Set the scale.** Set **Spatial Radius** near the size, in pixels, of the structures you want to bring out.
5. **Set the strength.** Raise **Weight** until the structures separate, and lower it when halos or grain appear.
6. **Balance the two sides.** Lower **Lightness Level** or **Darkness Level** only when one side goes too far: bright
   rims and clipped stars, or dark rings and black lanes.
7. **Check the preview at 100 %.** Zoom the canvas into the background, a bright star and an edge, and hold
   ++space++ over it to compare with the original.
8. **Soften the result.** Lower **Amount** last, to fade the whole effect.
9. **Apply.** Choose **Apply** in the column's footer, or press ++ctrl+enter++. The image in its view is the enhanced one, its history lists **Local Contrast
   Enhancement** with the five values, and the controls return to their defaults.

## Controls

The histogram, its toolbar and the canvas are the same in every task: see [Tasks](../../interface/tasks.md). A
histogram cannot show a halo: judge halos on the preview.

```controls
window: Local Contrast Enhancement
controls:
  - name: Spatial Radius
    kind: spinbox
    default: "80.00"
    widget: {min: 30, max: 200, step: 1, decimals: 2}
    effect: Sets the standard deviation, in pixels, of the Gaussian blur every sample is compared with. Higher compares each sample with a wider surrounding and enhances broader structures. Lower brings the effect closer to the detail.
    range: The slider moves it in tenths of a pixel.
    tradeoff: >-
      A wide radius spreads the bright and dark halos further around stars and bright edges. The blur reaches four
      times **Spatial Radius** on each side, so its cost grows with it: one exact kernel does it when the image's
      shorter side is more than twice the reach, and otherwise the image padded with its edge pixels.
    scope: The preview and Apply, on what **Channel** selects, before **Amount** and the mask.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
    note: >-
      While you drag a slider, the preview works on the image reduced to the canvas's size, with the radius reduced by
      the same factor, or on the part shown at 100 % and closer. Above 32, a dragged preview blurs with three box
      passes, whose cost does not grow with the radius and which stay within a few parts in a thousand of the
      Gaussian. The reduced result comes close to a reduction of the result but is not one, most visibly around bright
      stars, because the result is clipped after the blur. When you let go, the preview works on the whole image, as
      Apply does.
  - name: Weight
    kind: spinbox
    default: "0.50"
    widget: {min: 0, max: 5, step: 1, decimals: 2}
    effect: Multiplies the difference between every sample and its blur. Higher enlarges it, so structure and noise grow together. At 0 the samples are only held between 0 and 1.
    range: The slider moves it in hundredths. The box's arrows step by a whole 1, so type a value or use the slider.
    tradeoff: High values bring halos and clip the brightest and darkest samples. The background's grain grows by the same factor as the structure. The filter runs in full at 0 too.
    scope: The preview and Apply, on what **Channel** selects, before the two levels, **Amount** and the mask.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Darkness Level
    kind: spinbox
    default: "1.00"
    widget: {min: 0, max: 4, step: 0.05, decimals: 2}
    effect: Multiplies the dark side, where a sample is darker than its blur. Higher deepens dust lanes and the dark rings around bright stars. At 0 nothing is darkened.
    range: The slider moves it in hundredths.
    enabled: It changes nothing while **Weight** is 0.
    tradeoff: High values clip shadows to black. It does not change the time a run takes.
    scope: The preview and Apply, on what **Channel** selects, before **Amount** and the mask.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Lightness Level
    kind: spinbox
    default: "1.00"
    widget: {min: 0, max: 4, step: 0.05, decimals: 2}
    effect: Multiplies the bright side, where a sample is brighter than its blur. Higher brightens nebula and star cores. At 0 nothing is brightened.
    range: The slider moves it in hundredths.
    enabled: It changes nothing while **Weight** is 0.
    tradeoff: High values clip highlights to white and make bright rims around edges. It does not change the time a run takes.
    scope: The preview and Apply, on what **Channel** selects, before **Amount** and the mask.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Amount
    kind: spinbox
    default: "1.00"
    widget: {min: 0, max: 1, step: 0.05, decimals: 2}
    effect: Mixes the result with the original. At 1 the image takes the whole result, at 0 it stays the original, and at 0.5 it takes half of each.
    range: The slider moves it in thousandths.
    tradeoff: It fades everything the filter did, halos and grain included, and saves no time, because the filter runs in full at any value. It cannot bring back what the filter clipped.
    scope: The preview and Apply, on the whole image once **Channel** has been converted back, before the mask.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Target Image
    kind: combo
    default: The active image
    options: [The active image, Every other open image or sequence the task can work on]
    effect: Chooses the image or sequence Apply replaces, with the mask on its view. The histogram, the choices of **Channel** and the preview follow it.
    persistence: Until the task closes. **Reset** leaves it as it is.
  - name: Channel
    kind: combo
    default: RGB
    options: [RGB, Red, Green, Blue, CIE L* (Lightness), CIE a*, CIE b*, CIE c*, CIE h*, CIE X, CIE Y (Luminance), CIE Z, HSL Hue, HSL Saturation, HSL Lightness, HSV Hue, HSV Saturation, HSV Value, YCbCr Luma, YCbCr Blue Chroma, YCbCr Red Chroma]
    effect: Chooses what is enhanced. **RGB** gives each of the three channels its own blur and difference. **Red**, **Green** or **Blue** enhances that channel and keeps the other two. Every other choice enhances one component, which is converted back to RGB afterwards.
    enabled: For an RGB image. A grayscale image shows a disabled **Grayscale**.
    tradeoff: With **RGB** the three channels are enhanced apart, which can leave colored rims around stars and edges. **CIE L* (Lightness)** keeps a* and b* as they were. A component costs two conversions of the image.
    scope: The preview and Apply, before **Amount** and the mask.
    persistence: Until the task closes. **Reset** leaves it as it is. A finished Apply returns it to **RGB**.
  - name: Preview
    kind: check
    default: "On"
    effect: Shows the result in the canvas, with **Amount** and the mask applied. When the task opens it shows a framed preview area of 600 by 600 pixels in the middle of the image.
    enabled: It stands in the column's toggles row, beside **Preview area**, which is ticked when the task opens. Both are disabled while Apply runs.
    tradeoff: A change is shown at once on the image reduced to the canvas's size, or on the part shown at 100 %, and on the whole image or the preview area when you let go.
    scope: The task only. A preview area is enhanced as an image of its own, so near its edges the blur sees nothing of the image around it.
    persistence: Until the task closes. **Reset** leaves it as it is.
  - name: Reset
    kind: button
    default: ""
    effect: Returns **Spatial Radius**, **Weight**, **Darkness Level**, **Lightness Level** and **Amount** to their defaults.
    range: It leaves **Channel**, the target, **Preview** and the preview area as they are.
  - name: Apply
    kind: button
    default: ""
    effect: Enhances the image, or every frame of the sequence, with the values as they are when you press it, then returns them to their defaults.
    enabled: From the moment the task opens, at any values. **Cancel** takes its place while a run works.
    tradeoff: The blur works on a 32-bit floating-point copy of the image, beside the second copy every run needs. On a single image the column's run row reads "applying" with no share, because the filter reports none, and **Cancel** stops the run. No progress window opens.
    persistence: >-
      The history step is **Local Contrast Enhancement** and reads, for example, `Spatial Radius: 80.00, Weight: 0.50,
      Darkness Level: 1.00, Lightness Level: 1.00, Amount: 1.00 in channel: RGB`. For a grayscale image it ends after
      the amount. The mask is not recorded.
```

## How it works

1. The channels **Channel** selects are read as 32-bit floating-point
   [fractions of full scale](../../reference/glossary.md#fraction-of-full-scale).
2. Each channel is blurred with a Gaussian whose standard deviation is **Spatial Radius**, along the rows and then down
   the columns. Its taps are the Gaussian at each pixel's centre, out to four times the radius, and scaled to add up
   to one. Beyond the edge of the image the blur repeats the edge pixels. The difference between every sample and its
   blur is multiplied by **Weight**.
3. The part of that difference above zero is multiplied by **Lightness Level**, the part below zero by **Darkness
   Level**, and both are added to the sample. The result is held between 0 and 1 and written back in the image's own
   pixel type, rounded to the nearest value.
4. **Amount** mixes the result with the original, and a mask on the view then blends the two once more.
5. The image replaces the target and its history gets one step. Its header, its
   [plate solution](../../reference/glossary.md#plate-solution) and its acquisition data are kept. Its
   [processing state](../../reference/glossary.md#processing-state) is left as it was: the process does not record the
   result as nonlinear.

### Model

For a sample \(x\) between 0 and 1, with \(B\) its Gaussian blur at **Spatial Radius** and \(w\) the value of
**Weight**, the difference is

\[ D = w\,(x - B) \tag{1} \]

The filter's own threshold is fixed at 0, so every difference counts. With \(l\) the value of **Lightness Level** and
\(d\) that of **Darkness Level**, the filtered sample is

\[ y = \min\Bigl(1,\ \max\bigl(0,\ x + l\,\max(D, 0) + d\,\min(D, 0)\bigr)\Bigr) \tag{2} \]

With \(a\) the value of **Amount** and \(m\) the mask's weight at the pixel, 1 where there is no mask, the sample
written is

\[ z = x + a\,m\,(y - x) \tag{3} \]

Equation (2) clips before equation (3) mixes. A lower **Amount** or a mask fades a clipped sample, but cannot bring
back what it lost. **Weight** at 0, or both levels at 0, gives \(y = x\), and **Amount** at 0 gives \(z = x\).

### Boundaries

- A sample that is not a finite number is not refused. The blur spreads it into its neighbours, as far as four times
  **Spatial Radius**.
- Every pixel type is held between 0 and 1, also with **Weight** at 0. Integer results are rounded to the nearest
  value, a tie to the even one.
- Beyond the frame the blur repeats the image's edge pixels, so a sample near the edge is compared with a blur of what
  lies inside. A [preview area](../../reference/glossary.md#preview-area) is treated as a frame of its own.
- **Cancel** in the column's footer stops the run between two rows of the blur. A stopped run writes nothing.
- A run the memory limit cannot hold is refused with "An error occurred when running the process:" and the reason, and
  nothing is written. Try again on a smaller image or with fewer images open.

### Worked example

The task in the picture above works on the linear [master](../../reference/glossary.md#master) after Histogram
Transformation with **Shadows** and **Midtones** at 0.02, which leaves the background near 0.28. The task keeps its
defaults: **Spatial Radius** at 80, **Weight** at 0.50, both levels and **Amount** at 1.00, **Channel** at **RGB**.
**Preview area** is unticked.

A nebula sample of 0.60 whose blur is 0.40 gives \(D = 0.10\) by equation (1) and becomes 0.70 by equation (2). A
dust-lane sample of 0.30 under the same blur gives \(D = -0.05\) and becomes 0.25. The step between them grows from
0.30 to 0.45. A background sample 0.07 above a blur of 0.28 ends 0.105 above it: the grain grows by half, as the
structure does. With **Lightness Level** at 0.50 instead, the nebula sample would stop at 0.65 and the dust lane would
still reach 0.25. With **Amount** at 0.25, a sample of 0.40 that the filter takes to 0.60 is written as 0.45 by
equation (3), and as 0.425 where a mask is half gray.

```figure
images:
  - image: ../../assets/images/processes/sharpening/local-contrast-enhancement-before.webp
    alt: >-
      A crop at 100 % of the middle of the stretched master, pink clouds of nebula beside a dark dust lane,
      and many stars on a grainy background.
    label: Before
  - image: ../../assets/images/processes/sharpening/local-contrast-enhancement-after.webp
    alt: >-
      The same crop after Apply, the bright nebula brighter and the dust lanes darker, the stars with brighter cores and
      darker surroundings, and the grain of the background stronger.
    label: After
caption: >-
  The middle of the stretched Carina Nebula master at 100 %, before and after Apply with the task's defaults. Both
  are shown in the Linear display mode, without a display stretch.
```

## Starting points

| Situation | Start | Then adjust |
| --- | --- | --- |
| A stretched nebula, first try | The defaults, with **Preview area** on | **Spatial Radius** to the size of the structures, then **Weight**. Keep **Amount** at 1 until both are right. |
| Colored rims around stars or edges | **CIE L* (Lightness)** in **Channel** | The same **Weight**. Compare with **RGB** before you Apply. |
| Dark rings around bright stars | **Darkness Level** below 1 | Or protect the stars with a mask and keep the level. |
| A smooth, grainy background | The values first, without the mask | Then a mask that protects the background, with feathered edges. A hard edge shows as a step in contrast. |

## When it goes wrong

!!! warning "Amount and the mask cannot undo clipping"
    The filter clips before **Amount** and the mask mix the result with the original. When the histogram shows
    clipping, lower **Weight** or the level of the side that clips, not **Amount**.

!!! warning "The image keeps the state it had"
    The result is not recorded as nonlinear. Applied to a [linear image](../../reference/glossary.md#linear-image),
    it is still recorded as linear although its samples are not. Use the process after the stretch.

Stars have bright or dark halos
:   **Cause.** The difference from a wide blur is large around every bright star, on both sides.
:   **Fix.** Lower **Weight** first, then **Spatial Radius**. Lower only the level of the side that shows.

Colored rims appear around stars and edges
:   **Cause.** With **RGB** every channel is enhanced apart.
:   **Fix.** Choose **CIE L* (Lightness)** in **Channel**, or lower **Weight** or **Amount**.

The background turns coarse
:   **Cause.** The noise is enlarged by the same factor as the structure.
:   **Fix.** Reduce the noise first, lower **Weight**, or protect the background with a feathered mask.

The preview differs from the result of Apply
:   **Cause.** A preview area is enhanced alone, so near its edges the blur misses the image around it.
:   **Fix.** Untick **Preview area** for the last check before **Apply**.

The result looks unchanged
:   **Cause.** **Weight**, **Amount** or both levels are at 0, a mask protects the region, or **Spatial Radius** is
    far from the size of the structures.
:   **Fix.** Check those values and the mask, then set **Spatial Radius** to the structures you see.

The edges of the frame look different from its middle
:   **Cause.** Beyond the frame the blur repeats the edge pixels.
:   **Fix.** Judge the result away from the edges, or crop the frame before the enhancement.

Dark or empty patches appear around some pixels
:   **Cause.** The image holds a sample that is not a number or is infinite, and the blur spread it.
:   **Fix.** Undo the step, repair or crop away those samples, then apply again.

## Related

- [Unsharp Mask](unsharp-mask.md), the same difference from a blur at the small radius of detail.
- [Local Histogram Equalization](local-histogram-equalization.md) and [CLAHE](clahe.md), which raise local contrast
  by equalizing histograms.
- [Wavelet Denoise](../noise-reduction/wavelet-denoise.md), to reduce the noise before.
- [Masks](../../interface/masks.md), to protect the background or the stars.
- [Image History](../../interface/image-history.md), to undo the step.
- [Tasks](../../interface/tasks.md), for the preview, the histogram and what every task shares.

## Credits

- The process is derived from Local Contrast Enhancement, the `fx_LCE` filter of the
  [G'MIC community filters](https://github.com/GreycLab/gmic-community/blob/master/include/arto_huotari.gmic), by Arto
  Huotari and PhotoComiX, with unsharp-mask code by David Tschumperlé. The filter's file places it under the CeCILL
  licence of G'MIC, which lets AfterNight distribute the derived process under the GNU GPL. AfterNight keeps the
  filter's arithmetic, with its threshold fixed at 0, and blurs with an exact Gaussian where the filter uses a
  recursive approximation of one.
- [Peter Kovesi, "Fast Almost-Gaussian Filtering"](https://www.peterkovesi.com/papers/FastGaussianSmoothing.pdf), the
  repeated-box approximation of a Gaussian that a dragged preview uses above a **Spatial Radius** of 32.

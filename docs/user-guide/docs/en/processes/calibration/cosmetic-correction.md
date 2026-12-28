---
kind: process
menu: Process > Filters > Cosmetic Correction Filter
summary: >-
  Replaces the hot and cold pixels of an image with the median of their neighbors - of a raw mosaic's own filter - and
  leaves every other sample as it was, for the defects calibration leaves or a frame without darks.
search: [hot pixels, cold pixels, dead pixels]
data_in: linear
data_out: linear
destructive: true
preview: real-time
sequences: true
masks: post-blend
external: none
glance:
  enabled: >-
    An image or a sequence view is active, no Cosmetic Correction task is open on it yet, and no task that needs the
    image to itself is open on it. The task opens as a page of its own, beside other tasks, and Apply waits for
    nothing else to be working on the target.
  inputs: >-
    One grayscale or RGB image or sequence of any pixel type, a raw color-filter mosaic included, and an optional mask
    of the image's size on its view. No dark frame is needed.
  outputs: >-
    The same view, replaced, with one history step. Its size, channels, pixel type, header and recorded processing
    state are kept. No defect map, count, report or file is written.
  state: >-
    A raw or calibrated light, or a master, with isolated hot and cold pixels, before the debayer and registration. A
    stretched image is accepted too.
derived: true
---
# Cosmetic Correction

Cosmetic Correction repairs the [hot pixels](../../reference/glossary.md#hot-pixel) and
[cold pixels](../../reference/glossary.md#cold-pixel) of an image from the image itself. A sample that stands too far
above or below the median of the window around it is replaced by it, and every other sample stays as it was.
**Method** sets how far is too far: **Sigma**, the default, counts the image's noise, compares a raw mosaic's own
filter and spares stars; **Fraction** counts a share of the sample or median, as earlier versions did. It is made for defects of one or two pixels, not for dust
shadows, amplifier glow or trails.

**Apply** replaces the image or [sequence](../../reference/glossary.md#sequence), keeps its
[pixel type](../../reference/glossary.md#pixel-type), and adds one step to its
[history](../../reference/glossary.md#history).

```figure
image: ../../assets/images/processes/calibration/cosmetic-correction.webp
alt: >-
  The Cosmetic Correction Filter task's column. At its top the compact readout of the preview, a grayscale histogram
  of one narrow peak at its left edge, both clipping shares at 0.000 %. Under the header, Preview and Preview area are
  checked beside the Processed toggle, then Target Image names the raw light and Channel reads Grayscale, grayed. The
  Hot Pixels and Cold Pixels sections each hold a checked check box over a Sigma box at 5.0 with its slider, and General
  Settings holds Method at Sigma, Kernel Size at 3x3 and Amount at 1.00. Reset, Close and Apply stand in the footer.
caption: >-
  Cosmetic Correction at its defaults on a raw light of NGC 253, the preview and the preview area on.
```

## Before you start

- Where you have a [master](../../reference/glossary.md#master) [dark frame](../../reference/glossary.md#dark-frame),
  remove the defects in calibration: the cosmetic correction of [Image Calibration](image-calibration.md) finds them in
  the master dark, and repairs a mosaic from pixels of the same color. Use this [task](../../reference/glossary.md#task) for what calibration leaves, or
  on lights without darks.
- Correct a raw [CFA](../../reference/glossary.md#cfa) mosaic before you [debayer](../../reference/glossary.md#debayer)
  it: a defect is one sample there, and the debayer spreads it into its neighbors. **Fraction**'s window mixes the
  filters; **Sigma**'s keeps to the sample's own.
- Open a raw frame as a mosaic: answer **No** when AfterNight asks "Do you want to automatically debayer it before
  opening?". The frames of a sequence are read with the automatic debayer setting of its view.
- Look at the image at 100 % first. Small stars, cosmic rays and fine detail of high contrast can look like hot
  pixels.
- **Apply** replaces the image. Duplicate it first, or use its history, which keeps the step before.
- A [mask](../../reference/glossary.md#mask) on the view blends the result with the original afterward. It does not
  change which samples are found, so turn it off while you set the thresholds, and on again for **Apply**.

## Steps

1. **Open the task.** Make the frame the [active image](../../reference/glossary.md#active-image) and choose
   **Process > Filters > Cosmetic Correction Filter**, or find it in the
   [command palette](../../interface/command-palette.md) with ++ctrl+k++. The task opens as a page: the canvas at the
   left shows the corrected image inside a framed [preview area](../../reference/glossary.md#preview-area) in the
   middle of the image, and the column at the right holds its controls.
2. **Choose what to replace.** Keep **Hot Pixels** and **Cold Pixels** checked, or uncheck the kind your frame does not
   need. With both unchecked, **Apply** is disabled.
3. **Place the area.** Move the frame over hot pixels and a few stars, zoom the canvas to 100 %, and hold ++space++
   over it to compare with the original.
4. **Set the thresholds.** Keep **Method** at **Sigma**. When defects stay, lower the **Sigma** of **Hot Pixels** in
   steps of 0.5 until they are gone. When single pixels of the grain change, raise it. Set the **Sigma** of **Cold
   Pixels** the same way.
5. **Leave the window at 3x3.** For many clusters of touching defects, which **Sigma** leaves, choose **Fraction**
   with **5x5** and check the stars at 100 %.
6. **Soften the result if needed.** Lower **Amount** when a full replacement looks abrupt.
7. **Check the whole image.** Turn off **Preview area** in the column's toggles row and look at the whole frame and its
   edges.
8. **Apply.** Choose **Apply** in the column's footer, or press ++ctrl+enter++. The column follows the run, the view
   shows the corrected image, and its history lists **Cosmetic Correction** with the values.

## Controls

**Target Image**, the canvas, the toggles row, **Close** and the run in the column work as in every task: see
[Tasks](../../interface/tasks.md). What is particular to this task is below.

```controls
window: Cosmetic Correction
controls:
  - name: Hot Pixels
    kind: check
    default: "On"
    effect: Checked, replaces every sample that stands above the median of its window by more than its **Sigma**, or its **Fraction** under that method. Unchecked, no sample is replaced for standing high.
    enabled: It stays enabled while Apply runs, and a change then does not reach that run.
    tradeoff: Bright defects go. Under **Fraction**, so does any single pixel that stands out as far, such as the peak of a small star or one color's site in a star of a raw mosaic.
    scope: The preview and Apply, on what **Channel** selects, before **Amount** and the mask.
    persistence: Until the task closes. **Reset** and a finished Apply leave it as it is. A new task opens with it checked.
  - name: Sigma
    object: hotPixelsSigmaValue
    kind: spinbox
    default: "5.0"
    widget: {min: 1, max: 30, step: 0.5, decimals: 1}
    effect: Under **Sigma**, sets how many deviations of the image's noise a sample must stand above the median of its window to be replaced. Lower replaces more samples, higher fewer. A sample is replaced only when it also stands alone, as **Method** says.
    range: The noise is measured over the image, for each of a mosaic's four sites on its own, so the value means the same on a dark frame and a bright one.
    enabled: Shown while **Method** is **Sigma**. Unchecking **Hot Pixels** disables it. Disabled while Apply runs.
    tradeoff: Low values replace the brightest grain as well, at 3 about 400,000 samples of the worked example's frame. High values leave warm pixels.
    scope: The hot-pixel test only.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Fraction
    object: hotPixelsThresholdValue
    kind: spinbox
    default: "0.50"
    widget: {min: 0, max: 1, step: 0.05, decimals: 2}
    effect: Under **Fraction**, sets how far above the median of its window a sample must stand, as a share of the sample itself, to be replaced. Lower replaces more samples, higher fewer. At 0.50 a sample is replaced when it is more than twice its median.
    range: At 1.00 nothing is replaced for standing high, as with **Hot Pixels** unchecked. A sample of exactly 0 is never replaced as a hot pixel.
    enabled: Shown while **Method** is **Fraction**. Unchecking **Hot Pixels** disables it, although **Reset** and the end of a run enable it again. Disabled while Apply runs.
    tradeoff: Low values remove fainter defects, and then the grain and the cores of stars. High values leave faint defects.
    scope: The hot-pixel test only.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Cold Pixels
    kind: check
    default: "On"
    effect: Checked, replaces every sample that stands below the median of its window by more than its **Sigma**, or its **Fraction** under that method. Unchecked, no sample is replaced for standing low.
    enabled: It stays enabled while Apply runs, and a change then does not reach that run.
    tradeoff: Dead pixels go. Under **Fraction**, so does dark fine structure that stands out as far.
    scope: The preview and Apply, on what **Channel** selects, before **Amount** and the mask.
    persistence: Until the task closes. **Reset** and a finished Apply leave it as it is. A new task opens with it checked.
  - name: Sigma
    object: coldPixelsSigmaValue
    kind: spinbox
    default: "5.0"
    widget: {min: 1, max: 30, step: 0.5, decimals: 1}
    effect: Under **Sigma**, sets how many deviations of the image's noise a sample must stand below the median of its window to be replaced, when it also stands alone.
    enabled: Shown while **Method** is **Sigma**. Unchecking **Cold Pixels** disables it. Disabled while Apply runs.
    tradeoff: Low values replace the darkest grain as well. High values leave faint dead pixels.
    scope: The cold-pixel test only.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Fraction
    object: coldPixelsThresholdValue
    kind: spinbox
    default: "0.50"
    widget: {min: 0, max: 1, step: 0.05, decimals: 2}
    effect: Under **Fraction**, sets how far below the median of its window a sample must stand, as a share of the median, to be replaced. At 0.50 a sample is replaced when it is less than half its median.
    range: At 1.00 nothing is replaced for standing low. Where the median of a window is exactly 0, its sample is never replaced as a cold pixel.
    enabled: Shown while **Method** is **Fraction**. Unchecking **Cold Pixels** disables it, although **Reset** and the end of a run enable it again. Disabled while Apply runs.
    tradeoff: Low values replace dark grain and the dark detail of structure. High values leave faint dead pixels.
    scope: The cold-pixel test only.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Method
    kind: combo
    default: Sigma
    options: [Sigma, Fraction]
    effect: "Chooses how a defect is told from its neighbors. **Sigma** replaces a sample that stands past its **Sigma** from the median of its window, counted in the noise of the samples of its filter, and that stands alone: above every sample of its window, or below every one, while the pixels beside it stand at the noise. **Fraction** replaces a sample past its **Fraction** of the median of every filter's window."
    tradeoff: "**Sigma** leaves stars, the plateau of a saturated star and clusters of touching defects as they are. **Fraction** repairs a cluster a window outnumbers, and replaces the peaks of small stars and one color's sites in the stars of a raw mosaic."
    scope: Both tests, the window the median is taken over and the window a replacement comes from.
    persistence: Until the task closes. **Reset** and a finished Apply return it to **Sigma**.
  - name: Kernel Size
    kind: combo
    default: 3x3
    options: [3x3, 5x5, 7x7, 9x9, 11x11, 13x13, 15x15]
    effect: Chooses the square window whose median each sample is compared with, and which replaces it. Under **Fraction**, a larger window finds a cluster of touching defects, which the median of a 3x3 window follows. Under **Sigma** on a two-by-two mosaic, the window counts samples of the center's filter, two pixels apart, so **3x3** reaches two pixels each way.
    range: The sizes are odd, so every window has a middle sample. At the edges of the image the window is cut to the samples inside it, not wrapped or mirrored, and a cut window of an even count takes the mean of its two middle samples. On an image smaller than the window, every window is cut, and the tests find little.
    enabled: Disabled while Apply runs.
    tradeoff: A larger window costs more, takes its replacement from farther away, from structure unrelated to the pixel, and compares star cores with the darker sky around them, so it replaces more of them.
    scope: The median both tests use, on what **Channel** selects.
    persistence: Until the task closes. **Reset** and a finished Apply return it to **3x3**.
  - name: Amount
    kind: spinbox
    default: "1.00"
    widget: {min: 0, max: 1, step: 0.05, decimals: 2}
    effect: Mixes the corrected image with the original. At 1.00 a replaced sample takes the median, at 0.50 it goes halfway, and at 0 the image comes back as it was. A sample that neither test replaces keeps its value at any **Amount**.
    enabled: Disabled while Apply runs.
    tradeoff: Below 1 a replaced defect keeps part of its excess. It lowers the change, not the work.
    scope: The preview and Apply, after the tests and before the mask. It does not change which samples are found.
    persistence: Until the task closes. **Reset** and a finished Apply return it to its default.
  - name: Target Image
    kind: combo
    default: The active image
    options: [The active image, Every other open image or sequence the task can work on]
    effect: Chooses the image or sequence Apply replaces, with the mask on its view. **Channel** and the preview follow it.
    tradeoff: A larger image or a sequence takes more time, memory and disk.
    persistence: Until the task closes. **Reset** leaves it as it is.
  - name: Channel
    kind: combo
    default: RGB
    options: [RGB, Red, Green, Blue, CIE L* (Lightness), CIE a*, CIE b*, CIE c*, CIE h*, CIE X, CIE Y (Luminance), CIE Z, HSL Hue, HSL Saturation, HSL Lightness, HSV Hue, HSV Saturation, HSV Value, YCbCr Luma, YCbCr Blue Chroma, YCbCr Red Chroma]
    effect: Chooses what is corrected. **RGB** tests and corrects each of the three channels on its own, so a defect is replaced in the channels where it stands out. **Red**, **Green** or **Blue** corrects that channel and keeps the other two. Every other choice corrects one component of another color model and converts the image back.
    enabled: For an RGB image. A grayscale image, a raw mosaic included, shows a disabled **Grayscale**. Disabled while Apply runs.
    tradeoff: "**RGB** ranks three medians, one for each channel, and the three can replace different pixels. A component costs two conversions and a working copy, and the conversion back can change colors around a corrected pixel."
    scope: The preview and Apply, before **Amount** and the mask. Tasks describes each component.
    persistence: Until the task closes. **Reset** leaves it as it is. A finished Apply and a new target return it to **RGB**.
  - name: Preview
    kind: check
    default: "On"
    effect: Shows the corrected image in the canvas, with the mask blended in.
    range: >-
      The canvas opens with a **Preview area** of 600 by 600 pixels in the middle of the image, labeled "Preview:
      Cosmetic Correction Filter", or the whole image when it is smaller. **Preview area** is in the column's toggles
      row, and **Take snapshot** on the canvas's floating toolbar.
    tradeoff: Every change corrects the area, or the whole image, again, so turn it off while you try a large window on a large image. The area is corrected as an image of its own, with its own edges. While you drag a slider with no area drawn, the preview corrects the part of the image the canvas shows, at full scale, exactly as Apply writes it there.
    scope: The canvas only. On a sequence it shows the frame the view displays. **Display Mode** and **Autostretch Settings** change only how the preview is shown.
    persistence: Until the task closes. **Reset** leaves it as it is. **Apply** stays enabled with it off.
  - name: Reset
    kind: button
    default: ""
    effect: Returns **Method**, the four thresholds, **Kernel Size** and **Amount** to their defaults, and one preview of them follows. It leaves **Hot Pixels**, **Cold Pixels** and **Channel** as they are, although its tooltip says that it resets all parameters.
    enabled: Disabled while Apply runs.
  - name: Apply
    kind: button
    default: ""
    effect: Corrects the whole image, or every frame of the sequence, with the values and **Channel** as they are when you press it, and then returns **Method**, the four thresholds, **Kernel Size** and **Amount** to their defaults. **Hot Pixels** and **Cold Pixels** stay as they are.
    enabled: While **Hot Pixels** or **Cold Pixels** is checked, from the moment the task opens.
    tradeoff: The column shows the run of a single image too, and **Cancel**, in Apply's place meanwhile, is noticed between groups of rows. Its bar does not move inside one image. Under **Fraction** the run holds the medians of the whole image, in its pixel type, and under **Sigma** two single-precision planes of it and a bit for each pixel and test, beside the second copy every run needs.
    persistence: "The history step is **Cosmetic Correction** and reads, for a grayscale image at the defaults, `Method: Sigma, Hot Pixels: 5.0 sigma, Cold Pixels: 5.0 sigma, Kernel size 3x3, Amount 1`, and under **Fraction** `Method: Fraction, Hot Pixels Threshold 0.5, Cold Pixels Threshold 0.5, Kernel size 3x3, Amount 1`. An unchecked group leaves its part out, and an RGB image adds ` in channel: RGB`. The mask is not recorded. The header cards, the plate solution and the recorded processing state are kept."
    note: No map, count or report of the defects is written.
```

## How it works

1. Each channel that **Channel** selects is read into a single-precision plane, in the image's own units.
2. **Sigma** ranks the median of each sample's window without it - over the samples of its filter on a two-by-two
   mosaic - and divides the sample's distance from it by the noise of its site, equation (1). A sample past a threshold
   that lies beyond every sample of its window and stands alone takes that median.
3. **Fraction** ranks the median of each window with the sample in it, by fixed selection networks for the windows
   from 3x3 to 9x9 of an integer image that marks no pixel invalid, and a sample that either test names takes it.
4. Every other sample is copied exactly. **Amount** mixes the result with the original, and a mask on the view then
   blends the two.
5. The result keeps the image's pixel type, header, [plate solution](../../reference/glossary.md#plate-solution) and
   [processing state](../../reference/glossary.md#processing-state), and replaces the target with one history step.

### Model

Under **Sigma**, with \(v\) a sample, \(m\) the median of its window without it, and \(d = v - m\) over every
sample of its site, its standing is

\[ s = \frac{v - m}{\sigma}, \qquad \sigma = 1.4826\,\operatorname{median}\left|d - \operatorname{median}(d)\right| \tag{1} \]

the [median absolute deviation](../../reference/glossary.md#median-absolute-deviation) scaled to a deviation. With
\(k_h\) the hot **Sigma**, a hot pixel has \(s > k_h\), lies above every sample of its window, and its eight
neighbors' median standing is below \(s/4\); a cold one mirrors it. A star's neighbors stand out by half or more.

Under **Fraction**, with \(t_h\) and \(t_c\) the two **Fraction** boxes and \(m\) the median of the window with
the sample in it, a sample is replaced as a hot pixel when

\[ v > m \quad\text{and}\quad \frac{v - m}{|v|} > t_h \tag{2} \]

and as a cold pixel when

\[ v < m \quad\text{and}\quad \frac{m - v}{|m|} > t_c \tag{3} \]

For a positive sample and median, the two tests are limits on the sample:

\[ v > \frac{m}{1 - t_h}, \qquad v < (1 - t_c)\,m \tag{4} \]

With \(a\) the value of **Amount**, and
\(F\) the median for a replaced sample and \(v\) for any other, the result is

\[ O = (1 - a)\,v + a\,F \tag{5} \]

### Boundaries

- The window is cut at the edges of the image, so the border is tested against smaller, lopsided windows. A cut
  window of an even count takes the mean of its two middle samples.
- A floating-point sample that is not a finite number is left out of every window and stays in the result. An image
  that marks its own invalid pixels is read under its own
  [validity rule](../../reference/glossary.md#validity-rule), and those pixels are left as they are.
- Every pixel type keeps its type. The medians are ranked in single precision from the stored values.
- Under **Sigma**, a preview area's noise is measured over the area, and an X-Trans mosaic is compared over every
  pixel, as an unmosaiced image is.
- With both **Fraction** thresholds at 1.00 nothing is replaced, and **Apply** still adds a history step. **Cancel**
  stops the run between groups of rows, and nothing is written.

### Worked example

The frame is one raw light of NGC 253 from a QHY183C color camera: 5544 by 3684 pixels, 16-bit, RGGB, 180 seconds
with the sensor at 21 °C, opened as a mosaic with **No** to the question and no dark frame. Its median is 3712 codes.
The task keeps its defaults.

By equation (1) the noise is 178 codes at the red and blue sites and 214 at the green ones. The pixel at x 2712,
y 1649 reads 65504 codes and the eight red sites around it 4168 at their median: its standing is 345, its neighbors
stand at the noise, and it becomes 4168. **Apply** replaces 160,732 samples as hot pixels, 0.79 % of the frame, mostly
warm pixels, and 9 as cold ones. Of the 5,878 samples at 65504, 4,779 are replaced; the rest lie in saturated stars
and in clusters. Six replaced samples lie on bright sky: single pixels on the galaxy and on star halos. The cluster of
five touching bright pixels at x 2796, y 1827 keeps four of them.

Under **Fraction** at 0.50, about 24,400 samples are replaced as hot pixels, 24,101 of them also under **Sigma**, and
about 60 as cold ones. The pixel at x 2712, y 1649 becomes 4000, the median of every filter around it. The cluster
keeps only its middle pixel, which **5x5** removes, and about one bright star in six loses a pixel near its peak.

The pair shows the core of the galaxy, from x 2268 to 3283 and from y 1445 to 1978 of the frame, at 100 % in the
view's [Autostretch](../../reference/glossary.md#autostretch) display mode.

```figure
images:
  - image: ../../assets/images/processes/calibration/cosmetic-correction-before.webp
    alt: >-
      A crop at 100 % of the raw frame under the label AUTOSTRETCH, gray with a fine checkered texture, the core of
      NGC 253 running diagonally up across its lower right, a few round stars, and many single white pixels scattered
      over the sky and the galaxy alike.
    label: Before
  - image: ../../assets/images/processes/calibration/cosmetic-correction-after.webp
    alt: >-
      The same crop after the correction, the single white pixels gone, the stars and the galaxy as they were, and the
      small bright cluster near the core of the galaxy still there, with four of its five pixels.
    label: After
caption: >-
  The core of NGC 253 on a raw light at 100 %, before and after Apply at the defaults, both in the Autostretch display
  mode.
```

## Starting points

| Situation | Start | Then adjust |
| --- | --- | --- |
| A raw light without darks | The defaults, on the mosaic | Raise a **Sigma** in steps of 0.5 when single pixels of the grain change at 100 %. |
| Defects left after calibration | The defaults | Lower one **Sigma** in steps of 0.5 until the defects you see are gone. |
| Clusters of touching hot pixels | **Fraction** with **5x5** | Check the star cores, and return to **3x3** when they change. |
| A correction that looks abrupt | **Amount** at 1.00 while you set the thresholds | Lower **Amount** once the right samples are found. |

## When it goes wrong

!!! warning "Under Fraction, star cores can be replaced"
    **Fraction** compares each sample with every sample of its window, whatever it is. In a raw mosaic one color's site
    in a bright star can stand more than twice above the others, and so can the peak of a small star above the sky.
    Keep **Sigma** unless clusters of defects need **Fraction**, check the stars at 100 % before you apply, keep
    **3x3**, and raise the hot **Fraction** when they change.

**Apply** is disabled
:   **Cause.** **Hot Pixels** and **Cold Pixels** are both unchecked.
:   **Fix.** Check at least one of them.

A defect you can see stays
:   **Cause.** Its threshold is too high, it belongs to a cluster - which **Sigma** leaves and which sets the median of
    a **Fraction** window - **Amount** is below 1, or **Channel** leaves it out.
:   **Fix.** Check that its group is checked, lower its threshold, choose **Fraction** with **5x5** for a cluster, return
    **Amount** to 1.00, and check **Channel**.

Thousands of ordinary pixels change
:   **Cause.** At low thresholds the grain passes the tests, and under **Fraction** a raw light's color steps too. On
    the worked example, **Sigma** at 3 replaces about 400,000 samples, **Fraction** at 0.20 about 377,000.
:   **Fix.** Start again from the defaults, and move a threshold only as far as the defects you see need.

Colors shift around corrected pixels
:   **Cause.** A component of another [color model](../../reference/glossary.md#color-model) was corrected and
    converted back, the three channels replaced different pixels, or a raw frame was corrected after the debayer.
:   **Fix.** Choose **RGB**, and correct a raw frame on its mosaic, before the debayer.

Samples that are not numbers, or infinite ones, are still there
:   **Cause.** They are left out of every window and left in place.
:   **Fix.** Replace them, or crop them away, before the correction.

The border of the image differs from its middle
:   **Cause.** The windows are cut at the edges and hold fewer samples there.
:   **Fix.** Check the whole frame, and crop the border if it shows.

## Related

- [Image Calibration](image-calibration.md), whose cosmetic correction finds the defects in the master dark and
  repairs a mosaic from pixels of the same color.
- [Debayer](debayer.md), the step after the correction of a raw mosaic.
- [Median Filter](../noise-reduction/median-filter.md), which replaces every sample with the median of its window.
- [Image Registration](../registration-alignment/image-registration.md) and
  [Image Stacking](../stacking-integration/image-stacking.md), the steps after calibration.
- [Masks](../../interface/masks.md) and [Image History](../../interface/image-history.md), to protect the stars and to
  undo the step.
- [Tasks](../../interface/tasks.md), for the preview, the preview area and what every task shares.

## Credits

- The selection networks of the 3x3 to 9x9 windows are [RawTherapee](https://github.com/Beep6581/RawTherapee)'s, by
  Flössie and Ingo Weyrich, from a file that states "Copyright (c) 2004-2010 Gabor Horvath", as
  [librtprocess](https://github.com/CarVac/librtprocess) carries them, under the GNU General Public License, version 3
  or any later version. AfterNight copies them unchanged apart from their names, and its copy is a derived work
  distributed under that license. The general selection that serves every other window, the tests and their
  thresholds are AfterNight's. **About > About AfterNight** credits them.

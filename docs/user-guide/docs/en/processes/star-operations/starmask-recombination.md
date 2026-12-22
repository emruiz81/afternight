---
kind: process
stage: finish
menu: Process > Star Processing > Starmask Recombination
summary: >-
  Puts a stars image back on a matching starless image by addition or by screen, at a strength, everywhere or through
  a mask image or a mask painted from a star profile, and opens the result as a new image.
data_in: nonlinear
data_out: nonlinear
destructive: false
preview: real-time
sequences: false
masks: none
external: none
glance:
  enabled: >-
    Always. The task chooses its images itself and opens without an active image, as a page of its own beside other
    tasks. Preview and OK wait for a starless image and a stars image, and the profile controls for a profile with
    stars.
  inputs: >-
    A starless image and a stars image of the same width, height and channels, one or three; optionally a mask image of
    their width and height with one channel or theirs, or a star profile saved by Star Profiler, an `.anstars` file,
    made on the same image.
  outputs: >-
    One new image named after the two images with " - MERGED", beside the starless image, in the higher of their two
    pixel types. The inputs and a profile file stay as they are. No file is written.
  state: >-
    A starless image and a stars image of the same stretched image, aligned and at the same stage, each processed on
    its own; a profile detected before anything cropped, resized or rotated that image.
derived: true
---
# Starmask Recombination

Starmask Recombination puts the stars back on a [starless image](../../reference/glossary.md#starless-image) after you
have processed each on its own. It adds the stars image to the starless one, or screens it over it, at a strength you
choose, its edges tightened first if you ask. A [mask](../../reference/glossary.md#mask) limits where the stars
return: an image of your own, or one painted from a star profile, an area for each star. The
[task](../../reference/glossary.md#task) chooses its images itself, and opens without an
[active image](../../reference/glossary.md#active-image).

**OK** opens the result as a new image beside the starless image and closes the task. The starless image, the
stars, the mask and the profile file stay as they were. The result is recorded as nonlinear.

```figure
image: ../../assets/images/processes/star-operations/starmask-recombination.webp
alt: >-
  The Starmask Recombination task's column. At its top the compact readout of the preview: a small histogram, the
  clipped fractions, and Min, Max, Mean, Median and StdDev with their change from the starless image, the median at
  0.2763. Below it the column's header, the Preview box ticked, Preview area unticked and the Processed button, then
  three sections. Images: Starless Image at RGB - starless and Stars Image at RGB - star mask. Recombination: Blend at
  Add, Stars Strength at 1.00 and Tighten Edges at 0.00, each with its slider. Mask: Mask at None beside a dimmed
  Invert check box, a dimmed Mask Image reading NO IMAGE between arrows, and the dimmed heading Stars Profile, cut off
  by the footer. Reset, Close and OK stand in the footer.
caption: >-
  Starmask Recombination with the starless Carina image and the star image Starnet++ made from it, added back at full
  strength without a mask. The readout at the top is counted from the sum OK writes.
```

## Before you start

- Make the two images from one image, at the same stage, so they are aligned pixel for pixel and of the same size
  and channels. The task does not align, resample or match them.
- Match **Blend** to how the stars were taken out. Starnet++'s **Subtractive Mask** is added back; its
  **Unscreen Star Layer**, and the reduced stars of Star Reduction, are screened back.
- Keep floating-point images when added stars may go above 1. A pair that includes an integer image is added as
  [fractions of full scale](../../reference/glossary.md#fraction-of-full-scale), and the result is held at 1.
- Use still images. The task is made for one image, not a [sequence](../../reference/glossary.md#sequence).
- A mask image must have the pair's width and height, and one channel or as many as the pair. The mask on a view
  does not count here.
- Make a profile with [Star Profiler](../registration-alignment/star-profiler.md) on that image, before anything
  crops, resizes or rotates it, and save it. Its positions are not checked against the images.

## Steps

1. **Open the task.** Choose **Process > Star Processing > Starmask Recombination**, or find it in the
   [command palette](../../interface/command-palette.md) with ++ctrl+k++. The task opens as a page: the canvas at the
   left says "Choose the images to see the result", and the column at the right holds its controls. Its image boxes
   read `<--NO IMAGE-->`, and **Preview** and **OK** are disabled.
2. **Choose the images.** Pick the starless image in **Starless Image**, which becomes the task's target, and the
   stars in **Stars Image**. **Preview** and **OK** enable, and the canvas shows the result.
3. **Choose how the stars come back.** Leave **Blend** at **Add** for stars taken out by subtraction, or choose
   **Screen** for an unscreened star layer. Lower **Stars Strength** to dim the stars, raise it to brighten them.
4. **Tighten the stars, if their edges are wide.** Raise **Tighten Edges** in small steps.
5. **Limit where the stars return, if you want.** In **Mask**, choose **Image** and pick a mask in **Mask Image**:
   white puts the stars back, black keeps the starless image. Or choose **Star Profile**.
6. **Load a profile for a profile mask.** Choose **...** and pick the `.anstars` file, or type its path in **Path**
   and leave the field. **Current Stars** shows how many stars it holds. **Stars Filter** keeps a part of them.
7. **Shape the profile's mask.** Leave **Shape** at **Binary Areas** and adjust **Scale Factor** and **Soften
   Edges**, or choose a falloff and adjust **% Pixel Increase** and **Pixel Increase**. **Invert** swaps where the
   stars return.
8. **Check at 100 %.** Zoom the canvas into bright cores, halos and the mask's edges, and hold ++space++ over it to
   see the starless image. **Show Star Profiles** draws a profile's areas over the canvas.
9. **Choose OK.** Choose **OK** in the column's footer, or press ++ctrl+enter++. The result opens beside the
   starless image as `<starless> - <stars> - MERGED`, and the task closes.

## Controls

The canvas, its floating toolbar and the run in the column are those of every task: see
[Tasks](../../interface/tasks.md). The original the canvas switches to is the starless image, and its display
follows the starless image's view.

```controls
window: Starmask Recombination
controls:
  - name: Starless Image
    kind: combo
    default: "<--NO IMAGE-->"
    options: ["<--NO IMAGE-->", Every open image or sequence]
    effect: Chooses the base the stars are put back on. It becomes the task's target, gives the result its first name, its header and its record, and sets the preview's display.
    range: The list holds every open view, whatever its size, channels, pixel type or state. The same image may be picked in more than one box.
    tradeoff: A pair that is not aligned, or not at the same stage, gives doubled, shifted or missing structure.
    scope: The preview, a snapshot and OK. Its view is never changed.
    persistence: Until the task closes. Closing the image returns the box to `<--NO IMAGE-->`.
  - name: Stars Image
    kind: combo
    default: "<--NO IMAGE-->"
    options: ["<--NO IMAGE-->", Every open image or sequence]
    effect: Chooses the stars put back, as the image its view shows when a run is asked for. A profile's mask is painted at its size.
    range: The run refuses an image whose width, height or channels differ from the starless image's.
    tradeoff: Whatever it holds besides stars comes back too, where the mask lets it. A pixel type higher than the starless image's becomes the result's.
    scope: The preview, a snapshot and OK, cropped to a preview area as the starless image is.
    persistence: Until the task closes. Its name is the second part of the result's.
  - name: Blend
    kind: combo
    default: Add
    options: [Add, Screen]
    effect: Add puts the stars back by addition, equation (1). Screen puts them back by a screen, equation (2), which gives back exactly the image an unscreen took them out of.
    range: Screen reads both images as fractions of full scale, two floating-point images of a physical quantity included.
    tradeoff: The wrong one makes stars too bright, Add over an unscreened layer, or too dim, Screen over a subtracted one.
    persistence: Until the task closes. **Reset** returns it to **Add**.
  - name: Stars Strength
    kind: spinbox
    default: "1.00"
    widget: {min: 0, max: 2, step: 0.05, decimals: 2}
    effect: Multiplies every stars sample before it is put back. 1 puts the stars back as they are, 0 puts back none, above 1 brightens them.
    tradeoff: Above 1, bright cores reach 1 sooner and flatten for fractions.
    persistence: Until the task closes. **Reset** returns it to 1.
  - name: Tighten Edges
    kind: spinbox
    default: "0.00"
    widget: {min: 0, max: 2, step: 0.03, decimals: 2}
    effect: Darkens the edges of the stars before they are put back, by subtracting their edge strength, equation (3). Higher shrinks halos more.
    range: Beyond every edge of the frame the edge is read against 0.
    tradeoff: Too high, it leaves dark rims, erases edges and fringes colors. The frame's borders can darken a little.
    scope: The whole stars image, every channel on its own, before the strength and the mask.
    persistence: Until the task closes. **Reset** returns it to 0.
  - name: Mask
    kind: combo
    default: None
    options: [None, Image, Star Profile]
    effect: Chooses where the stars return. None puts every star back, Image weighs them by **Mask Image**, and Star Profile by a mask painted from the profile's stars.
    enabled: Image enables **Mask Image**, Star Profile the profile's controls. Loading a profile chooses Star Profile.
    persistence: Until the task closes. **Reset** returns it to None.
  - name: Invert
    kind: check
    default: "Off"
    effect: Off, white takes the stars and black keeps the starless image. On, the mask is read the other way round.
    range: The mask is held between 0 and 1 first, then inverted.
    enabled: While **Mask Image** names an image, or a profile with stars is loaded.
    tradeoff: The wrong way round, it puts stars back where they should stay out.
    persistence: Until the task closes. **Reset** turns it off.
  - name: Mask Image
    kind: combo
    default: "<--NO IMAGE-->"
    options: ["<--NO IMAGE-->", Every open image or sequence]
    effect: Chooses an image that weighs, pixel by pixel, between the starless image and the recombined one.
    range: It must have the pair's width and height. One channel weighs every channel, and as many channels as the pair weigh each channel by its own. Its samples are read as fractions of full scale and held between 0 and 1.
    enabled: With **Image** in **Mask**.
    tradeoff: A color mask can weigh the channels differently and shift star colors.
    scope: This task only, cropped to a preview area as the pair is. The mask on a view is not used.
    persistence: Until the task closes.
  - name: Path
    kind: field
    default: ""
    effect: Names the profile file. It is read in the background when you leave the field, and the last request wins. Empty, the profile is unloaded.
    range: An `.anstars` file of Star Profiler. Each star is an ellipse of its fit.
    enabled: With **Star Profile** in **Mask**.
    scope: The star list and the mask. The file itself is never written.
    persistence: Until the task closes. The history of the result does not record the path.
    note: A file that cannot be read shows "Could NOT load the star profile file. Error message:" and the reason, under **Load Star Profile**. The list is then empty, and a run puts every star back.
  - name: "..."
    kind: button
    default: ""
    effect: Opens a file dialog, **Load star profile...**, that shows `.anstars` files, writes the file you choose into **Path** and reads it.
    persistence: The dialog opens in the folder you used last, also in a later session.
  - name: Reload stars profile file
    kind: button
    default: ""
    effect: Reads the file in **Path** again, which brings back the stars a **Stars Filter** removed.
    enabled: While **Path** holds text.
  - name: Unload stars profile
    kind: button
    default: ""
    effect: Empties **Path**, closes an open **Stars Filter** and unloads the star list, so a run puts every star back.
    enabled: While **Path** holds text.
  - name: Current Stars
    kind: readout
    default: "0"
    effect: Shows how many stars the list holds. While a **Stars Filter** previews into the task's preview, it shows the filtered count.
    tradeoff: At 0 no mask is painted and the whole stars image comes back, even when the file was read.
  - name: Stars Filter
    kind: button
    default: ""
    effect: Opens the **Stars Filter** dialog, which keeps a part of the list, as in [Star Profiler](../registration-alignment/star-profiler.md).
    enabled: While both images are chosen, **Star Profile** is chosen and the list holds stars.
  - name: Show Star Profiles
    kind: check
    default: "On"
    effect: Draws each star of the list over the preview, at the size **Scale Factor** gives it. It changes nothing OK writes.
    enabled: While the list holds stars. It draws only while the preview is shown.
    persistence: Until the task closes. **Reset** leaves it as it is.
  - name: Shape
    kind: combo
    default: Binary Areas
    options: [Binary Areas, Bell, Truncated Bell, Linear, Truncated Linear, Cubic, Quadratic]
    effect: Chooses the area of each star. **Binary Areas** paints a filled ellipse of the star's fit, then softens it. Every other choice paints a round falloff from the center, by the formula of table (6).
    enabled: While the list holds stars. **Binary Areas** enables **Soften Edges**, the falloffs **% Pixel Increase** and **Pixel Increase**.
    tradeoff: The falloffs are round, so they drop the shape and angle of a star. Where areas overlap, the larger value counts.
    persistence: Until the task closes. **Reset** returns it to **Binary Areas**.
  - name: Scale Factor
    kind: spinbox
    default: "1.00"
    widget: {min: 0, max: 2, step: 0.05, decimals: 2}
    effect: Multiplies the axes of each **Binary Areas** ellipse, equation (4). Higher gives larger areas.
    range: At 0, a run with **Binary Areas** and a profile is refused with "the size scale is finite and positive".
    enabled: While the list holds stars.
    tradeoff: Large areas merge in a crowded field and bring back more of the stars image around them.
    persistence: Until the task closes. **Reset** returns it to 1.
  - name: Soften Edges
    kind: spinbox
    default: "2.00"
    widget: {min: 0, max: 10, step: 0.03, decimals: 2}
    effect: Blurs the ellipses of **Binary Areas** with a Gaussian of this standard deviation, in pixels. At 0 the edges stay hard.
    enabled: With **Binary Areas** and a list with stars.
    tradeoff: Wide softening also brings back the stars image's background around each star.
    persistence: Until the task closes. **Reset** returns it to 2.
  - name: "% Pixel Increase"
    kind: spinbox
    default: "0.50"
    widget: {min: 0, max: 1, step: 0.03, decimals: 2}
    effect: Multiplies the star's larger full width to give the falloff's radius, equation (5). 0.50 is half the width, not an increase of half.
    range: A value below 0.01 counts as 0.01.
    enabled: With a falloff in **Shape** and a list with stars.
    persistence: Until the task closes. **Reset** returns it to 0.5.
  - name: Pixel Increase
    kind: spinbox
    default: "0"
    widget: {min: 0, max: 20, step: 1}
    effect: Adds this many pixels to the falloff's radius, after **% Pixel Increase**.
    enabled: With a falloff in **Shape** and a list with stars.
    persistence: Until the task closes. **Reset** returns it to 0.
  - name: Preview
    kind: check
    default: "On"
    effect: Shows the recombined image in the canvas, as in every task.
    enabled: While a starless image and a stars image are chosen. It stands in the column's toggles row, and is disabled while OK runs.
    tradeoff: Each change puts the stars back again, and paints a profile's mask again over the whole frame.
    persistence: Until the task closes. **Reset** leaves it as it is.
  - name: OK
    kind: button
    default: ""
    effect: Puts the stars back through the mask and opens the result beside the starless image as `<starless> - <stars> - MERGED`. The task then closes.
    enabled: While a starless image and a stars image are chosen. The run checks that they match. While a run works **Cancel** stands in its place.
    tradeoff: The result is a full new image, and an integer image or mask is copied to floating point first. A profile's mask is painted at the full size.
    scope: The whole image, with every setting as it is when you press it. A change made afterwards reaches the next run only.
    persistence: >-
      The new image's history starts with a **Starmask Recombination** step that reads `Starmask Recombination:
      Image created from starless image '<starless>' and starmask image '<stars>' using operation add`, or `screen`,
      followed by the strength, the tightening and the mask when they apply.
  - name: Close
    kind: button
    default: ""
    effect: Closes the task without a run, as in every task. ++esc++ does the same.
    note: An image made by an earlier OK or a snapshot stays as it is.
  - name: Reset
    kind: button
    default: ""
    effect: Returns **Blend**, **Stars Strength**, **Tighten Edges**, **Mask**, **Invert** and the profile mask's settings to their defaults.
    range: It leaves the images, **Mask Image**, **Path**, the star list, **Show Star Profiles** and **Preview** as they are.
```

## How it works

1. When a run is asked for, the task reads the stars and a mask image, each cropped to the
   [preview area](../../reference/glossary.md#preview-area) when there is one, beside the starless image, which is its
   target. A profile's mask is painted from the list over the whole stars image, one channel of 32-bit floating point,
   and cropped the same way.
2. It refuses a pair whose width, height or channels differ, an image of other than one or three channels, and a
   mask of another size.
3. Both images are read in one way. Two floating-point images that state a
   [physical quantity](../../reference/glossary.md#physical-quantity), as a floating-point
   [FITS](../../reference/glossary.md#fits) file does, are read as they are for **Add**. Any other pair, and every
   pair **Screen** reads, is read as fractions of full scale. The mask is always read as fractions.
4. The stars' edges are tightened first, then each stars sample is multiplied by the strength, added or screened in
   double precision, held at 1 for fractions, blended over the starless image by the mask, and written once in the
   higher of the two [pixel types](../../reference/glossary.md#pixel-type), rounded to the nearest code.
5. The result keeps the starless image's [header cards](../../reference/glossary.md#header-card), acquisition data,
   exposure included, and [plate solution](../../reference/glossary.md#plate-solution). Its
   [lineage](../../reference/glossary.md#lineage) adds the recombination, and it is recorded as nonlinear with the
   operation `starmask-recombination`.

### Model

Let \(B\) be a sample of the starless image, \(S\) the stars sample at the same place after equation (3), \(s\) the
value of **Stars Strength** and \(A\) the mask value there, held between 0 and 1. **Add** and **Screen** give

\[ R = \min(B + s\,S,\ 1) \tag{1} \]

\[ R = \min\bigl(1 - (1 - B)(1 - s\,S),\ 1\bigr) \tag{2} \]

where two images of physical quantities added are not held at 1. With \(E(S)\) the sum of the absolute values of the
four 3 by 3 Sobel responses of the stars, horizontal, vertical and the two diagonals, in their own channel, and
\(\tau\) the value of **Tighten Edges**, the stars put back are \(S - 0.05\,\tau\,E(S)\), held between 0 and 1 for
fractions (3). Through the mask, the result is \(O = B\,(1 - A) + R\,A\), and with **Invert**, \(A\) is replaced by
\(1 - A\). Without a mask, \(O = R\).

A star of full widths \(W_x\) and \(W_y\), its [FWHM](../../reference/glossary.md#fwhm) along its two axes, gets with
**Binary Areas** and **Scale Factor** \(k\) a filled ellipse of axes

\[ 4\,k\,W_x \quad\text{and}\quad 4\,k\,W_y \tag{4} \]

turned by its fitted angle and blurred by **Soften Edges**. A falloff takes \(p\) of **% Pixel Increase** and \(q\)
pixels of **Pixel Increase** for the radius

\[ \rho = p \max(W_x, W_y) + q \tag{5} \]

and gives a pixel at the distance \(d\) the value below, over the square of \(3\rho\) on each side of the center. A
star whose larger width is over 50 pixels is not painted by a falloff.

| Shape | Value at the distance \(d\) (6) |
| --- | --- |
| Bell | \( e^{-d^2 / 2\rho^2} \) |
| Truncated Bell | \( \min\bigl(1,\ e^{1/2}\,e^{-d^2 / 2\rho^2}\bigr) \) |
| Linear | \( \max\bigl(0,\ 1 - d / 3\rho\bigr) \) |
| Truncated Linear | \( \min\bigl(1,\ \max(0,\ 1.5 - 1.5\,d / 3\rho)\bigr) \) |
| Cubic | \( \max\bigl(0,\ 1 - (d / 3\rho)^3\bigr) \) |
| Quadratic | \( \max\bigl(0,\ 1 - (d / 3\rho)^4\bigr) \) |

The pixel types rank from 8-bit signed up to 64-bit floating point, signed before unsigned and integer before
floating point. The mask does not change the result's type.

### Boundaries

- A pair whose size or channels differ is refused with "the star image does not have the starless image's size and
  channels", and an image of other than one or three channels with "a recombination reads one channel or three". A
  mask image of another size or channel count is refused with "the mask is not one channel or the images' channels
  at their width and height".
- A profile's positions are not checked against the images. Areas outside the frame are cut off, and a profile of
  another image puts the areas in the wrong places. A list without stars paints no mask, and the whole result comes
  back.
- A pixel the stars or the mask marks as invalid keeps the starless image's samples. A sample that is not a number
  in a valid pixel stops the run with "a source holds a sample that is not finite in a pixel its validity admits".
- There is no lower limit: an integer result stops at the ends of its type.
- A stopped run writes nothing.

### Worked example

The two images come from the Carina [master](../../reference/glossary.md#master) after Histogram Transformation with
**Shadows** and **Midtones** at 0.02: [Starnet++](starnet.md) made the starless image and, with **Subtractive Mask**,
the star image. Choose them, leave every other control at its default and choose **OK**.

A pixel where the starless image holds 0.36 and the stars 0.14 becomes 0.50 by equation (1). At **Stars Strength**
0.5 it becomes 0.43. Through a mask pixel of 0.25 the full sum gives \(0.36 + 0.25 \times 0.14 = 0.395\), and with
**Invert** on \(0.36 + 0.75 \times 0.14 = 0.465\). Had Starnet++ made **Unscreen Star Layer** instead, its layer at
that pixel would be \(0.14 / 0.64 \approx 0.219\), and **Screen** by equation (2) gives back 0.50.

```figure
images:
  - image: ../../assets/images/processes/star-operations/starmask-recombination-before.webp
    alt: A crop at 100 % of the middle of the starless Carina image, the nebula and its dark lanes with no stars.
    label: Before
  - image: ../../assets/images/processes/star-operations/starmask-recombination-after.webp
    alt: The same crop of the new merged image, the same nebula with its field of stars back in place.
    label: After
caption: >-
  The middle of the starless Carina image at 100 %, and of the image OK made by adding its stars back without a mask.
  Both crops are shown in the Linear display mode.
```

## Starting points

| Situation | Start | Then adjust |
| --- | --- | --- |
| Every star back | Floating-point images, **Blend** matching how the stars were taken out, no mask | Look at cores and halos at 100 %, then **Stars Strength**. |
| Stars back only in places | **Mask** at **Image**, a grayscale mask of the pair's size | Look at the mask's edges at 100 %. Tick **Invert** only for a mask drawn the other way round. |
| Only the stars of a profile | **Mask** at **Star Profile**, **Binary Areas** at its defaults | Filter the list, then **Scale Factor**, then **Soften Edges**. |
| Halos come back too wide | **Tighten Edges** at 0 | Raise it in small steps at 100 %. |

## When it goes wrong

!!! warning "Without stars in the list, every star comes back"
    With **Star Profile**, no profile, a file that could not be read, a profile with no star or a filter that kept
    none paints no mask, and the whole stars image comes back. Check **Current Stars** before OK.

Stars come back too bright or too dim
:   **Cause.** **Blend** does not match how the stars were taken out: an unscreened layer added, or a subtracted one
    screened.
:   **Fix.** Choose **Screen** for an unscreened layer and **Add** for a subtractive one, then **Stars Strength**.

"the star image does not have the starless image's size and channels"
:   **Cause.** The two images differ in width, height or number of channels.
:   **Fix.** Make both from the same image, cropped and resized alike, with the same channels.

"Could NOT load the star profile file. Error message:" with a reason
:   **Cause.** The file in **Path** is not a profile the task can read.
:   **Fix.** Choose an `.anstars` file saved by Star Profiler, or detect the stars again there and save them.

The areas miss the stars
:   **Cause.** The profile was made on another image, or one of the images was cropped, resized or rotated after it.
:   **Fix.** Detect the profile again on the image the two images came from, as it is now.

Dark rims or colored borders around stars
:   **Cause.** **Tighten Edges** is too high.
:   **Fix.** Lower it, and look at the stars and the frame's borders at 100 %.

Bright cores are flat at the top
:   **Cause.** The pair includes an integer image, or one in fractions of full scale, so the result is held at 1.
:   **Fix.** Convert both images to floating point first, or lower **Stars Strength**.

## Related

- [Starnet++](starnet.md), to make the starless image and a stars image to put back.
- [Star Profiler](../registration-alignment/star-profiler.md), to detect, filter and save a profile.
- [Star Reduction](star-reduction.md), to make the stars smaller instead of separating them.
- [Star Mask](star-mask.md), to make a mask image of the stars for **Mask Image**.
- [Tasks](../../interface/tasks.md), for the preview and what every task shares.

## Credits

- The six falloff shapes of a shaped star mask, their reach of three radii and the larger value kept where stars
  overlap are adapted from the star mask of [DeepSkyStacker](https://github.com/deepskystacker/DSS), Copyright (c)
  2006-2019 Luc Coiffier and Copyright (c) 2018-2023 David C. Partridge, Tony Cook, Mat Draper, Simon C. Smith,
  Vitali Pelenjow, Michal Schulz and Martin Toeltsch, under the BSD 3-Clause License, whose notice **About >
  About AfterNight** reproduces.

---
kind: process
menu: Process > Utilities > Image Compare
summary: >-
  Shows two open images of the same size at the same pixel positions, one at a time, split by a divider, in turn or
  as their difference, measures how far apart they are in each channel, and changes neither.
search: [before and after, blink, compare two images]
data_in: either
data_out: either
destructive: false
preview: real-time
sequences: false
masks: none
external: none
glance:
  enabled: >-
    An image or a sequence view is active, no Image Compare task is open on it yet, and no task that needs the image
    for itself is open on it. The task opens as a page of its own, beside other tasks.
  inputs: >-
    The active image as Image 1, and another open image of exactly its width and height as Image 2. Their pixel types,
    states and headers may differ; the difference and its figures need the same channels.
  outputs: >-
    Nothing but what the page shows. Both images, their histories and their files stay as they were. Take snapshot can
    open a copy of Image 1.
  state: >-
    Two versions of one image on the same pixel grid: before and after a process, two processing choices, or two
    registered frames.
derived: false
---
# Image Compare

Image Compare shows two open images of the same size at the same pixel positions, so you can see what a process
changed or whether two frames line up. Toggle mode shows one image at a time, two split modes show one on each side
of a divider you drag, **Blink** shows them in turn, and **Difference** shows how far apart they are, sample by
sample, times a gain. The [task](../../reference/glossary.md#task) also measures that difference in each channel,
and each image has its own histogram.

The task has no **Apply**. It changes neither image, adds no step to a
[history](../../reference/glossary.md#history) and writes no file.

```figure
image: ../../assets/images/processes/analysis/image-compare.webp
alt: >-
  The Image Compare task's column, scrolled down. At its top the compact readout: a small histogram, the clipped
  fractions, the astrometry line Solved 1.095″/px · SIP 4/4, and Min, Max, Mean, Median and StdDev, each with a change
  of ±0. Below it the column's header, Preview area unticked and the Image 1 toggle, then the histogram captioned Image
  2: RGB-linear, a spike at its left edge with its clipping in its corner, the histogram toolbar, and the Mode row of
  five buttons with the second one, the horizontal split, pressed. Gain at 1.0 and Blink Interval at 500 ms are
  grayed. The Difference box reads "The images differ: the largest difference is 0.8526." over rows R, G and B of
  Mean, RMS and Max: means of 0.2765, 0.2657 and 0.2769, RMS of 0.2915, 0.2814 and 0.2957, and maxima of 0.7325,
  0.8526 and 0.7325. Image 2 at RGB-linear stands under it, and Close alone in the footer.
caption: >-
  Image Compare with the Carina master after Histogram Transformation as Image 1 and the linear master as Image 2,
  split side by side, the column scrolled to the Difference box: what the stretch added, channel by channel.
```

## Before you start

- Bring the two images onto one pixel grid first: register them and crop them alike. The task offers only images
  of the same width and height, and checks nothing else: not the registration, the
  [WCS](../../reference/glossary.md#wcs), the crop, the exposure or the background.
- Compare like with like: the same [processing state](../../reference/glossary.md#processing-state), the same
  display channel, zoom and display mode. A difference at an edge or in brightness can come from the pairing rather
  than from a process.
- To judge brightness by eye, choose **Linear** in **Display Mode**. In
  [Autostretch](../../reference/glossary.md#autostretch) each image is stretched by its own statistics, which hides a
  difference of scale. The figures of the **Difference** box come from the samples and are the same in either mode.
- Neither image is changed, and a [mask](../../reference/glossary.md#mask) on either view plays no part.
- A [sequence](../../reference/glossary.md#sequence) takes part through the frame its view shows. Two sequences are
  not paired frame by frame.

## Steps

1. **Open the task.** Make the first image the [active image](../../reference/glossary.md#active-image) and choose
   **Process > Utilities > Image Compare**, or find it in the [command palette](../../interface/command-palette.md)
   with ++ctrl+k++. The canvas shows the image labelled IMAGE 1. **Image 2** reads `<--NO IMAGE-->`.
2. **Choose the second image.** Pick it in **Image 2**, which lists only the open images of exactly Image 1's width
   and height. The **Difference** box measures the two at once.
3. **Switch between the two.** With **Toggle mode (click to switch between images)** pressed, choose the **Image 1**
   toggle beside **Preview area**, or hold ++space++ over the canvas. The canvas and the histogram turn to IMAGE 2,
   and back.
4. **Split the canvas.** Press **Horizontal split (side by side with draggable divider)** or **Vertical split
   (top/bottom with draggable divider)**. Drag the divider across stars, background and nebula, double-click it to
   center it again, and right-click the canvas to swap the sides.
5. **Look at the difference.** Press **Difference (how far apart the two images are, times Gain)**. Once it is made,
   the canvas shows it labelled DIFFERENCE, black where the two images agree. Raise **Gain** until a small difference
   shows. ++space++ shows Image 1 again.
6. **Blink the two.** Press **Blink (the two images in turn, at Blink Interval)**. The canvas shows Image 1 and Image
   2 in turn, each for **Blink Interval**. A star that jumps is a registration error.
7. **Read the figures.** The **Difference** box gives each channel's **Mean**, **RMS** and **Max**, in the numbers the
   images hold: between 0 and 1 for a stacked [master](../../reference/glossary.md#master). "The two images are identical" means that no sample differs.
8. **Look at 100 %.** Choose **Zoom 100%** and hold the left button over a side of a split: the lens magnifies the
   image of that side.
9. **Close.** Choose **Close** in the column's footer, or press ++esc++. Both images, their histories and their files
   are as they were.

## Controls

The histogram toolbar is the one every task shares, without **Show histogram**: see [Tasks](../../interface/tasks.md).
Here each of its buttons, and **Plot resolution**, acts on both histograms at once. The task has no **Preview** toggle:
its canvas always shows the images.

```controls
window: The histograms
controls:
  - name: Histogram of Image 1
    kind: readout
    default: ""
    effect: Shows how the samples of Image 1 are spread between 0 and 1, with Clipping Low and Clipping High in its corner. In Toggle mode it counts the image the canvas shows, which is Image 2 while you have switched to it.
    range: Counted from the stored samples, never from the screen. The display mode, the stretch and the balance do not change it, and the clipping shares count stored samples at or below 0 and at or above 1, not what the screen clips.
    enabled: >-
      Always shown. In every mode but Toggle, with an image in **Image 2**, a caption over it names the image, as
      `Image 1: M42`.
    scope: The task only. Its lines follow the **View Channel** of the canvas's toolbar, as in every task.
  - name: Histogram of Image 2
    kind: readout
    default: ""
    effect: >-
      Shows how the samples of Image 2 are spread, counted as the first one is, under a caption that names the image,
      as `Image 2: M42 stretched`.
    enabled: Shown in every mode but Toggle, and only while **Image 2** names an image.
    scope: The task only.
```

```controls
window: The split
controls:
  - name: Divider
    kind: slider
    default: "0.5"
    widget: {min: 0, max: 1}
    effect: Dragging the line moves the border between the two images across the picture. In a horizontal split, Image 2 is right of the line and Image 1 left of it. In a vertical split, Image 2 is below it.
    range: The value is the share of the picture's width, or height, on the first side, held between 0 and 1. The line is picked up within 6 pixels of the screen on either side of it, where the pointer turns into a double arrow.
    enabled: Drawn only in a split, and only once Image 2 has been presented beside Image 1.
    persistence: Until the task closes. A double-click on the line returns it to the middle.
    note: A round handle with two arrows sits on the line, in the middle of the pane.
  - name: IMAGE 1 and IMAGE 2
    kind: readout
    default: ""
    effect: Name the image on each side. In a horizontal split IMAGE 1 is at the top left and IMAGE 2 at the top right. In a vertical split IMAGE 2 is at the bottom left.
    enabled: In the other modes one label, in the canvas's top left corner, names the image shown, DIFFERENCE for the difference.
  - name: Swap
    kind: action
    default: ""
    effect: A right click on the canvas, the **Image 1** toggle or ++space++ swaps the two sides of a split. The labels move with their images.
    range: A right click and the toggle swap until you swap again. ++space++ swaps while you hold it.
    persistence: Until the task closes, or until another mode, which puts the sides back in their order.
  - name: Lens
    kind: readout
    default: ""
    effect: Holding the left button over a side of a split opens the lens on the image of that side, and the lens follows the pointer across the line.
    note: On Image 2's side the lens magnifies the picture made of Image 2 for the screen. Near the line the lens closes, and a press on the line drags it instead of opening the lens.
```

```controls
window: Image Compare
controls:
  - name: Toggle mode (click to switch between images)
    kind: toolbutton
    default: "On"
    effect: Shows one image at a time. The **Image 1** toggle, or ++space++ or the right button held over the canvas, turns it from Image 1 to Image 2 and back.
    enabled: The five **Mode** buttons are exclusive, so one of them is always pressed.
    tradeoff: A quick way to see a small shift or a small local change, because what moves jumps.
    scope: The canvas and the histogram, which counts the image shown. The second image is shown in the channel **View Channel** names.
    persistence: Until the task closes.
    note: With **Image 2** at `<--NO IMAGE-->`, the switch shows Image 1 again under the label IMAGE 2.
  - name: Horizontal split (side by side with draggable divider)
    kind: toolbutton
    default: "Off"
    effect: Shows Image 1 left of an upright divider and Image 2 right of it, and adds the histogram of Image 2.
    enabled: Needs an image in **Image 2**. Without one the canvas shows Image 1 alone, with no divider and no label.
    tradeoff: Image 2's side is a picture made for the screen, in 8-bit gray or color, at the image's full size, in the background, and shown when it is ready. It is made again when the display mode or Image 2 changes, and in **Autostretch** that measures Image 2 again. A change of the Autostretch settings alone does not make it again. It shows what the display shows, not the precision of the samples.
    scope: The canvas and the histograms. Image 2's side is presented with the canvas's display mode, stretch settings and balance, and shows the whole image whatever **View Channel** shows of Image 1.
    persistence: Until the task closes.
  - name: Vertical split (top/bottom with draggable divider)
    kind: toolbutton
    default: "Off"
    effect: Shows Image 1 above a level divider and Image 2 below it, and adds the histogram of Image 2.
    note: In every other way it is the horizontal split turned on its side.
  - name: Difference (how far apart the two images are, times Gain)
    kind: toolbutton
    default: "Off"
    effect: Shows, in Image 1's place, the absolute difference of the two images in each channel, multiplied by **Gain**, and adds the histogram of Image 2. Where the two agree it is black. The **Image 1** toggle or ++space++ shows Image 1 again, and back.
    enabled: Needs an image in **Image 2** with Image 1's channels and numeric domain. Otherwise the canvas shows Image 1 alone, and the **Difference** box says why.
    tradeoff: The difference is a 32-bit floating image of the whole size, made in the background and shown when it is ready, and made again when **Gain** or either image changes. The canvas's display mode presents it. In **Linear** a difference of a few hundredths shows only with a gain of 20 or more; **Autostretch** stretches it by its own statistics.
    scope: The canvas only. The histograms keep counting the two images, and the figures of the **Difference** box take no gain.
    persistence: Until the task closes or another mode is pressed.
  - name: Blink (the two images in turn, at Blink Interval)
    kind: toolbutton
    default: "Off"
    effect: Shows Image 1 and Image 2 in turn, each for **Blink Interval**, and adds the histogram of Image 2.
    enabled: Needs an image in **Image 2**. Without one the canvas stays on Image 1.
    tradeoff: What moved or changed jumps without a key held. The canvas shows the two images themselves, copied into nothing, and each is drawn with the canvas's display mode.
    scope: The canvas only. The histograms do not follow the blink.
    persistence: Until another mode is pressed, which ends the blink on Image 1.
  - name: Gain
    kind: spinbox
    default: "1.0"
    widget: {min: 1, max: 1000, step: 1, decimals: 1}
    effect: Multiplies every difference the **Difference** mode shows, so that a small one can be seen. At 1 the canvas shows the difference as it is.
    enabled: Enabled in the **Difference** mode only.
    tradeoff: A difference above 1 after the gain is white in **Linear**. Raise the gain to find where a small difference lies, and read its size in the **Difference** box, which takes no gain.
    persistence: Until the task closes.
  - name: Blink Interval
    kind: spinbox
    default: "500"
    widget: {min: 50, max: 2000, step: 50}
    effect: Sets how long, in milliseconds, the **Blink** mode shows each image before it turns to the other.
    enabled: Enabled in the **Blink** mode only. A change takes effect at once.
    tradeoff: Below about 200 ms a large image may not be drawn before it is replaced.
    persistence: Until the task closes.
  - name: Image 1
    kind: combo
    default: The active image
    options: [The active image, Every other open image or sequence the task can work on]
    effect: Chooses the first image, which the canvas shows, the first histogram counts and **Take snapshot** copies.
    range: Any size, channels, pixel type or state.
    persistence: Until the task closes. Choosing another fills **Image 2** again with the images of the new size and returns it to `<--NO IMAGE-->`.
  - name: Image 2
    kind: combo
    default: "<--NO IMAGE-->"
    options: ["<--NO IMAGE-->"]
    effect: Chooses the second image, which the modes show beside, in turn with or against Image 1, which the **Difference** box measures and the second histogram counts.
    range: After `<--NO IMAGE-->` the list holds every other open view of exactly Image 1's width and height, whatever its channels, pixel type, state or header. An image of another size is left out, never resampled. The tooltip of each item gives its file, size, channels, pixel type and memory.
    enabled: The list follows the views as they open, close, change or are renamed. When the image chosen closes, or changes to another size, the box returns to `<--NO IMAGE-->` without a message.
    tradeoff: The registration, the world coordinates and the brightness are not checked. A pair off by a pixel shows as a doubled edge at the divider, a jump when you switch, or a line along every edge of the difference.
    scope: The image its view shows, which is the current frame of a sequence. Its mask plays no part.
    persistence: Until the task closes or **Image 1** changes.
```

```controls
window: The Difference box
controls:
  - name: Summary
    kind: readout
    default: Choose Image 2 to measure how far apart the two images are.
    effect: Says what the figures under it find. "The two images are identical" when no sample differs. "The images differ" with the largest difference of any channel, otherwise, followed by "of full scale" or "in the sensor's codes" when the images state either. "The two images cannot be compared sample by sample" with the reason, when their channels or numeric domains differ.
    enabled: Reads "Measuring the difference..." while it is measured, and the figures under it are dimmed.
  - name: Mean, RMS and Max
    kind: readout
    default: ""
    effect: Give, for each channel, R, G and B or K for a grayscale image, the mean of the absolute differences, their root mean square and the largest of them.
    range: In the numbers the two images hold, read in their common numeric domain. An image stated in fractions of full scale gives fractions from 0 to 1, and a raw frame the sensor's codes. A floating-point master read from a file states physical numbers with no unit, most often between 0 and 1, and its figures are those numbers. A sample either image holds no number for takes no part.
    tradeoff: The **RMS** weighs a few large differences more than the **Mean** does. A star that moved gives a large **Max** and a small **Mean**.
    scope: The two whole images, measured in the background whenever **Image 2** is chosen and again when either image changes, whatever the mode, the gain, the display or **Preview area**.
```

```controls
window: The canvas
controls:
  - name: Display Mode
    kind: radio
    default: Linear
    options: [Linear, Autostretch]
    range: It opens in the mode of the view of Image 1.
    effect: "**Linear** shows both images, and the difference, as their samples are. **Autostretch** stretches each one by its own median and deviation, with the same settings."
    tradeoff: In **Autostretch** two images of different levels can look alike, because each gets the stretch of its own statistics. Judge brightness in **Linear**.
    scope: The display only. The histograms, the figures and the images do not change.
  - name: Preview area
    kind: check
    default: "Off"
    effect: Changes nothing you see here. The canvas shows a copy of Image 1, and an area of it is still Image 1.
    enabled: It stands in the column's toggles row.
    range: Ticked, it is 600 by 600 pixels in the middle of the image, or the image's size when that is smaller.
    scope: The canvas only. The split, the difference, the figures and the histograms keep showing the whole images.
  - name: Take snapshot
    kind: toolbutton
    default: ""
    effect: Opens a new image named `<Image 1> - Image Compare - SNAPSHOT`, a copy of the samples, channels, pixel type and header of Image 1.
    range: It holds neither the split nor Image 2 nor the difference nor the display stretch. A mask on Image 1 changes nothing in it.
    scope: The images compared stay as they were. The new image's history starts with an Image Compare step that has no description.
    persistence: Each press opens another image. Closing the task leaves them open.
```

## How it works

1. The task opens on the active image as Image 1, and lists for Image 2 every other open view of exactly its width
   and height.
2. The canvas shows a copy of Image 1. In Toggle and Blink, Image 2 is the image the canvas turns to; in a split it
   is presented for the screen in the background and drawn on one side of the divider.
3. Whenever Image 2 is chosen, the two are subtracted in the background, sample by sample and channel by channel, each
   sample read as the number its [numeric domain](../../reference/glossary.md#numeric-domain) says it is. The absolute differences give the **Mean**, **RMS** and
   **Max** of each channel.
4. In **Difference**, that difference times **Gain** is a 32-bit floating image the canvas presents in Image 1's
   place, with its own display mode.
5. Each image is counted into its own histogram from its stored samples. Neither image, nor its header, history or
   file, is changed. **Take snapshot** copies Image 1 and opens the copy.

### Boundaries

- An image of another size is left out of **Image 2**, never resampled or cropped. The task corrects no shift,
  rotation, distortion, background or color, so a seam or a registration error of a mosaic shows, and stays.
- A grayscale image and a color one, or two images whose numeric domains differ, are shown side by side but not
  subtracted: the **Difference** box says why, and the **Difference** mode shows Image 1 alone.
- The [pixel type](../../reference/glossary.md#pixel-type) may differ: a 16-bit frame and its 32-bit copy differ by
  nothing. The world coordinates, the crop origin and the exposure are not checked.
- Image 2's side of a split is an 8-bit picture for the screen. Read values in the **Difference** box, the
  histograms, Image Statistics or the lens on Image 1, not from that side.
- Nothing is applied, so nothing can be undone. The difference is not an image you can keep: Image Blend's
  **Difference** mode or Pixel Math makes one.

### Worked example

Image 1 is the Carina master after Histogram Transformation with **Shadows** and
**Midtones** at 0.02, and Image 2 the same master as it was, linear. With **Horizontal split (side by side with
draggable divider)** pressed and **Display Mode** at **Linear**, the left half shows the nebula and the right half is
nearly black. The upper histogram peaks near 0.28, where the [stretch](../../reference/glossary.md#stretch) put the
background, and the lower one is a spike at its left edge, where the median of 0.028 sits. Most of the pixels are
background, so the **Mean** of each channel in the **Difference** box lies near the distance between the two peaks.

## Starting points

| Situation | Start | Then adjust |
| --- | --- | --- |
| Did a process change only what it should? | A duplicate made before the process as Image 2, **Difference**, **Linear** | Raise **Gain** until the change shows, and read its size in the **Difference** box. |
| Do two frames line up? | **Blink** at 500 ms, at 100 %, with one channel in **View Channel** | A star that jumps is a registration error. Lower **Blink Interval** for a small shift. |
| Two stretches of one image | A split in **Autostretch**, for structure | Return to **Linear** before you judge brightness. |
| Is a copy, or a converted file, the same image? | Image 2 the copy, any mode | The **Difference** box reads "The two images are identical", or gives the largest difference. |

## When it goes wrong

!!! warning "The same size is not the same pixel grid"
    **Image 2** lists every image of Image 1's width and height. Register and crop the two alike first, or what you
    see at the divider or in the difference is the pairing and not the process.

The image you want is not in Image 2's list
:   **Cause.** It is Image 1 itself, or its width or height differs from Image 1's.
:   **Fix.** Register, crop or resize it to Image 1's grid, or choose it as **Image 1** instead.

A split, Blink or Difference shows Image 1 alone
:   **Cause.** **Image 2** reads `<--NO IMAGE-->`, or the image it named closed or changed size. In Difference, the
    two images may not be comparable sample by sample.
:   **Fix.** Choose the second image again in **Image 2**, and read the **Difference** box.

The Difference box says the two images cannot be compared
:   **Cause.** One is grayscale and the other color, or their channels or numeric domains differ.
:   **Fix.** Make the two alike first: take one channel of the color image with Extract Red Channel or its kin, or
    compose a color image with Channel Composition, and choose it in **Image 2**.

The difference looks black, but the figures are not zero
:   **Cause.** In **Linear** a difference of a few thousandths is too dark to see.
:   **Fix.** Raise **Gain**, or choose **Autostretch** in **Display Mode**.

The two halves look alike, but the histograms do not
:   **Cause.** In **Autostretch** each image is stretched by its own statistics.
:   **Fix.** Choose **Linear** in **Display Mode**, or read the **Difference** box.

Stars jump when you switch, or the difference shows doubled stars
:   **Cause.** The two images have one size but are not registered to the same pixels.
:   **Fix.** Register and crop the pair, and check its crop origin and distortion.

Image 2's side shows all channels while View Channel shows one, or keeps its old stretch
:   **Cause.** A split presents Image 2 whole, whatever **View Channel** shows of Image 1, and does not present it
    again when only the Autostretch settings change.
:   **Fix.** Use Toggle mode or Blink to compare one channel of each. After new Autostretch settings, switch **Display
    Mode** to **Linear** and back.

Nothing is left after you close the task
:   **Cause.** The task changes nothing and keeps no difference image. A snapshot is a copy of Image 1 alone.
:   **Fix.** Write down the figures, or make an image of the difference with Image Blend's **Difference** mode or
    Pixel Math.

## Related

- [Image Registration](../registration-alignment/image-registration.md), to bring two images onto one pixel grid
  before you compare them.
- [Image Blend](image-blend.md), whose **Difference** mode makes an image of what differs.
- [Pixel Math](../pixel-math/pixel-math.md), for a difference, a ratio or any other image made from the two.
- [Image Statistics](../../interface/image-statistics.md), for the numbers of one image.
- [Image Viewer](../../interface/image-viewer.md), for the zoom, the display channel, the lens and the Autostretch
  the canvas shares.
- [Tasks](../../interface/tasks.md), for the canvas, the histogram toolbar and what every task shares.

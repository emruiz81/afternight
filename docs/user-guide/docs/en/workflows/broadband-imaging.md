---
kind: workflow
search: [galaxy, osc, one-shot color, lrgb workflow, color camera, walkthrough, tutorial, workflow]
---
# Broadband

From the frames of a galaxy, a cluster or a nebula to a finished color picture, with a color camera or with red, green,
blue and luminance filters.

You need your lights, and the darks, flats and bias frames of the same camera if you have them. Put each kind in a folder
of its own.

```figure
image: ../assets/images/workflows/broadband-imaging-result.webp
alt: The finished picture of a galaxy in color, with the steps that made it in the line under it.
```

## 1. Stack

1. Choose **Integration** at the left, then **New integration**. If old frames are listed, choose **Remove All Frames...**
   in the menu **Frames** first.
2. Select **Lights** in the list at the left, choose **Add Folder** and pick your lights. Do the same on **Darks**,
   **Flats** and **Bias**.
3. On **Lights**, choose **Hierarchical** under the list. There must be one group for each filter. If your files name one
   target in two ways, right-click a group and choose **Metadata Overrides > Set Object...** to give both the same name.
4. With separate red, green and blue lights, select **Stacking** and check **Combine RGB images**.
5. Pick an empty **Output Directory**, on a disk with plenty of room.
6. Select **Summary**, choose **Execute Integration** and then **Run**.

The stack opens when it is done. Choose **Autostretch** in the toolbar under it to see it.

## 2. Clean up the stack

1. Cut the ragged edges with [Crop](../processes/geometry/crop.md). With a separate luminance, cut both images the same.
2. Remove the glow of the sky with
   [Auto Gradient Removal](../processes/background-extraction/auto-gradient-removal.md). Look at the **Gradient model**
   first: it must not show your galaxy.
3. Fix the colors with [Photometric Color Calibration](../processes/color-calibration/photometric-cc.md), or with
   [Color Calibration](../processes/color-calibration/color-calibration.md) if your image is not plate-solved.
4. Reduce the noise with the [Non-Local Bayes Filter](../processes/noise-reduction/nl-bayes.md) or
   [DeepSNR](../processes/noise-reduction/deepsnr.md). Look at it at 100%.

Do these steps before you stretch.

## 3. Stretch

1. Open [Histogram Transformation](../processes/stretching/histogram-transformation.md), and press
   **Auto-stretch linked channels**. Lower **Midtones** if you want it brighter.
2. Choose **Apply**. The view now shows the real picture, without Autostretch.
3. With a separate luminance, stretch it the same way until its sky is as bright, and add it with
   [LRGB Combination](../processes/color-composition/lrgb-combination.md).

## 4. Finish

1. Add contrast with [Curves Transformation](../processes/stretching/curves-transformation.md).
2. Bring out the colors with [Color Saturation](../processes/color-adjustment/color-saturation.md), a little at a time.
3. Make the stars smaller with [Star Reduction](../processes/star-operations/star-reduction.md), if they take over.
4. Press ++ctrl+shift+s++. Save as `.xisf` or `.fits` to work on it again, and as `.jpg` to share it.

## If something goes wrong

| You see | What to do |
| --- | --- |
| Some lights were not aligned | Too few stars, or clouds. The run goes on without them. To save them, lower **Minimum Star Pairs** in **Registration Settings**. |
| The background has a color | Run [Background Neutralization](../processes/color-calibration/background-neutralization.md) before the color calibration. |
| The color calibration seems to do nothing | Check **Linked channels** in the [Autostretch settings](../interface/image-viewer.md#adjust-autostretch). |
| The gradient tool took part of the galaxy | Undo it. Raise **Scale**, or use [Background Extraction](../processes/background-extraction/background-extraction.md). |
| The saved picture is black | It was not stretched. See step 3. |

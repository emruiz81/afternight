---
kind: workflow
search: [ha oiii sii, nebula, sho, narrowband, dual band filter, hoo, walkthrough]
---
# Narrowband

From the frames of a nebula, taken through Ha, OIII and SII filters, to a picture in the Hubble colors.

You need the lights and the flats of each filter. Two filters are enough, if one is OIII.

```figure
image: ../assets/images/workflows/narrowband-imaging-result.webp
alt: The finished picture of a nebula in the Hubble colors, between the stacks it was made from.
```

## 1. Stack all the filters together

1. Choose **Integration** at the left, then **New quick integration**.
2. Choose **Browse** beside **Output** and pick an empty folder.
3. Choose **Add Folder** and pick the folder with the lights and flats of every filter.
4. Look at **Filters** at the top. It must name each of your filters.
5. Choose **Run Integration**.

You get one stack for each filter. They line up, because they were stacked together.

## 2. Clean up each stack

Do the same on every stack:

1. Cut the ragged edges with [Crop](../processes/geometry/crop.md). Use the same numbers for all.
2. Remove the glow of the sky with
   [Auto Gradient Removal](../processes/background-extraction/auto-gradient-removal.md). If the nebula fills the picture,
   check **Simplified polynomial model**.
3. Reduce the noise with the [Non-Local Bayes Filter](../processes/noise-reduction/nl-bayes.md), if there is much of it.

Do not stretch them: the next step does.

## 3. Make the colors

1. Open [Narrowband Palette Composer](../processes/color-composition/narrowband-palette-composer.md).
2. Choose your stacks in **Ha**, **OIII** and **SII**.
3. Click the palette you like. **SHO** is the one of the Hubble pictures. For two filters, choose **HOO**.
4. Choose **Apply**. The color picture opens as a new image, already stretched.

## 4. Finish

1. Too green? Use the [SCNR Filter](../processes/color-calibration/scnr.md). Skip it for **HOO**.
2. Darken the sky a little with [Curves Transformation](../processes/stretching/curves-transformation.md).
3. Bring out the colors with [Color Saturation](../processes/color-adjustment/color-saturation.md).
4. Press ++ctrl+shift+s++. Save as `.xisf` or `.fits` to work on it again, and as `.jpg` to share it.

Save the clean stacks too. You can try another palette from them at any time.

## With a color camera and a dual-band filter

Stack your frames as in [Stack your first image](../getting-started/quick-start.md). You get one color stack. Clean it
up, open Narrowband Palette Composer, choose the stack in **OSC1** and click **HOO**.

## If something goes wrong

| You see | What to do |
| --- | --- |
| "Image Integration Lite expects one target object." | Your files name the target in two ways. Choose **Open Full Process**, right-click a group of lights and choose **Metadata Overrides > Set Object...**. |
| Double stars or colored edges | The stacks do not line up. Stack all the filters in one run. |
| The model of the gradient shows the nebula | Set **Polynomial degree** to 1. |

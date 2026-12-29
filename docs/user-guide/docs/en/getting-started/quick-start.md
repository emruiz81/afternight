---
kind: tutorial
search: [quick start, how to stack, stack, tutorial, beginner, dark frames, flats]
---
# Stack your first image

Turn the frames of one night into one clean picture.

You need the light frames of one target. Darks, flats and bias frames make the result better, but you can start without
them.

```figure
image: ../assets/images/getting-started/quick-start.webp
alt: >-
  Image Integration Lite with the frames of a galaxy added: a green line that says Ready, the list of frames at the
  left, the output folder and the settings at the right, and Run Integration at the bottom right.
```

1. Choose **Integration** at the left of the window, then **New quick integration**.
2. Choose **Browse** beside **Output** and pick a new, empty folder. It needs several times the space of your lights.
3. Choose **Add Folder** and pick the folder of your lights. Do the same for your darks, flats and bias frames.
4. Look at the **Type** column. If a type is wrong, select the rows and choose **Change Type**.
5. Read the line at the top. Green or amber: you can start. Red: it says what is missing.
6. Choose **Run Integration** and wait. You can use the rest of AfterNight meanwhile.
7. When it ends, your picture opens. It looks black: choose **Autostretch** in the toolbar under it.

```figure
image: ../assets/images/getting-started/quick-start-result.webp
alt: The finished stack of a galaxy, shown with Autostretch.
```

Your frames are never changed. The picture is in the output folder, in a file whose name starts with `stacked_`.

## What to do with the picture

1. Cut the ragged edges with [Crop](../processes/geometry/crop.md).
2. Remove the glow of the sky with
   [Auto Gradient Removal](../processes/background-extraction/auto-gradient-removal.md).
3. Fix the colors with [Color Calibration](../processes/color-calibration/color-calibration.md).
4. Stretch it with [Histogram Transformation](../processes/stretching/histogram-transformation.md).
5. Save it with ++ctrl+shift+s++.

[Broadband](../workflows/broadband-imaging.md) follows these steps from start to end.

## If something goes wrong

| You see | What to do |
| --- | --- |
| "No light frames available." | Add your lights. Frames inside a video do not count. |
| "Output directory is required." | Choose the output folder. |
| "Image Integration Lite expects one target object." | Your files name more than one target. Choose **Open Full Process**, and follow the start of [Broadband](../workflows/broadband-imaging.md). |
| "Missing flat calibration match" | The flats do not fit the lights: another filter or another image size. You can run without them. |
| The picture is gray, and your camera is a color one | The files do not say that they are in color. Use the files as the camera wrote them. |

[Image Integration Lite](../processes/stacking-integration/image-integration-lite.md) explains every setting.

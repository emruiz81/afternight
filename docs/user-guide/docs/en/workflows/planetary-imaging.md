---
kind: workflow
search: [moon, jupiter, planet, saturn, lucky imaging, ser, walkthrough]
---
# Planetary

From a video of a planet to one sharp picture.

You need the video, and two empty folders on a disk with plenty of room: the frames take several times the size of the
video.

```figure
image: ../assets/images/workflows/planetary-imaging-result.webp
alt: The finished picture of Jupiter, with its belts, and the steps that made it in the line under it.
```

## 1. Get the frames out of the video

1. Press ++ctrl+o++ and open the video. It opens with a player under it.
2. Play it and find the part where the planet is steady and sharp.
3. Choose **Image > Sequence > Extract Sequence** and type the first and the last frame of that part.
4. Press ++ctrl+shift+s++ and save it as `planet.anseq` in the first folder.

The frames are now single files, in the folder `planet-frames` beside it.

!!! note "Choose a short part"
    AfterNight does not pick the sharpest frames by itself, and it does not follow the rotation of the planet.

## 2. Align them

1. Choose **Integration** at the left, then **Image Registration**.
2. Choose **Add Folder** and pick `planet-frames`. Choose **Browse** and pick the second folder.
3. Set **Method** to **Phase Correlation**. It works without stars.
4. Right-click a sharp frame in the list and choose **Set as reference**.
5. Choose **Register**, and then **Align**.

!!! warning "AfterNight 2.0.0 can misalign a planet"
    Open a few of the files that end in `_reg` before you stack them. If the planet jumps from one to the next, do not
    use them: stack the files of `planet-frames` instead. That works when the planet hardly moves in the video. The next
    version fixes this.

## 3. Stack them

1. Choose **Integration**, then **Image Stacking**.
2. Choose **Add Files** and pick every file of the second folder whose name ends in `_reg`.
3. Set **Normalization** to **None**, choose **Browse** and pick a folder for the result.
4. Choose **Stack Images**. The stack opens.

## 4. Sharpen and finish

1. Fix the colors with [Color Calibration](../processes/color-calibration/color-calibration.md): under
   **White Reference**, drag the rectangle inside the planet.
2. Sharpen with [Multiscale Linear Transform](../processes/multiscale/multiscale-linear.md): raise **Bias** on the
   second and third layers, and check **Deringing**. The picture above has 1 and 3. Leave the first layer alone: it is
   mostly grain. Look at the edge of the planet at 100%.
3. Add contrast with [Curves Transformation](../processes/stretching/curves-transformation.md), and cut the picture with
   [Crop](../processes/geometry/crop.md).
4. Press ++ctrl+shift+s++. Save as `.tif` to keep everything, and as `.png` or `.jpg` to share it.

When you are happy with the picture, delete the two folders of frames.

## If something goes wrong

| You see | What to do |
| --- | --- |
| The planet is blurred or double | Stack the files that end in `_reg`, and choose a shorter part of the video. |
| Some frames are in the wrong place | The planet left the picture, or the frame is bad. Choose a sharper reference. |
| A bright or dark ring around the planet | You sharpened too much. Lower **Bias**. |
| The frames are gray, and your camera is a color one | In Image Registration, open **Extended Settings... > Advanced Settings...** and check **CFA Pattern**. |

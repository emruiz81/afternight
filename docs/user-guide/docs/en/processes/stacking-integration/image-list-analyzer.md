---
kind: process
menu: Process > Utilities > Image List Analyzer
search: [blink frames, reject bad frames, subframe selector, fwhm, cull, blink, compare frames, measure frames]
preview: static
sequences: false
masks: none
external: none
glance:
  state: >-
    The lights of a session, raw or calibrated, before registration and stacking, to look through, measure, put in order
    and thin out; or any still images, such as a planet's or a daytime set, which are measured without stars.
derived: true
---
# Image List Analyzer

Plays and measures a list of frames, so that you can find the bad ones before you stack.

```figure
image: ../../assets/images/processes/stacking-integration/image-list-analyzer.webp
alt: >-
  The Image List Analyzer: a preview of the selected frame with the player under it, its summary and histogram beside
  it, and the list of frames with their stars, FWHM, background and noise at the bottom.
```

1. Choose **Add Folder** and pick the folder of your frames.
2. Choose **Measure Frames**, and wait for the numbers.
3. Click the head of a column to sort by it: the worst frames come together.
4. Select a frame to look at it, or play the list with the buttons under the preview.
5. Select the bad frames and choose **Remove Selected**.
6. Select the frames to keep and choose **Send To**, to go on with them in another task.

| Column | A bad frame has |
| --- | --- |
| **Stars** | Far fewer than the others: clouds. |
| **FWHM** | A higher number: soft or out of focus. |
| **Eccentricity** | A higher number: long stars, from wind or bad guiding. |
| **Background** | A higher number: the Moon, dawn or clouds. |

## Settings

| Setting | What it does |
| --- | --- |
| Add Files, Add Folder | Adds images to the list. |
| Remove Selected, Clear All | Takes them out of the list. The files stay on your disk. |
| Measure Frames | Counts and measures the stars and the sky of each frame. |
| Playback rate | How many frames a second the player shows. |
| Optimize For Fast Play | Prepares small copies, so that the list plays smoothly. |
| Send To | Adds the selected frames to **Image Registration**, **Image Stacking** or **Image Calibration**. |
| Export List | Saves the names of the files as a text file. |
| Export Sequence | Saves the whole list as a video or a SER file. |

## Good to know

- **Delete From Disk** in the right-click menu deletes the file for good. **Remove Selected** does not.
- The list is lost when you close the task. Send the frames on, or export the list, first.
- A frame without stars, of a planet for example, is measured for its background and noise only.

Credits: the debayer methods are adapted from [RawTherapee](https://github.com/Beep6581/RawTherapee), as
[librtprocess](https://github.com/CarVac/librtprocess) packages it, under GPL-3.0-or-later. Videos are written with
[FFmpeg](https://ffmpeg.org), under LGPL-2.1-or-later and GPL-2.0-or-later.

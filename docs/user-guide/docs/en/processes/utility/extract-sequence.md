---
kind: process
menu: Image > Sequence > Extract Sequence
search: [cut a video, range of frames]
preview: none
sequences: true
masks: none
external: none
glance:
  state: >-
    Any sequence, linear or not, before its frames are processed or stacked, when only part of it is wanted.
derived: true
---
# Extract Sequence

Copies a range of frames into a new sequence.

```figure
image: ../../assets/images/processes/utility/extract-sequence.webp
alt: >-
  The settings of Extract Sequence: Start Frame, End Frame, Selected Frames and Sequence Size.
```

1. Play the sequence, and note the numbers of the first and the last frame to keep.
2. Open Extract Sequence and type them in **Start Frame** and **End Frame**.
3. Choose **OK**. The new sequence opens beside the old one, which does not change.

## Settings

| Setting | What it does |
| --- | --- |
| Start Frame, End Frame | The first and the last frame to keep. |
| Selected Frames | Shows how many frames that is. |
| Sequence Size | Shows about how much space they need. |

## Good to know

- The new sequence is temporary. Save it before you close AfterNight.
- For one frame only, choose **Image > Sequence > Extract Frame**.

Credits: videos are read and written with [FFmpeg](https://ffmpeg.org), by the FFmpeg developers, under
LGPL-2.1-or-later and GPL-2.0-or-later.

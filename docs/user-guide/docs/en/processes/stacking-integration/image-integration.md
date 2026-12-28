---
kind: process
menu: Process > Preprocess > Image Integration
search: [stack, stacking, drizzle, wbpp, batch processing, darks, flats, integration, calibrate, register, mosaic, hdr]
preview: static
sequences: false
masks: none
external: >-
  Optional: a plate solver set up in the settings, for Auto-solve unsolved frames, Mosaic alignment and Plate-Solve
  Final Master If Needed, and a Gaia catalog for Enrich with Gaia catalog
glance:
  state: >-
    Raw linear frames as the camera wrote them, grayscale or a color-filter mosaic, of one or several targets, filters
    and nights.
derived: true
controls_ignore:
  - label: Add Bias...
    reason: >-
      An item of the menus Add Folder..., which the buttons of the four pages do as well.
  - label: Add Darks...
    reason: >-
      An item of the menus Add Folder..., which the buttons of the four pages do as well.
  - label: Add Flats...
    reason: >-
      An item of the menus Add Folder..., which the buttons of the four pages do as well.
  - label: Add Lights...
    reason: >-
      An item of the menus Add Folder..., which the buttons of the four pages do as well.
  - label: (No recent projects)
    reason: >-
      A line of the menu that cannot be chosen.
  - label: No presets saved
    reason: >-
      A line of the menu that cannot be chosen.
---
# Image Integration

Calibrates, aligns and stacks the frames of one or many nights, with every setting in reach.

For your first stacks, use [Image Integration Lite](image-integration-lite.md): it does the same work with a few
settings.

```figure
image: ../../assets/images/processes/stacking-integration/image-integration-stacking.webp
alt: >-
  Image Integration at the Stacking stage: the list of stages from Bias to Summary at the left, the groups that will be
  stacked, the quality of their frames and the options of the run beside it.
```

1. Choose **Process > Preprocess > Image Integration**.
2. Select **Lights** in the list at the left, choose **Add Folder** and pick the folder of your lights. Do the same on
   **Darks**, **Flats** and **Bias**, if you have them.
3. Choose **...** beside **Output Directory** and pick an empty folder on a disk with plenty of room.
4. Select **Calibration**. A green check means that your lights have a matching dark, flat or bias.
5. Select **Summary**. If something is missing, **Go to** takes you there.
6. Choose **Execute Integration**, read the plan and choose **Run**.

Each filter of each target gives one stack, which opens when the run ends. It looks almost black: choose **Autostretch**
under the image to see it. **Open Report** shows [how the run went](integration-report.md). Your frames are never
changed. To go back to a stack you made before, choose **Integration** at the left of the window and then **Open** on its
row.

To see your earlier integrations, or to go on with one, choose **Integration** in the rail at the left edge of the
window.

## Settings

The defaults suit most images. Change one thing at a time, and run again: only what your change affects is computed
again. The settings are in the stages at the left: **Bias**, **Darks**, **Flats**, **Lights**, **Calibration**,
**Registration**, **Stacking** and **Summary**.

### Bias, Darks, Flats and Lights

| Setting | What it does |
| --- | --- |
| Add Files..., Add Folder | Adds frames of this kind. |
| Recursive... | Adds a folder with every folder inside it. |
| Auto-sort by file type... | In the menu **Frames > Add Files...**: sorts a mix of frames by what each file says it is. |
| Remove Selected, Remove All | Takes frames out of the list. The files stay on your disk. |
| Display | A plain list of files, or the groups they form. |
| Filter, Object, Session, Exposure, ISO / Gain, Offset, Temperature, Custom Tag | What keeps frames in groups of their own. The groups decide which dark and which flat a light gets. A session is one night. |
| Tol (s), Tol (C) | How far apart two exposures or two temperatures may be and still go together. |
| Coverage | Shows only the lights without a matching dark or flat. |
| Include All, Exclude All | Uses every light, or none. |
| Clear Tags | Removes the tags you gave your lights. |

If a file names the wrong object or the wrong kind of frame, right-click it in the list to correct it. The file itself
does not change.

### Calibration

| Setting | What it does |
| --- | --- |
| + Add Master | Uses a master that you have already. |
| Stacking Settings... | How the frames of a master are stacked. |
| Calibration Settings... | Hot pixels, the strength of the dark, and a pedestal, for one group of lights. |
| Smart Match | Goes to the first group that needs your attention. |
| Matching | The choices below, in a menu. |
| Allow flat session fallback | Uses the flats of another night if a night has none. On by default. |
| Max session gap | How many days apart the two nights may be. |
| Prefer newer flats | Of two nights equally far away, takes the later one. Off by default. |
| Allow dark exposure fallback | Uses a dark of another exposure if there is no better one. On by default. |
| Exposure tolerance | How different the two exposures may be. |
| Warn on fallback matches | Tells you when this happens. On by default. |
| Subtract bias from dark (CCD mode) | For darks that have to be scaled to another exposure. It needs bias frames. Off by default. |
| Clear All Overrides | Forgets the masters you chose by hand. |
| Reset Matching Policy | Returns these choices to their defaults. |
| Disable All Fallbacks | Accepts exact matches only. |

To choose a master by hand, right-click its cell in the table of lights.

### Registration

| Setting | What it does |
| --- | --- |
| Registration Settings | How the lights are aligned. See the table below. |
| Run Registration, Run Registration (All Groups) | Aligns the lights now, so that you can check them before you stack. |
| Clear Registration... | Forgets the alignment of a group. |
| Set as Registration Reference | Aligns the others to the selected light. |
| Exclude Selected, Include Selected, Reset Excluded... | Leaves lights out, or takes them back. |
| Score ≥, Stars ≥, SNR ≥ | The lowest quality, number of stars and signal you accept. |
| FWHM ≤, Ecc ≤ | The largest and the longest stars you accept. |
| Enable minimum composite score filter, Enable maximum FWHM filter | The boxes that turn these two limits on. |
| Suggest Filters... | Proposes limits for your lights. |
| Exclude Outliers... | Leaves out every light outside the limits, at once. |
| Metric, Plot, Sort, Norm | What the chart shows, and how. |
| Percentile band, Median lines, Selection guides, Group by filter, Drop to baseline | More lines in the chart. |
| Copy Chart Image, Save Chart as Image..., Export Data to CSV... | In **Export...**: keeps the chart, or its numbers. |

What you may need in **Registration Settings**:

| Option | What it does |
| --- | --- |
| **Auto-select** | Takes the best light as the reference. |
| **Registration Method** | **Star Matching** suits almost everything. **Comet Tracking** follows a comet that you mark with **Track Comet...**. |
| **Standard**, **Mosaic**, **Intersection** | The size of the stack: that of one light, everything any light covers, or only what all of them cover. |
| **Minimum Star Pairs** | How many stars must match. Lower it if good lights fail. |

### Stacking

| Setting | What it does |
| --- | --- |
| Group by Session, Group by Exposure, Group by Custom Tag | Makes one stack for each night, exposure or tag, instead of one for all. |
| Stacking Settings... | How the lights are stacked. See the table below. |
| Run This Group | Stacks the selected group only. |
| Analyze → Detect Outliers, Outlier sensitivity (σ) | Selects the lights that are much worse than the others. Lower finds more. |
| Exclude from This Stack, Include Selected in Stack | Leaves the selected lights out of this stack, or takes them back. |
| Combine RGB images | Also makes a color image of your red, green and blue stacks. Off by default. |
| Reprocess existing | Computes everything again. Off by default. |
| Open integrated files | Opens the stacks at the end. On by default. |
| Save calibrated frames to disk (for debugging) | Also keeps each calibrated light. Off by default. |
| Limit memory usage | Uses less memory, and takes longer. Off by default. |
| CPU Threads | How much of the processor a run may use. |
| Generate 64-bit images | Changes nothing in this version. |
| Run Integration (All Groups) | Starts the run, as **Execute Integration** does. |

What you may need in **Stacking Settings...**:

| Option | What it does |
| --- | --- |
| **Recommended Settings...** | Proposes settings for the lights of the group. |
| **Rejection Method** | Leaves out satellites, airplanes and hot pixels. Lower **Sigma High** a little if a trail remains. |
| **Weighting** | Lets better lights count more. |
| **Enable Local Normalization** | For a sky whose gradient changes during the night. |
| **Enable Overlap Normalization** | For a mosaic: makes the panels agree where they meet. |
| **Enable Drizzle** | Makes a larger, finer stack from many lights that are shifted against each other. |
| **Enable HDR Exposure Merge** | Joins long and short exposures of a very bright target. |
| **Plate-Solve Final Master If Needed** | Writes the position in the sky into the stack. |
| **Create Rejection Maps**, **Create Quality Maps** | Also write pictures of what was left out, and of how good each part of the stack is. |

### Summary and the menus

| Setting | What it does |
| --- | --- |
| Go to, Fix Issues First | Takes you to what has to be corrected before a run. |
| Session Notes | Your own words, which the report shows. |
| Execute Integration | Shows the plan, then starts the run. |
| Undo, Redo | Takes back a change of the project, or makes it again. |
| Remove All Frames... | Empties the project. |
| Go to Group... | Finds a group by its name. |
| Import Project..., Export Project... | Opens or saves the project as a file. **Import...** and **Export...** at the foot of the window do the same. |
| Recent | The projects you used last. |
| Save Preset..., Presets | Keeps your settings under a name, for other projects. |
| Reset Settings... | Returns every setting to its default. |
| Keyboard Shortcuts | Lists the keys of this window. |

## Good to know

- You get two stacks where you expected one if the files name two objects or two filters. Correct the name with a
  right-click in the list of lights.
- Use one output folder for each data set, and run again in the same one: finished work is reused.
- The folder of a run, with its log and its report, is in `history` in the output folder. Only the newest runs are kept
  there.
- Do not debayer a color camera's files first. Videos cannot be used: save their frames as images.
- A run that stops because of too few stars needs a sharper reference, or a lower **Minimum Star Pairs**.

```figure
images:
  - image: ../../assets/images/processes/stacking-integration/image-integration-before.webp
    alt: >-
      A 100 % crop of one registered light: the middle of the galaxy NGC 253, its dust lanes lost in a coarse color
      grain over a gray background, with a few stars.
    label: One light
  - image: ../../assets/images/processes/stacking-integration/image-integration-after.webp
    alt: >-
      The same crop of the master of 18 lights: the galaxy's dust lanes and arms smooth and distinct, the background
      even, the same stars.
    label: Master of 18
```

Credits: the run uses code adapted from [Siril](https://siril.org), by Francois Meyer and team free-astro, and from
[RawTherapee](https://github.com/Beep6581/RawTherapee), as [librtprocess](https://github.com/CarVac/librtprocess)
packages it, under GPL-3.0-or-later; from [DeepSkyStacker](https://github.com/deepskystacker/DSS), by Luc Coiffier and
the DeepSkyStacker contributors, and the [STScI drizzle library](https://github.com/spacetelescope/drizzle), by AURA,
under the BSD 3-Clause License.

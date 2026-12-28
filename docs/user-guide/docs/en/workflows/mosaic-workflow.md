---
kind: workflow
search: [panels, mosaic, wide field, stitch, join panels, walkthrough]
---
# Mosaic

Join several overlapping panels into one large picture.

You need the lights and the flats of every panel, taken with the same camera. Each panel must overlap the next one, so
that they share stars. Pick a disk with a lot of room: every light is saved at the size of the whole mosaic.

```figure
image: ../assets/images/workflows/mosaic-workflow.webp
alt: The registration settings of Image Integration, with Mosaic chosen under Alignment.
```

## 1. Set it up

1. Choose **Integration** at the left, then **New integration**. If old frames are listed, choose **Remove All
   Frames...** in the menu **Frames** first.
2. Add the lights of **all** the panels on **Lights**, and your **Darks**, **Flats** and **Bias**.
3. On **Lights**, choose **Hierarchical** under the list. Right-click the group of each panel, choose
   **Metadata Overrides > Set Object...** and type the same name for all.
4. Select **Registration**, open **Registration Settings**, choose **Mosaic** and then **OK**.
5. Select **Stacking**, open **Stacking Settings...**, check **Enable Overlap Normalization** and choose **OK**. This
   makes the panels equally bright where they meet. Do it for each filter.

A [plate solver](../processes/registration-alignment/plate-solving.md) helps: it places the panels that share too few
stars.

## 2. Stack

1. Pick an empty **Output Directory**.
2. Select **Summary**, choose **Execute Integration** and then **Run**.

You get one large image for each filter. Choose **Autostretch**, zoom to 100% and look at the places where the panels
meet.

## 3. Finish

1. Cut the black corners with [Crop](../processes/geometry/crop.md).
2. Remove the glow of the whole sky with
   [Auto Gradient Removal](../processes/background-extraction/auto-gradient-removal.md).
3. Go on as with a single field: [Broadband](broadband-imaging.md#2-clean-up-the-stack) from the colors on, or
   [Narrowband](narrowband-imaging.md#3-make-the-colors).

## If something goes wrong

| You see | What to do |
| --- | --- |
| A visible edge between two panels | Check that **Enable Overlap Normalization** is on. If it is, the panels overlap too little. |
| Double stars where panels meet | In **Registration Settings**, set **Transform Model** to **Polynomial 2** and run again. |
| A panel is missing | It shares too few stars with the others. Set up a plate solver and run again. |
| Two mosaics instead of one | The panels have two names, or two image sizes. Only panels of one size can be joined. |
| The disk fills up | Check **Allow Registered Images to Be Discarded** in **Stacking Settings...**. |

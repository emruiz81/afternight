---
kind: process
menu: Image > Information > Plate Solve
search: [plate solving, astrometry, find where the image points, wcs, solve, coordinates, astrometry.net, ASTAP]
preview: none
sequences: false
masks: none
external: A Gaia DR3 catalog pack, or ASTAP, astrometry.net's solve-field or an astrometry.net API key
glance:
  state: >-
    A calibrated image, linear or stretched, in the geometry later steps use, with sharp and unsaturated stars: a master
    or a single frame.
derived: true
---
# Plate Solve

Finds out where in the sky your image was taken.

AfterNight then knows the position of every star. The color calibrations with a star catalog, the sky grid and the names
of objects need it.

```figure
image: ../../assets/images/processes/registration-alignment/plate-solving.webp
alt: >-
  The Plate Solve window over an image: the acquisition hints with the position, focal length and pixel size at the top,
  the solution under them, and Solve at the bottom.
```

Do this once:

1. Choose **Edit > Settings...** and open **Catalogs & Data**.
2. Choose **Download Catalog...** under **Gaia DR3 Astrometric Catalogs**.

Then, for each image:

1. Choose **Image > Information > Plate Solve**.
2. Open **Acquisition Hints**. If the position is empty, choose **Find object...** and type what the image shows, such
   as `M31`.
3. Check **Focal length** and **Pixel size**. They often come with the file.
4. Choose **Solve**.

The window shows the center, the scale and the size of the field. Save the image to keep them in the file.

## Settings

### The window

| Setting | What it does |
| --- | --- |
| RA, Dec | About where the image points. |
| Find object... | Fills in the position of an object you name. |
| Focal length | Of your telescope, in millimeters, with any reducer. |
| Pixel size | Of your camera, in micrometers. Double it for frames binned 2 x 2. |
| Write WCS to the current image metadata | Keeps the solution in the image. On by default. |
| Clear Astrometry | Removes the solution from the image. |

### In Edit > Settings... > Plate Solving

| Setting | What it does |
| --- | --- |
| Default solver | The one to try first. **Internal Gaia** needs nothing but the catalog. |
| Search radius | How far from the position to look, in degrees. Raise it if you are not sure of the position. |
| Timeout | How long one solver may take, in seconds. |
| Downsample | Makes a large image smaller for the other solvers. Higher is faster. |
| Executable | Where ASTAP is on your computer. |
| Local solve-field, Local index files | Where Astrometry.net is on your computer. For Linux. |
| Web API key | Your key for the Astrometry.net web service. |

### If it fails

Check the position, the focal length and the pixel size: one wrong number is the usual cause. Then try these, one at a
time:

1. Raise **Search radius**.
2. Download a deeper catalog and choose it in **Catalog pack**. A narrow field needs fainter stars.
3. Install [ASTAP](https://www.hnsky.org/astap.htm) and its star database, and set its path in **Executable**.

If the first solver fails, AfterNight tries every other one that you have set up.

## Good to know

- Solve before you use Photometric or Spectrophotometric Color Calibration.
- Crop, turn or resize first if you can, then solve.
- The web service receives your whole image. Leave **Web API key** empty to keep your images on your computer.
- Save as FITS or XISF. Other formats may lose the solution.
- Look at the result: if the scale is not that of your telescope, the solution is wrong.

Credits: star data from [Gaia Data Release 3](https://www.cosmos.esa.int/gaia), by ESA/Gaia/DPAC.
[ASTAP](https://www.hnsky.org/astap.htm), by Han Kleijn, and [Astrometry.net](https://astrometry.net/), by Dustin Lang,
David W. Hogg and the Astrometry.net developers, are separate programs that you install.

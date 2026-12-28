---
kind: reference
search: [terms, definitions, words, meaning, what is]
---
# Glossary

The words of astrophotography that this guide uses.

## A

### Active image

The image you clicked last. Commands and processes work on it.

### Autostretch

Shows a dark image brightly, without changing it. See [View an image](../interface/image-viewer.md).

### AVX2

A set of instructions of the processor that AfterNight needs. Almost every computer made since 2015 has it.

## B

### Background

The empty sky between the stars and the objects.

### Banding

Faint stripes that some cameras leave in the image.

### Bayer pattern

The order of the red, green and blue filters on the sensor of a color camera, such as RGGB.

### Bias frame

A frame with the shortest exposure and the camera covered. It records what the electronics add to every image.

### Broadband

Taken in ordinary light, with a color camera or with red, green, blue and luminance filters.

## C

### Calibration

Removing the marks that the camera and the telescope leave in your lights, with darks, flats and bias frames.

### CFA

Color filter array: the raw data of a color camera, in which each pixel holds only one color. [Debayer](#debayer) turns
it into a color image.

### Clipping

Losing detail because a value became pure black or pure white.

## D

### Dark flat

A dark frame with the exposure of your flats.

### Dark frame

A frame with the camera covered, with the same exposure, gain and temperature as your lights. It records the hot pixels
and the glow of the sensor.

### Debayer

Working out the full color of each pixel of a color camera's raw data.

### Distortion

The way your optics bend the image near its edges.

### Dithering

Moving the telescope a little between the lights, so that hot pixels and patterns do not fall on the same place.

### Drizzle

Making a larger, finer stack out of many dithered lights.

## E

### Eccentricity

How long a star is. A round star has 0.

### EXIF

What an ordinary camera writes into its files: the model, the exposure, the date.

## F

### FITS

The file format of astronomy. It keeps all the data of an image, and facts such as the exposure and the filter.

### Flat frame

A frame of an evenly lit surface, taken through your telescope. It records dust and dark corners.

### FWHM

The width of a star at half its brightness. Smaller is sharper.

## G

### Gaia

A catalog of more than a billion stars. AfterNight uses it to find where your image is, and to fix its colors.

### Gradient

An uneven glow over the image, from city lights or the moon.

## H

### Ha

Hydrogen alpha: the deep red light of most nebulae.

### Histogram

A plot that shows how many pixels are dark, medium and bright.

### History

The steps that changed an image. See [Undo and history](../interface/image-history.md).

### HOO

A palette for two filters: Ha is red, OIII is green and blue.

### Hot pixel

A pixel that is always too bright.

## L

### Light frame

A picture of your target, straight from the camera. Also called a light, or a sub.

### Linear image

An image whose values are as the camera measured them. It looks black until it is stretched. Color calibration and noise
reduction work best on it.

### Luminance

The brightness of an image, without its colors. Also a filter that lets all visible light through.

## M

### MAD

Median absolute deviation: how much the values vary, without counting the stars. A good measure of the noise.

### Mask

An image that protects a part of another. See [Masks](../interface/masks.md).

### Master

One frame made by stacking many of a kind, such as a master dark.

### Median

The middle value of the image. In most pictures it is the brightness of the sky.

### Midtones

The values between the darkest and the brightest.

## N

### Narrowband

Taken through a filter that lets one color of a nebula through, such as Ha, OIII or SII.

### Noise

The grain of an image. More lights make less of it.

### Nonlinear image

An image that has been stretched.

### Normalization

Bringing frames to the same brightness before they are stacked.

## O

### OIII

The blue-green light of oxygen in a nebula.

### OSC

One-shot color: a color camera.

## P

### Palette

Which color each narrowband filter gets in the picture.

### Pixel scale

How much sky one pixel covers, in arcseconds.

### Plate solving

Finding where in the sky an image is, by its stars.

### PSF

The shape that a single point of light has in your image.

## R

### Raw file

The file of an ordinary camera before it makes a JPEG of it.

### Reference frame

The light that all the others are aligned to.

### Registration

Aligning the lights on their stars, so that they can be stacked.

### Rejection

Leaving out what does not belong in a stack: satellites, airplanes, hot pixels.

### Residual

What is left after a part was taken away, such as the coarse shapes when all the fine detail is removed.

### Ringing

Dark or bright rings around stars after too much sharpening.

## S

### Seeing

How steady the air is. Bad seeing makes stars large.

### Sequence

A series of frames that opens as one image. See [Sequences](../interface/sequences.md).

### SER

A video format for planets and the moon.

### SHO

The Hubble palette: SII is red, Ha is green, OIII is blue.

### Sigma

A measure of how far a value is from the others. Lower limits in sigmas remove more.

### SII

The deep red light of sulfur in a nebula.

### SIP

The part of a plate solution that describes the distortion.

### SNR

Signal-to-noise ratio: how strong the image is against its noise. Higher is better.

### Stacking

Combining many frames into one with less noise. Also called integration.

### Starless image

An image with its stars removed, to work on the nebula alone.

### Stretch

Brightening the faint parts of a linear image so that you can see them.

## V

### Vignetting

Corners that are darker than the middle. Flats correct it.

## W

### WCS

The position in the sky that a plate solve writes into the file.

### White reference

The part of an image that a color calibration takes as white.

### Workspace

A page that holds open images. See [Arrange your images](../interface/workspaces.md).

## X

### XISF

A file format for astronomy images that keeps all the data.

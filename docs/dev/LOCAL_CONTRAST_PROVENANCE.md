# Local Contrast Enhancement Provenance

Source snapshot reviewed: 2026-12-06.

The native AfterNight Local Contrast Enhancement process is a derived work of "Local Contrast Enhancement" (`fx_LCE`),
a filter of the G'MIC community filters by Arto Huotari and PhotoComiX. Its arithmetic follows the filter's; the
engine computes it.

## Upstream Source

- Upstream work: the G'MIC community filters, file `include/arto_huotari.gmic`,
  <https://github.com/GreycLab/gmic-community/blob/master/include/arto_huotari.gmic>.
- Filter: "Local Contrast Enhancement", the commands `fx_LCE` and `_fx_LCE`.
- Authors: Arto Huotari and PhotoComiX. The filter's note credits the original unsharp-mask code to David
  Tschumperlé.
- Version: the filter's own line reads "Latest update : 2013/03/23".
- Snapshot read: the copy of that file AfterNight carried as `scripts/arto_huotari.gmic` from its first public commit
  (`c60f9d37`) until AfterNight 2.0, which no longer runs the library and removed it, 1,987 lines, SHA-256
  `313ec36bb320d30a34abe27f8c385b8dd8547d7229a05949f82221f20816b6c2`.
- Licence: the file states no copyright line. Its notice, quoted below, places every filter of the file under "the same
  Cecill lisence as G'MIC". G'MIC is distributed under the CeCILL licence, which lets a work that includes CeCILL code be
  distributed under the GNU GPL; AfterNight distributes the derived process under GPL-3.0-or-later on that ground.

## The upstream notice, verbatim

The file opens with:

```text
#@gmic
#
# G'MIC filters from Arto Huotari. All filters lisenced under the same Cecill lisence as G'MIC
#
```

The filter's own lines, its note and its authors:

```text
#@gui Local Contrast Enhancement : fx_LCE, fx_LCE_preview(0)
#@gui : note = note("Local contrast enhancement is <i>Unsharp Mask</i> with high radius. Apply filter to RGB channels for color and contrast enhancement.")
#@gui : Spatial Radius = float(80,30,200)
#@gui : Amount = float(0.5,0,5)
#@gui : Darkness Level = float(1,0,4)
#@gui : Lightness Level = float(1,0,4)
#@gui : note = note{"\n\n<small><b>Note : </b>
#@gui : Original USM code by <i>by David Tschumperl&#233;</i>.
#@gui : </small>"}
#@gui : sep = separator(), note = note("<small>Authors : <i>Arto Huotari, PhotoComiX</i>.      Latest update : <i>2013/03/23</i>.</small>")
```

(The two `#@gui` lines of the channel and preview-type choices, which AfterNight never offered, are left out.)

## The filter, verbatim

```text
_fx_LCE :
  SpatialRadius=$1
  Amount=$2
  DarknessLevel=$3
  LightnessLevel=$4
  # Since LCE a threshold of 0 is used always
  Threshold=0
  +b. $SpatialRadius
  -. .. *. -$Amount
  +norm. ge. $Threshold% ri. .. *[-2,-1]
  +c. 0,100% c.. -100%,0 *.. $DarknessLevel *. $LightnessLevel +[-2,-1]
  +[-2,-1] c. 0,255

fx_LCE :
  ac "_fx_LCE $1,$2,$3,$4",$5,0
```

Read as arithmetic, for a sample `s` and its Gaussian blur `g` at a standard deviation of `SpatialRadius` pixels, the
blur repeating the edge sample beyond the frame: the detail is `Amount * (s - g)`; the threshold of zero keeps all of
it; its part above zero is weighed by `LightnessLevel` and its part below zero by `DarknessLevel`; the two are added to
`s`. That is `s + Amount * (LightnessLevel * max(s - g, 0) + DarknessLevel * min(s - g, 0))`, an unsharp mask whose
detail above the blur and detail below it are weighed apart.

## What is upstream's and what is AfterNight's

Upstream's: the method - the difference from a Gaussian blur at the spatial radius, taken by the amount, its part
above zero by the lightness level and its part below zero by the darkness level, the blur repeating the edge sample -
and the four parameters with their ranges and defaults (Spatial Radius 30 to 200, 80; Amount 0 to 5, 0.5, which the
window names Weight; Darkness Level and Lightness Level 0 to 4, 1).

AfterNight's, written independently:

- The restatement as the engine's detail filter: `DetailFilterMethod::AsymmetricUnsharpMask` in
  `src/AfterNightEngine/include/AfterNightEngine/Algorithms/Spatial/GeneralFilter.h`, the general arithmetic of an
  unsharp mask with two gains, which derives from no code; and its composition over the working copy in
  `src/AfterNightProcesses/processes/SpatialProcessSupport.cpp`.
- The blur: the exact Gaussian truncated at four sigmas, where G'MIC's blur is a recursive approximation of a Gaussian,
  under the engine's repeated edge (`KernelBorderMode::Clamp`), and over the plane padded with its edge samples
  wherever the blur takes more than one pass.
- The clamp of the result to full scale, the preview frames, the reach a frame reads around a part of the image, the
  window's Amount as a modulation of the result, and the channel scope.

The upstream `fx_LCE` also offers a channel choice and a preview-type choice, which AfterNight never carried.

## Where the derived code lives

- `src/AfterNightProcesses/processes/LocalContrastEnhancementProcess.h` and `.cpp`: the window and its body, whose
  module comments carry the credit.
- The About dialog's licence page (`AboutDialog::getLicenseText`), under "Local Contrast Enhancement Provenance".
- The user guide's page, `docs/user-guide/docs/en/processes/sharpening/local-contrast-enhancement.md`, under
  `## Credits`.

## How close the native answer is

The behavior record `local-contrast-enhancement.default/stars-mono-float32` is the library's own answer at the window's
defaults, captured before the library left the product. It is classified `accepted`: the engine's exact Gaussian over
the repeated edge answers it within 5e-5 of full scale at every sample and 3e-5 in root mean square, and
`SpatialRecordTest` in `Test_ProcessesSpatial` holds that bound. A blur that mirrors the edge answers a frame's border
another way (`DetailFilterTest.ALocalContrastApplyIsTheAsymmetricUnsharpMaskOverABlurThatRepeatsTheEdge`), which is why
the repeated edge is part of the filter.

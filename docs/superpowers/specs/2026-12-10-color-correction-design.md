# Colour correction from a ColorChecker SG capture — design

Date: 2026-12-10
Branch: `color-correction`

## Intent

Capture3 is used in a studio. The photographer shoots an X-Rite ColorChecker
Digital SG, then either replaces it with an object and shoots again under the
same lights, or leaves the chart next to the object in the same frame. From
the chart photo the application must work out a correction that brings the
raw camera colours to the correct colours, and apply it to the photo.

Today the application stops one step short. It reads the raw file, finds the
chart, reads the 140 patches and plots them against the reference data, but
it never solves for a correction and never applies one.

## Goals

- Solve a colour correction from a detected chart: white balance, one 3×3
  matrix, and a tone curve.
- Apply that correction to the image the chart was found in, and to later
  images that contain no chart.
- Show how good the correction is: delta-E per patch and in summary, before
  and after, including a figure that is not flattered by fitting.
- Let the user compare corrected against uncorrected.
- Save the correction to disk, so every raw file loaded afterwards, also
  after a restart, gets the same correction.
- Load a raw file from disk, so the flow can be used without the camera.

## Non-goals

- Exporting ICC or DCP profiles for other software.
- Root-polynomial or lookup-table corrections. Root-polynomial is recorded in
  `docs/ledger.md` as a future test.
- Correcting uneven lighting (flat-fielding). It is measured and warned
  about, not corrected.
- A save / load / apply interface for named profiles. This version keeps
  exactly one correction on disk, written and read automatically. The
  interface is recorded in `docs/ledger.md`.
- A chart "picker" in which the user verifies or adjusts the detected chart,
  and detection that is robust with an object in frame. Recorded in
  `docs/ledger.md`.
- Changing the raw pipeline, the HDR merge or the focus stack.

## Anti-goals

- A correction that scores well on the chart and damages colours that are not
  on the chart. This is why approach C below was rejected.
- Silently producing a "correction" when no chart was found. Today
  `detectColorChart` returns a chart filled with the reference values when
  detection fails, which would look like a perfect capture.

## Constraints

- C++, Qt 6, OpenCV 5 (modules `core`, `imgproc`, `imgcodecs`, `geometry`),
  OpenMP. No new dependencies.
- Follow the existing layout: engine objects under `src/engine/objects/`,
  header-only helpers under `src/utils/`, widgets under
  `src/application/components/` and `panels/`.
- The raw image is linear camera RGB in 0–1, black level subtracted, no white
  balance, no matrix (`RawProcessor::openImages`). The correction must be
  solved and applied on this linear data, before any gamma.
- Reference data is the generic X-Rite Lab table for D50, 2° observer,
  hard-coded in `ColorChart.cpp`. All XYZ and Lab maths in
  `ColorSpaceUtils.h` uses D50. The correction targets D50 XYZ.

## Approaches

Three were considered.

**A. White balance, one 3×3 matrix, tone curve (chosen).** Gains from the
neutral patches, a matrix from camera RGB to D50 XYZ, and a curve fitted on
the grey ramp for leftover non-linearity. Behaves sensibly for colours
outside the chart and is unaffected by exposure. Error stays highest on
saturated patches.

**B. The same with a root-polynomial matrix (3×6, terms such as √(R·G)).**
Lower chart error, still exposure-independent, less predictable far outside
the chart's range. Deferred: see `docs/ledger.md`.

**C. Per-channel curves or a 3D lookup table through all 140 patches.**
Near-zero chart error but it overfits: one patch with glare bends real
colours, and saturated colours outside the chart can go badly wrong.
Per-channel curves alone cannot fix mixing between channels, which is the
camera's main error. Rejected.

"Multiple matrices" in the dual-illuminant or per-hue sense were dropped:
with fixed studio lights one matrix per lighting setup is right, and per-hue
matrices create seams.

Ferdi picked A, with B documented as a future improvement and test.

## Design

### The correction

A new engine object, `ColorCorrection`, built from a reference `ColorChart`
and a detected `ColorChart`. It holds three stages, applied in this order to
linear camera RGB:

1. **White balance and exposure.** Three gains chosen (least squares) so the
   neutral fit patches come out with R = G = B equal to the reference
   patch's linear luminance Y. The gains therefore also carry the overall
   exposure scale. They are shown as an exposure factor plus gains
   normalised to green = 1. This stage is always applied.
2. **Matrix.** A 3×3 matrix (no offset, no row-sum constraint) from the
   output of stage 1 to D50 XYZ. Start from a linear least-squares fit
   against the reference XYZ, then refine the nine values to minimise the
   mean CIE2000 delta-E over the fit patches.
3. **Tone curve.** After stages 1 and 2, fit a curve of corrected Y against
   reference Y on the neutral fit patches, using the existing `Curve` class.
   Apply it to luminance only: Y′ = curve(Y), with X and Z scaled by Y′/Y so
   chromaticity is unchanged.

The correction is solved once. Two switches, **Matrix** and **Tone curve**,
bypass a stage when applying; nothing is re-solved (my call):

- Matrix off: the output of stage 1 is treated as linear sRGB and converted
  with the existing `RGBtoXYZ`. The tone curve was fitted behind the matrix,
  so it is forced off as well.
- Tone curve off: stages 1 and 2 only.

"Before" in every report means stage 1 only, converted as linear sRGB. That
is white-balanced and exposure-matched but otherwise uncorrected, so the
before/after difference shows what the matrix and curve add.

**Patches used for fitting.** The 96 inner patches (columns B–M, rows 2–9):
82 colour patches plus the 14 inner neutrals (E5–J5, E6–J6, K6, K7). The 44
border patches are excluded from the fit because they are repeats of white,
grey and black and would dominate it. Any patch with a channel at or near
clipping (≥ 0.98) or at zero is excluded and reported.

**Detected patch values.** The fit reads the detected patches' raw RGB. Their
XYZ and Lab values are currently derived by treating camera RGB as sRGB and
must not be used as input to the fit.

### Detection must be able to fail

`detectColorChart` must report whether a chart was found (for example by
returning `nullptr`), instead of returning reference values. Callers act on
that.

Detection itself is not reworked. It can still mistake square shapes for a
chart, so every detected chart goes through an acceptance check before it
may become the active correction (Ferdi's decision: acceptance check now,
picker later). The chart is rejected when any of these holds:

- fewer than 60 of the 96 fit patches survive the clipping test;
- the 12-step grey ramp (E5–J5, E6–J6) is not in the reference order of
  lightness;
- after the linear solve, the mean delta-E2000 over the fit patches is
  above 10.

A rejected chart is treated as "no chart found", with a message saying a
chart-like shape was seen and rejected. The thresholds are my estimates and
live as named constants.

### Applying it

Images arrive in two ways: the existing capture button, and a new "open raw
file" action that lets the user pick one raw file and runs it through the
same `RawProcessor` path as a single shot. For every image, from either
source:

- If a chart is found and accepted, build a `ColorCorrection` from it. It
  becomes the active correction, replacing any previous one, is saved to
  disk, and is applied to this image.
- If no chart is found and there is an active correction, apply that.
- If no chart is found and there is none, show the image uncorrected and say
  so.

Applying writes D50 XYZ from the stages into the captured `Image`, then the
existing `convertXYZ()` fills RGB, HSB, XYV and Lab, then gamma for display.
Values outside sRGB are clipped by the existing conversion.

An `Image` is about 725 MB (five channels of doubles at 3008×2008), so a
second full image per capture is not kept (my call). Instead the module
keeps the linear camera RGB of the most recent capture only (one channel,
about 145 MB). Before and after are compared by flipping the stage switches,
which re-apply to that capture.

### Saving the correction

The active correction is written to one JSON file,
`color-correction.json` in the application data folder
(`QStandardPaths::AppDataLocation`), every time a chart is accepted, and is
read at start-up. JSON because it is readable, diffable and needs no new
dependency; ICC and DCP are the standard formats but are a project of their
own. The file holds everything needed to apply the correction without the
chart, plus enough to see where it came from:

- format version;
- date, source file name, and the aperture, shutter speed and ISO of the
  chart capture;
- exposure factor and white-balance gains;
- the 3×3 matrix;
- the tone curve as sampled points (so applying does not depend on which
  curve fit produced it);
- the delta-E summary and the list of excluded patches.

A missing file means no active correction. A file that cannot be parsed or
has an unknown version is ignored with a warning, never applied.

### Exposure between chart and object

The correction assumes the lights have not changed. The aperture, shutter
speed and ISO of the chart capture are remembered; if a later capture uses
different values, a warning is shown and the correction is still applied.
No automatic rescaling in this version.

### Quality report

After solving, compute for the corrected chart:

- per patch: delta-E CIE2000, delta-C and delta-L (existing
  `ColorDistanceUtils.h` and thresholds);
- summary: mean, median and maximum delta-E2000 before and after, over the
  fit patches;
- a leave-one-out mean and maximum: each fit patch scored by a correction
  solved without it (the linear solve is enough for this; no refinement);
- lighting evenness: the spread in luminance of the border white patches,
  and of the border grey patches, with a warning above 5 %.

### What the user sees

In the existing Welcome module:

- The patches panel and the profile-curves panel show the detected chart
  *after* correction against the reference, so they show what is left over.
  This means building the "detected" side of `ColorProfile` from corrected
  values.
- The profile-result panel, currently commented out, is switched on. Its
  matrix tab shows the solved matrix (the sliders are set to it and can still
  be moved to explore; moving them does not change the applied correction).
  It also shows the exposure factor and white-balance gains, the summary
  figures above, the two stage switches, and any warnings (excluded patches, uneven lighting,
  changed exposure, no chart found, chart rejected) and where the active
  correction came from (source file and date).
- An "Open raw file" button next to the capture button.
- Thumbnails: the captured image (corrected) and the two chart previews, as
  today.

Rough sketch of the result tab:

```
Correction        [x] Matrix  [x] Tone curve
Exposure          × 1.12
Gains             R 1.94   G 1.00   B 1.41
Matrix            0.61  0.27  0.08
                  0.24  0.83 -0.07
                  0.02 -0.21  1.01
Delta-E 2000      before   after   leave-one-out
  mean            14.2     2.1     2.4
  median          13.0     1.8
  max             31.5     6.3     7.0
Warnings          2 patches clipped (A1, D1) · lighting spread 7 %
```

(Numbers are placeholders.)

### Testing

The project has no tests. Add a small test executable registered with CTest
that covers the solver without the GUI:

- synthetic chart: reference values pushed through a known inverse gain and
  matrix must be recovered, with delta-E near zero;
- clipped patches are excluded;
- the acceptance check rejects a scrambled chart;
- a correction saved to JSON and read back applies identically, and a
  corrupt file is ignored;
- stage switches change the output as expected;
- detection failure is reported for an image with no chart.

And one end-to-end check on `resources/test/DSC_0001.NEF` that prints the
summary. For a plain matrix on the SG a mean delta-E2000 of roughly 2–3 is
expected; a mean above 5 should be treated as a sign of a bug, not a result.
(That range is an estimate, not a requirement.)

## Left to the builder

- How the delta-E refinement is done (a small hand-written
  Levenberg–Marquardt or Gauss–Newton with a numeric Jacobian is fine).
- Which of the `Curve` fits (linear, Lowess, cubic) the tone curve uses.
- Class and file breakdown, and how the session's active correction is owned
  (the Welcome module already owns the profile objects).
- Exact widget layout of the result tab.
- Whether stage switches re-apply to the current image immediately or on a
  button.

Ferdi will shoot D3300 raw files of objects without the chart, under the same
lights as a chart photo. Until those exist, the "later image without a
chart" path is covered by the tests only.

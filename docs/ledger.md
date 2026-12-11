# Ledger

Ideas and experiments that were considered and deliberately left for later.

## Root-polynomial colour correction

Recorded: 2026-12-10
Context: `docs/superpowers/specs/2026-12-10-color-correction-design.md`

**What.** Replace the 3×3 colour matrix with a root-polynomial one
(Finlayson, Mackiewicz and Hurlbert, "Color Correction Using Root-Polynomial
Regression", 2015). The camera RGB vector is extended with root terms before
the linear fit:

- degree 2 (3×6): R, G, B, √(R·G), √(G·B), √(R·B)
- degree 3 (3×13): adds cube-root terms such as ∛(R·G²) and ∛(R·G·B)

**Why it is interesting.** Every term scales linearly with exposure, so the
correction stays exposure-independent like a plain matrix, which ordinary
polynomial corrections do not. It usually gives a clearly lower delta-E on
saturated patches.

**Why it was deferred.** It is less predictable for colours far outside the
chart's range, and the plain matrix has to exist first as the baseline.

**How to test it when the time comes.**

1. Add it as a switchable fit next to the 3×3 matrix; white balance and tone
   curve stay as they are.
2. Compare on the same chart capture: mean, median and maximum delta-E2000,
   and the leave-one-out figures. Leave-one-out is the one that matters; a
   gain that shows only in the fitted figures is overfitting.
3. Check behaviour outside the chart: push synthetic saturated colours
   through both fits and look for hue shifts or negative XYZ.
4. Start with degree 2. Only try degree 3 if degree 2 holds up on
   leave-one-out.

## Chart picker

Recorded: 2026-12-10
Context: `docs/superpowers/specs/2026-12-10-color-correction-design.md`

**What.** A separate interface that detects the chart, shows the detected
outline and patch grid on top of the photo, and lets the user verify it,
drag the corners, or reject it, before a correction is solved from it.

**Why.** Detection takes the outermost square-ish shapes as the chart
corners. Square shapes on an object are read as a chart (object-only shot)
or shift the corners (chart beside the object). It also has no notion of
orientation. The current branch only adds an acceptance check that rejects
implausible charts after the fact.

**Related work to consider with it.** Detection that finds the real 14×10
grid and its orientation; per-patch outlier rejection for glare instead of a
plain mean.

## Save, load and apply colour profiles

Recorded: 2026-12-10
Context: `docs/superpowers/specs/2026-12-10-color-correction-design.md`

**What.** An interface to save the current correction under a name, load a
saved one, and choose which one is applied, per lighting setup.

**Where things stand.** The current branch keeps exactly one correction in
`color-correction.json`, written automatically when a chart is accepted and
read at start-up. The file format is versioned so it can become the profile
format.

**Open points for later.** Where profiles live (per project or global);
whether a profile is tied to a camera and lens; rescaling for a changed
exposure instead of only warning; flat-field correction for uneven lighting;
export to ICC or DCP.

## Flare carried from the chart photo into later photos

Recorded: 2026-12-10
Context: final review of the `color-correction` branch, measured on
`resources/test/DSC_0001.NEF`

**What was found.** On the test photo the grey patches carry an additive
offset of about 0.7 % of full scale (about 2 % of chart white). The darkest
neutral patch (E6) comes out of the matrix at about 3.2 times its reference
luminance. The likely cause is veiling glare: 12 % of the frame is brighter
than the chart's white. That is an inference; it has not been separated from
a black-level error.

**What the tone curve does about it.** The fitted curve is roughly
`Y' = 1.09 · (Y − 0.0175)`, a flare subtraction expressed as a luminance
curve. On this photo it lowers the mean lightness error of the grey patches
from 2.46 to 0.62 and the fit's mean delta-E from 3.16 to 2.92. It makes 33
of the 96 fit patches worse, mostly dark saturated ones, and raises the
worst patch (B7) from 11.35 to 12.12.

**The open question.** The saved correction applies the chart photo's flare
to every later photo. An object against a dark background has less flare and
gets the same subtraction, so its deep shadows are darkened. Below the
darkest grey patch the curve is now a straight line to zero, which on this
photo scales those shadows by about 0.28. The "Tone curve" switch is the
escape hatch today.

**Options.**

1. Accept it and use the switch when shadows look too dark.
2. Estimate an offset from the neutral patches and store it as its own
   stage, applied before white balance, separate from the tone curve. This
   changes the design (the matrix has no offset today).
3. Shoot the chart with less bright surround, so there is less flare to
   bake in.

**Worth knowing.** With the tone curve off, white lands at L* 93.4 against a
reference of 96.5 on this photo, so that view looks slightly dark.

## Smaller follow-ups from the colour correction branch

Recorded: 2026-12-10

- **Overexposed chart frame.** The clip test (a channel at or above 0.98)
  has never met a really clipped D3300 patch: the test photo peaks at 0.535.
  It also tests the patch mean, so a partly clipped patch can stay in the
  fit. One deliberately overexposed chart photo would settle both.
- **Captured images have no file name.** Capture still loads the bundled
  demo file and never sets a name, so a correction solved from a capture is
  saved with the source "image". Opened files show their real name.
- **Switches act on the latest image only.** Older images cannot be
  re-switched, because only the latest capture's raw data is kept.
- **Thumbnails are not refreshed** when a switch re-applies the correction.
- **The flow in the Welcome module has no automated test** (chart accepted /
  rejected / none, crossed with a saved correction present / absent). Only
  its message wording is tested.
- **Tone curve on a perfectly linear camera** adds up to 0.15 delta-E,
  because the smoothed fit is not an exact straight line. A guard that keeps
  the identity curve unless the neutral error improves would remove it.
- **Unguarded dark slope in the tone curve.** Below the darkest grey patch
  the curve uses `curve(Y_min) / Y_min`. If the fitted curve were zero or
  negative at that point, the shadows would be floored to black again. It
  does not happen on the test photo or the synthetic charts.

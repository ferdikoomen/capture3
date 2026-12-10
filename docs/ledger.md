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

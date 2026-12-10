# Colour Correction Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Solve a colour correction (white balance, 3×3 matrix, tone curve) from a detected ColorChecker SG, apply it to that image and to later images, save it to disk, and report its quality.

**Architecture:** A new engine object `ColorCorrection` holds the solved numbers and applies them; a free function `solveColorCorrection` builds one from a reference and a detected `ColorChart` and decides whether the chart is acceptable. The Welcome module owns the active correction, keeps the latest capture's linear camera RGB, and re-applies when the stage switches change. All sources except `main.cpp` move into a static library so a test executable can link them.

**Tech Stack:** C++17 as configured, Qt 6 (Core, Gui, Widgets, Test), OpenCV 5 (`core`, `imgproc`), OpenMP, LibRaw, CMake + Ninja, CTest.

**Spec:** `docs/superpowers/specs/2026-12-10-color-correction-design.md`

## Global Constraints

- No new dependencies. Qt Test is part of the installed Qt and is allowed.
- Follow the existing layout and style: tabs, `namespace Capture3`, engine objects under `src/engine/objects/<name>/`, header-only helpers under `src/utils/`, constants under `src/constants/`, widgets under `src/application/components/<name>/`.
- The correction is solved and applied on linear camera RGB (0–1), before any gamma. Target is D50 XYZ.
- The fit must read detected patches' `getRGB()` only, never their XYZ or Lab.
- Lab values in this code base are stored normalised to 0–1 (`L / 100`, `(a + 128) / 256`, `(b + 128) / 256`); `ColorChartPatch::getLAB()` and the `calculateDelta*` functions in `ColorDistanceUtils.h` use that form. Every L threshold in this plan (90, 40, 60) and every delta-E figure is in real units: convert before comparing, and check what the `calculateDelta*` functions return before relying on them.
- `Curve::getY` uses the cubic fit.
- Fit patches: the 96 inner patches (columns B–M, rows 2–9). A patch with any raw channel ≥ 0.98 or ≤ 0 is excluded.
- Acceptance thresholds, as named constants: at least 60 usable fit patches; grey ramp in reference order; mean delta-E2000 after the linear solve ≤ 10.
- Lighting warning above 5 % spread.
- White balance is always applied. Only Matrix and Tone curve have switches; Matrix off forces Tone curve off. Nothing is re-solved when a switch changes.
- "Before" means stage 1 only, treated as linear sRGB.
- One saved file: `color-correction.json` in `QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)`, format version 1.
- Commit after every task. Commit messages follow the repository's style (past tense, e.g. "Added ...") and end with `Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>`.
- Build and test commands used throughout:
  - Configure (once, and after adding files): `npm install && npm run build && cmake -S . -B build/debug -G Ninja -D CMAKE_BUILD_TYPE=Debug`
  - Build and test: `cmake --build build/debug && QT_QPA_PLATFORM=offscreen ctest --test-dir build/debug --output-on-failure`

## Review Focus

1. **Overexposed chart capture** (white patches clipped): the chart is rejected or the clipped patches are excluded and named; never a silently skewed correction. Test in Task 3.
2. **Opening a file that is not a usable D3300 raw** (missing, not raw, too small): a message, no crash, the active correction untouched. Test in Task 2, behaviour in Task 8.
3. **Damaged `color-correction.json`** (truncated, wrong version, wrong array lengths, NaN): ignored with a warning, never applied. Test in Task 6.
4. **Pixels the chart never covered** (black pixels with Y = 0, negative XYZ after the matrix, Y above 1): the applied image contains no NaN or infinity. Test in Task 4.
5. **Removing the current image, then flipping a stage switch**: nothing is re-applied to a deleted image. Handled in Task 8 (manual check listed there).

---

## File Structure

| File | Responsibility |
|---|---|
| `CMakeLists.txt` | Split into `capture3core` static library, the app, and `Capture3Tests` |
| `tests/TestHelpers.h` | Synthetic chart builder shared by tests |
| `tests/Test*.cpp` | One Qt Test class per task area, one `main` in `tests/main.cpp` |
| `src/constants/ColorCorrectionConstants.h` | Thresholds and sizes |
| `src/engine/objects/colorChart/ColorChart.{h,cpp}` | Adds fit / ramp / border patch lists |
| `src/utils/ColorChartDetectionUtils.h` | Returns `nullptr` when no chart is found |
| `src/engine/objects/raw/RawProcessor.{h,cpp}` | `processFile`, EXIF into image meta |
| `src/engine/objects/image/ImageMeta.h` | EXIF aperture, shutter speed, ISO |
| `src/engine/objects/colorCorrection/ColorCorrection.{h,cpp}` | Holds and applies a correction; JSON |
| `src/engine/objects/colorCorrection/ColorCorrectionReport.h` | Plain report struct |
| `src/utils/ColorCorrectionSolverUtils.h` | `solveColorCorrection` and its helpers |
| `src/application/components/colorCorrection/ColorCorrectionComponent.{h,cpp}` | Result tab |
| `src/application/components/colorProfileMatrix/ColorProfileMatrixComponent.{h,cpp}` | `setMatrix` |
| `src/application/components/cameraControl/CameraControlComponent.{h,cpp}` | "Open raw file" button |
| `src/application/panels/profileResult/ProfileResultPanel.{h,cpp}` | Hosts the new tab |
| `src/application/modules/welcome/WelcomeModule.{h,cpp}` | The capture / open / apply flow |

---

### Task 1: Test harness and chart patch lists

**Files:**
- Modify: `CMakeLists.txt`
- Modify: `src/engine/objects/colorChart/ColorChart.h`, `ColorChart.cpp`
- Create: `tests/main.cpp`, `tests/TestColorChart.cpp`, `tests/TestColorChart.h`

**Interfaces:**
- Produces (on `ColorChart`, all `const std::vector<ColorChartPatch *> &`, same patch order in every `ColorChart` instance):
  - `getPatchesFit()` — 96 patches: the existing `patchesColor` (82) followed by the 14 inner neutrals E5–J5, E6–J6, K6, K7.
  - `getPatchesFitNeutral()` — those 14 inner neutrals.
  - `getPatchesRamp()` — the 12 patches E5–J5, E6–J6.
  - `getPatchesBorder()` — the 44 patches in columns A and N and rows 1 and 10.
- Produces (build): CMake targets `capture3core` (static library: every `src/*.cpp` except `src/main.cpp`, libraries linked `PUBLIC`), `Capture3` (app: `src/main.cpp`, resources, icon, test NEF, shaders), `Capture3Tests` (every `tests/*.cpp`, links `capture3core` and `Qt6::Test`, compile definition `CAPTURE3_TEST_NEF` = absolute path of `resources/test/DSC_0001.NEF`), registered with `enable_testing()` / `add_test(NAME Capture3Tests ...)`.
- Produces (tests): `tests/main.cpp` creates a `QApplication` and runs each test class with `QTest::qExec`, returning non-zero if any fails. Each later task adds its class there.

- [ ] **Step 1: Restructure `CMakeLists.txt`** into the three targets above. Add `Test` to the `find_package(Qt6 ...)` components. Keep `qt_add_shaders`, bundle properties and the install/bundle-fix steps on `Capture3`. If the app needs the `.qrc` from inside the library to link, keep the `.qrc` on the app target only.

- [ ] **Step 2: Write the failing test** `TestColorChart` with:

```cpp
void fitPatches() {
	ColorChart chart;
	QCOMPARE(chart.getPatchesFit().size(), 96u);
	QCOMPARE(chart.getPatchesFitNeutral().size(), 14u);
	QCOMPARE(chart.getPatchesRamp().size(), 12u);
	QCOMPARE(chart.getPatchesBorder().size(), 44u);
	QCOMPARE(chart.getPatchesFit()[0], &chart.B02);
	QVERIFY(std::find(chart.getPatchesFit().begin(), chart.getPatchesFit().end(), &chart.A01) == chart.getPatchesFit().end());
}
void fitAndBorderAreDisjointAndComplete() {
	// every one of the 140 patches is in exactly one of getPatchesFit() / getPatchesBorder()
}
```

- [ ] **Step 3: Run** the configure and build-and-test commands. Expected: compile error, `getPatchesFit` not a member.
- [ ] **Step 4: Implement** the four lists in `ColorChart`.
- [ ] **Step 5: Run** build-and-test. Expected: `Capture3Tests` passes; `./build/debug/bin/Capture3.app/Contents/MacOS/Capture3` still starts.
- [ ] **Step 6: Commit** — "Added test target and color chart fit patch lists".

---

### Task 2: Detection can fail, single-file raw loading, EXIF

**Files:**
- Modify: `src/utils/ColorChartDetectionUtils.h`
- Modify: `src/engine/objects/raw/RawProcessor.h`, `RawProcessor.cpp`
- Modify: `src/engine/objects/image/ImageMeta.h`, `ImageMeta.cpp`
- Modify: `src/application/modules/welcome/WelcomeModule.cpp` (only so it still compiles and does not dereference `nullptr`; the full flow is Task 8)
- Create: `tests/TestRawAndDetection.h`, `tests/TestRawAndDetection.cpp`

**Interfaces:**
- Changes: `static ColorChart *detectColorChart(const Image *image)` returns `nullptr` unless the patch-reading loop actually ran. Caller owns the result.
- Produces: `Image *RawProcessor::processFile(const QString &filePath)` — one file through the existing `add(0, 0, 0, ...)` + `process(0, 0)` path, with `nullptr` exposure settings in the `RawFile`. Returns `nullptr` when the file cannot be opened or is not usable. Caller owns the image. Sets `meta.fileName`.
- Produces: `ImageMeta` fields `double exifAperture`, `double exifShutterSpeed`, `double exifIso`, default `0` (unknown). `RawProcessor::process` fills them from LibRaw (`imgdata.other.aperture`, `.shutter`, `.iso_speed`) of the first file it opens successfully.

- [ ] **Step 1: Write the failing tests:**

```cpp
void blankImageHasNoChart() {
	Image image(CAMERA_RAW_WIDTH, CAMERA_RAW_HEIGHT);   // all zero
	std::unique_ptr<ColorChart> chart(detectColorChart(&image));
	QVERIFY(chart == nullptr);
}
void testFileLoadsAndHasChart() {
	RawProcessor processor;
	std::unique_ptr<Image> image(processor.processFile(CAPTURE3_TEST_NEF));
	QVERIFY(image != nullptr);
	QVERIFY(image->getMeta().exifIso > 0);
	QVERIFY(image->getMeta().exifShutterSpeed > 0);
	std::unique_ptr<ColorChart> chart(detectColorChart(image.get()));
	QVERIFY(chart != nullptr);
}
void missingFileReturnsNull() {
	RawProcessor processor;
	QVERIFY(processor.processFile("/nonexistent/file.NEF") == nullptr);
}
void nonRawFileReturnsNull() {
	// write a few bytes of text to a QTemporaryFile, expect nullptr
}
```

- [ ] **Step 2: Run** build-and-test. Expected: compile error, `processFile` not a member.
- [ ] **Step 3: Implement.** `stackImages` and `alignImages` must cope with an empty image list and return `nullptr`; check and fix if they do not.
- [ ] **Step 4: Run** build-and-test. Expected: all pass.
- [ ] **Step 5: Commit** — "Added raw file loading and chart detection failure".

---

### Task 3: Solving white balance and matrix, with the acceptance check

**Files:**
- Create: `src/constants/ColorCorrectionConstants.h`
- Create: `src/engine/objects/colorCorrection/ColorCorrection.h`, `ColorCorrection.cpp`
- Create: `src/engine/objects/colorCorrection/ColorCorrectionReport.h`
- Create: `src/utils/ColorCorrectionSolverUtils.h`
- Create: `tests/TestHelpers.h`, `tests/TestColorCorrectionSolver.h`, `tests/TestColorCorrectionSolver.cpp`

**Interfaces:**
- Consumes: `ColorChart::getPatchesFit()`, `getPatchesFitNeutral()`, `getPatchesRamp()` (Task 1).
- Produces, constants: `COLOR_CORRECTION_CLIP_MAX = 0.98`, `COLOR_CORRECTION_CLIP_MIN = 0.0`, `COLOR_CORRECTION_MIN_PATCHES = 60`, `COLOR_CORRECTION_MAX_DELTA_E = 10.0`, `COLOR_CORRECTION_LIGHTING_SPREAD_MAX = 0.05`, `COLOR_CORRECTION_TONE_CURVE_SIZE = 256`, `COLOR_CORRECTION_FORMAT_VERSION = 1`.
- Produces, `ColorCorrection` (copyable value type):

```cpp
class ColorCorrection final {
public:
	ColorCorrection();                                  // identity: exposure 1, gains 1, matrix = linear sRGB→XYZ D50, tone curve identity
	double exposure;                                    // overall factor
	double gains[3];                                    // normalised, gains[1] == 1
	double matrix[9];                                   // row-major, stage-1 RGB → XYZ D50
	std::vector<double> toneCurve;                      // 256 samples of Y-out for Y-in uniform over [0, 1]
	ColorCorrectionReport report;
	QString sourceFileName;
	QString created;                                    // ISO 8601
	double sourceAperture, sourceShutterSpeed, sourceIso;

	// One colour. rgb = linear camera RGB, xyz = D50 XYZ.
	void apply(const double *rgb, double *xyz, bool useMatrix, bool useToneCurve) const;
};
```

  In this task `apply` implements stage 1 and the matrix; the tone curve is identity and is filled in Task 4. With `useMatrix == false` the stage-1 values go through the existing `RGBtoXYZ` (linear, not gamma corrected).
- Produces, `ColorCorrectionReport` (plain struct, filled in Task 5 except `excluded`): `double beforeMean, beforeMedian, beforeMax, afterMean, afterMedian, afterMax, leaveOneOutMean, leaveOneOutMax, lightingSpreadWhite, lightingSpreadGrey; QStringList excluded;` all numbers default `0`.
- Produces, solver:

```cpp
struct ColorCorrectionResult {
	bool accepted;
	QString message;            // empty when accepted; otherwise why it was rejected
	ColorCorrection correction; // valid only when accepted
};
static ColorCorrectionResult solveColorCorrection(const ColorChart &reference, const ColorChart &detected);
```

- Produces, test helper in `tests/TestHelpers.h`:

```cpp
// Fills `detected` so that camera RGB = inverse(matrix) · XYZref, divided per channel by (exposure · gains[c]).
static void makeSyntheticChart(const ColorChart &reference, ColorChart &detected,
                               const double matrix[9], const double gains[3], double exposure);
static const double TEST_MATRIX[9] = {0.7977, 0.1352, 0.0313, 0.2880, 0.7119, 0.0001, 0.0, 0.0, 0.8249}; // ProPhoto → XYZ D50, keeps every SG patch positive
static const double TEST_GAINS[3] = {2.0, 1.0, 1.5};
static const double TEST_EXPOSURE = 1.25;
```

  Patches are set with `setRGB(r, g, b)`.

**Algorithm** (the tests do not determine it):

1. Usable patches: fit patches whose detected RGB has every channel in (0, 0.98). The labels of the others go into `report.excluded`.
2. Reject with "too many clipped patches (N of 96 usable)" when usable < 60.
3. Stage 1: over the usable neutral fit patches, per channel `g_c = Σ(raw_c · Yref) / Σ(raw_c²)`, where `Yref` is the reference patch's `getXYZ()[1]`. Then `exposure = g_G`, `gains[c] = g_c / g_G`.
4. Reject with "grey ramp out of order" when the 12 ramp patches, sorted by reference L, do not have strictly increasing stage-1 green.
5. Linear matrix: least squares (`cv::solve`, `cv::DECOMP_SVD`) of `M · stage1 = XYZref` over the usable fit patches.
6. Reject with "fit too poor (mean delta-E N)" when the mean `calculateDeltaCIE2000` over usable fit patches, after the linear matrix, is above 10.
7. Refine the nine matrix values to minimise the mean delta-E2000 over the usable fit patches (small Levenberg–Marquardt or Gauss–Newton with a numeric Jacobian). Keep the linear result if refinement does not lower the mean.

- [ ] **Step 1: Write the failing tests:**

```cpp
void recoversKnownCorrection() {
	ColorChart reference, detected;
	makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
	const ColorCorrectionResult result = solveColorCorrection(reference, detected);
	QVERIFY(result.accepted);
	QVERIFY(result.correction.report.excluded.isEmpty());
	QCOMPARE(result.correction.gains[1], 1.0);
	QVERIFY(std::abs(result.correction.gains[0] - 2.0) < 0.1);
	QVERIFY(std::abs(result.correction.gains[2] - 1.5) < 0.075);
	// every fit patch: apply(detected RGB, useMatrix=true, useToneCurve=false) is within delta-E2000 0.05 of the reference Lab
}
void isIndependentOfExposure() {
	// same chart at exposure 1.25 and 2.5: applying each correction to its own chart gives the same XYZ within 1e-6
}
void excludesClippedPatches() {
	// set detected D07 to (0.99, 0.5, 0.5) and M05 to (0.3, 0.0, 0.2)
	// accepted; report.excluded == {"D7", "M5"} in any order; other patches still within delta-E 0.05
}
void rejectsWhenTooManyClipped() {
	// set 40 fit patches to (1, 1, 1): !accepted, message contains "clipped"
}
void rejectsScrambledChart() {
	// build detected from a reference whose patch values are rotated by 7 positions: !accepted
}
void rejectsChartEqualToNothing() {
	// detected patches all (0.2, 0.2, 0.2): !accepted
}
```

- [ ] **Step 2: Run** build-and-test. Expected: compile error, `ColorCorrection.h` not found.
- [ ] **Step 3: Implement** the constants, `ColorCorrection`, the report struct, the helper and `solveColorCorrection`.
- [ ] **Step 4: Run** build-and-test. Expected: all pass.
- [ ] **Step 5: Commit** — "Added color correction solver with white balance and matrix".

---

### Task 4: Tone curve, stage switches, applying to an image and a chart

**Files:**
- Modify: `src/engine/objects/colorCorrection/ColorCorrection.h`, `ColorCorrection.cpp`
- Modify: `src/utils/ColorCorrectionSolverUtils.h`
- Create: `tests/TestColorCorrectionApply.h`, `tests/TestColorCorrectionApply.cpp`

**Interfaces:**
- Consumes: Task 3.
- Produces, on `ColorCorrection`:

```cpp
// cameraRGB: CV_64FC3, linear camera RGB, same size as image. Writes image XYZ, then image.convertXYZ(), then image.gammaCorrection().
void apply(const cv::Mat &cameraRGB, Image &image, bool useMatrix, bool useToneCurve) const;

// New chart whose patches hold the corrected values of `detected` (set with setXYZ). Caller owns it.
ColorChart *createChart(const ColorChart &detected, bool useMatrix, bool useToneCurve) const;

// 3×3, row-major: stage-1 RGB → linear sRGB (XYZ D50 → sRGB matrix from ColorSpaceUtils.h times `matrix`).
void getMatrixRGB(double *out) const;
```

- Behaviour pinned here:
  - `useMatrix == false` forces the tone curve off.
  - Tone curve acts on luminance only: `Y' = curve(Y)`, X and Z scaled by `Y'/Y`. When `Y <= 0` the colour is left unchanged. For `Y > 1`, `Y' = Y · toneCurve[255]`.
  - Lookup is linear interpolation between samples.
  - The solver fits the tone curve after stage 2: points are (corrected Y, reference Y) of the usable neutral fit patches, fitted with the existing `Curve` class, sampled at 256 points, with sample 0 forced to 0 and the samples made non-decreasing (running maximum).
  - `apply` on an image is parallelised with OpenMP like the rest of the code base.

- [ ] **Step 1: Write the failing tests:**

```cpp
void toneCurveRemovesNeutralNonLinearity() {
	// synthetic chart as in Task 3, then raise every detected channel to the power 1.1 (a mild non-linearity)
	// solve; mean |L_corrected − L_reference| over the 14 neutral fit patches is lower with useToneCurve=true than false, and below 1.0
}
void toneCurveIsMonotoneAndStartsAtZero() {
	// result.correction.toneCurve.size() == 256, [0] == 0, never decreasing
}
void matrixOffForcesToneCurveOff() {
	// apply(rgb, xyz, false, true) equals apply(rgb, xyz, false, false) exactly
}
void matrixOffIsStageOneAsSRGB() {
	// apply(rgb, xyz, false, false) equals RGBtoXYZ of (rgb[c] · exposure · gains[c])
}
void imageApplyMatchesSingleColour() {
	// 4×4 cv::Mat of varied colours, 4×4 Image; after apply the image XYZ equals the per-colour apply within 1e-12
}
void noNaNForHostilePixels() {
	// pixels (0,0,0), (1,1,1), (1,0,0), (0,0,1), (5,5,5): every value in image XYZ, RGB and LAB is finite
}
void createChartHoldsCorrectedValues() {
	// createChart(detected, true, true): each patch's getXYZ() equals apply() of the detected patch RGB
}
void matrixRGBMapsStageOneToLinearSRGB() {
	// for a fit patch: getMatrixRGB · stage1 equals XYZtoRGB(apply(rgb, true, false)) before clipping, within 1e-9
}
```

- [ ] **Step 2: Run** build-and-test. Expected: compile error.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** build-and-test. Expected: all pass, including Task 3's tests.
- [ ] **Step 5: Commit** — "Added tone curve and applying a color correction to images".

---

### Task 5: Quality report

**Files:**
- Modify: `src/utils/ColorCorrectionSolverUtils.h`
- Create: `tests/TestColorCorrectionReport.h`, `tests/TestColorCorrectionReport.cpp`

**Interfaces:**
- Consumes: Tasks 3 and 4; `ColorChart::getPatchesBorder()`.
- Produces: `solveColorCorrection` fills every field of `correction.report` when it accepts:
  - `before*`: delta-E2000 over usable fit patches with `apply(rgb, xyz, false, false)`.
  - `after*`: the same with `apply(rgb, xyz, true, true)`.
  - `leaveOneOut*`: for each usable fit patch, the linear matrix (step 5 of Task 3, gains unchanged, no refinement, no tone curve) solved without that patch, scored on that patch.
  - `lightingSpreadWhite`: over border patches with reference L > 90, `(max − min) / mean` of stage-1 green. `lightingSpreadGrey`: the same for border patches with reference L between 40 and 60. Border patches with a clipped channel are skipped; with fewer than two left the spread is `0`.

- [ ] **Step 1: Write the failing tests:**

```cpp
void perfectChartReportsNearZeroAfter() {
	// synthetic chart: afterMean < 0.05, afterMax < 0.1, leaveOneOutMean < 0.05, beforeMean > 5
	// afterMedian <= afterMax, beforeMedian <= beforeMax
}
void leaveOneOutIsNotBelowAfterForNoisyChart() {
	// synthetic chart with deterministic ±2 % perturbation per patch channel (e.g. from the patch index):
	// leaveOneOutMean >= afterMean − 0.05 and leaveOneOutMax > 0
}
void evenLightingHasZeroSpread() {
	// synthetic chart: lightingSpreadWhite < 0.01 and lightingSpreadGrey < 0.01
}
void unevenLightingIsMeasured() {
	// multiply detected column N by 0.9: lightingSpreadWhite between 0.08 and 0.12
}
```

- [ ] **Step 2: Run** build-and-test. Expected: the new tests fail (report fields are 0).
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** build-and-test. Expected: all pass.
- [ ] **Step 5: Commit** — "Added color correction quality report".

---

### Task 6: Saving and loading the correction

**Files:**
- Modify: `src/engine/objects/colorCorrection/ColorCorrection.h`, `ColorCorrection.cpp`
- Create: `tests/TestColorCorrectionFile.h`, `tests/TestColorCorrectionFile.cpp`

**Interfaces:**
- Produces, on `ColorCorrection`:

```cpp
static QString defaultFilePath();                    // AppDataLocation + "/color-correction.json"
bool save(const QString &filePath) const;            // creates the folder; false on I/O failure
bool load(const QString &filePath, QString &error);  // false and untouched `this` when missing or invalid; error empty when the file simply does not exist
```

- File format (exact keys):

```json
{
  "version": 1,
  "created": "2026-12-10T14:03:00",
  "source": { "fileName": "DSC_0001.NEF", "aperture": 8.0, "shutterSpeed": 0.008, "iso": 100 },
  "exposure": 1.12,
  "gains": [1.94, 1.0, 1.41],
  "matrix": [0, 0, 0, 0, 0, 0, 0, 0, 0],
  "toneCurve": [ /* 256 numbers */ ],
  "report": {
    "before": { "mean": 0, "median": 0, "max": 0 },
    "after": { "mean": 0, "median": 0, "max": 0 },
    "leaveOneOut": { "mean": 0, "max": 0 },
    "lightingSpreadWhite": 0,
    "lightingSpreadGrey": 0,
    "excluded": ["A1"]
  }
}
```

- `load` rejects: unparsable JSON, `version` other than 1, `gains` not 3 numbers, `matrix` not 9 numbers, `toneCurve` not 256 numbers, `exposure` missing, or any of those numbers not finite. Numbers are written with full double precision.

- [ ] **Step 1: Write the failing tests:**

```cpp
void roundTripAppliesIdentically() {
	// solve a synthetic chart, save to a QTemporaryDir, load into a fresh ColorCorrection:
	// apply() of five colours is bit-identical; report fields, excluded, sourceFileName, created are equal
}
void missingFileIsNotAnError() {
	// load returns false, error.isEmpty()
}
void damagedFilesAreRejected_data() / damagedFilesAreRejected() {
	// rows: truncated JSON; "version": 2; gains with 2 entries; matrix with 8 entries;
	// toneCurve with 255 entries; matrix containing a string; exposure missing
	// each: load returns false, !error.isEmpty(), and the object still equals a default ColorCorrection
}
```

- [ ] **Step 2: Run** build-and-test. Expected: compile error.
- [ ] **Step 3: Implement** with `QJsonDocument`.
- [ ] **Step 4: Run** build-and-test. Expected: all pass.
- [ ] **Step 5: Commit** — "Added saving and loading of the color correction".

---

### Task 7: Result tab, matrix sliders, open button

**Files:**
- Create: `src/application/components/colorCorrection/ColorCorrectionComponent.h`, `ColorCorrectionComponent.cpp`
- Create: `resources/style/components/_component_color_correction.scss`; Modify: `resources/style/style.scss`
- Modify: `src/application/components/colorProfileMatrix/ColorProfileMatrixComponent.h`, `.cpp`
- Modify: `src/application/components/cameraControl/CameraControlComponent.h`, `.cpp`
- Modify: `src/application/panels/profileResult/ProfileResultPanel.h`, `.cpp`
- Create: `tests/TestColorCorrectionComponent.h`, `tests/TestColorCorrectionComponent.cpp`

**Interfaces:**
- Consumes: `ColorCorrection`, `ColorCorrectionReport`.
- Produces, `ColorCorrectionComponent : public PanelTabComponent` titled "Color Correction", built from the existing form / table / group components:

```cpp
void show(const ColorCorrection &correction);   // gains, exposure, matrix, report, source line
void reset();                                   // "No correction" state, switches disabled
void setMessages(const QStringList &messages);  // warnings and status lines, replaces the previous ones
bool useMatrix() const;
bool useToneCurve() const;                      // false whenever useMatrix() is false
signals:
void onStagesChanged();
```

  Layout as sketched in the spec: two checkboxes ("Matrix", "Tone curve", both checked by default), exposure as "× 1.12", gains R/G/B to two decimals, the 3×3 matrix to four decimals, a table with rows mean / median / max and columns before / after / leave-one-out (to one decimal, empty where not defined), a "Source" line with file name and date, and a messages area. Unchecking "Matrix" unchecks and disables "Tone curve".
- Produces, `ColorProfileMatrixComponent::setMatrix(const double *matrix3x3)` — sets the nine slider/field values to `round(value · 100)`, clamped to the existing ±500 range, offsets to 0, and redraws.
- Produces, `CameraControlComponent`: a second button labelled "Open raw file" below the capture button, with `const QPushButton &getButtonOpen() const`.
- Produces, `ProfileResultPanel`: the new tab is first, `ColorCorrectionComponent &getColorCorrection()`.

- [ ] **Step 1: Write the failing tests** (widgets are created but not shown):

```cpp
void matrixOffDisablesToneCurve() {
	ColorCorrectionComponent component;
	component.show(ColorCorrection());
	QVERIFY(component.useMatrix() && component.useToneCurve());
	QSignalSpy spy(&component, &ColorCorrectionComponent::onStagesChanged);
	// uncheck the Matrix checkbox (found with findChildren<QCheckBox*>() by text)
	QVERIFY(!component.useMatrix() && !component.useToneCurve());
	QVERIFY(spy.count() >= 1);
}
void resetDisablesSwitches() {
	// after reset(): both checkboxes disabled
}
```

- [ ] **Step 2: Run** build-and-test. Expected: compile error.
- [ ] **Step 3: Implement** the component, `setMatrix`, the button, the panel change and the stylesheet partial (follow a neighbouring component's partial).
- [ ] **Step 4: Run** `npm run build` and build-and-test. Expected: all pass.
- [ ] **Step 5: Commit** — "Added color correction result tab and open raw file button".

---

### Task 8: The capture / open / apply flow

**Files:**
- Modify: `src/application/modules/welcome/WelcomeModule.h`, `WelcomeModule.cpp`
- Modify: `src/engine/objects/camera/Camera.h`, `Camera.cpp`
- Create: `tests/TestEndToEnd.h`, `tests/TestEndToEnd.cpp`
- Modify: `README.md` (feature 2 now describes what is actually done; add how to run the tests)

**Interfaces:**
- Consumes: everything above.
- Produces: `Image *Camera::open(const QString &filePath)` — delegates to its `RawProcessor::processFile`.
- Produces, in `WelcomeModule`:
  - slots `open()` (file dialog, filter `"Raw files (*.nef *.NEF)"`, then `Camera::open`) and `applyStages()`; `capture()` and `open()` both end in a private `void process(Image *image)`.
  - members: `std::unique_ptr<ColorCorrection> colorCorrection` (the active one, loaded from `ColorCorrection::defaultFilePath()` in the constructor), `std::unique_ptr<ColorChart> colorChartCorrected`, `cv::Mat cameraRGB`, `Image *currentImage`.

**`process(image)` does, in order:**

1. `nullptr` image: message "Could not read the raw file" in the result tab, return. Nothing else changes.
2. `cameraRGB = image->getRGB().getMat().clone()`; `currentImage = image`.
3. `image->convertRGB()`, then `detectColorChart(image)`.
4. Chart found: `solveColorCorrection`. Accepted: fill `sourceFileName`, `created`, `source*` from the image meta EXIF, make it the active correction, `save` it. Rejected: message "A chart-like shape was found and rejected: <message>"; treat as no chart.
5. No chart and no active correction: message "No chart found and no saved correction — image shown uncorrected"; `image->gammaCorrection()`; result tab `reset()`.
6. Otherwise apply the active correction to the image with the tab's switches.
7. Messages collected along the way and shown with `setMessages`: excluded patches ("N patches excluded: A1, D1"), lighting ("Lighting spread 7 % on white border patches" when either spread > 0.05), exposure ("Exposure differs from the chart capture" when the image's EXIF aperture, shutter speed or ISO is known and differs from the correction's by more than 1 %), and "Using saved correction from <file>, <date>" when the chart was not in this image.
8. Panels: when this image contained an accepted chart, build `colorChartCorrected = createChart(detected, useMatrix, useToneCurve)` and show `ColorProfile` / `WhiteBalance` of reference against **corrected** in the patches and curves panels; give the matrix component the reference chart and `createChart(detected, false, false)` as "detected" and call `setMatrix` with `getMatrixRGB`. When it did not, those panels keep their previous content.
9. Add the image (and, when a chart was read, the reference and corrected chart previews) to the project and thumbnails, and show the image. Object lifetimes follow the existing pattern at the end of `capture()`: new results are shown before the old ones are released, charts last.

**`applyStages()`** (connected to `onStagesChanged`): if `currentImage` and an active correction exist, re-apply from `cameraRGB`, rebuild the corrected chart and its panels when this image had a chart, and re-show the image. `removeImage` sets `currentImage = nullptr` and releases `cameraRGB` when the removed image is the current one.

The profile-result panel is added to the module (`addWidget(&profileResultPanel)` is currently commented out).

- [ ] **Step 1: Write the end-to-end test:**

```cpp
void testFileProducesAcceptedCorrection() {
	RawProcessor processor;
	std::unique_ptr<Image> image(processor.processFile(CAPTURE3_TEST_NEF));
	QVERIFY(image != nullptr);
	const cv::Mat cameraRGB = image->getRGB().getMat().clone();
	ColorChart reference;
	std::unique_ptr<ColorChart> detected(detectColorChart(image.get()));
	QVERIFY(detected != nullptr);
	const ColorCorrectionResult result = solveColorCorrection(reference, *detected);
	QVERIFY2(result.accepted, qPrintable(result.message));
	const ColorCorrectionReport &report = result.correction.report;
	qInfo() << "before" << report.beforeMean << "after" << report.afterMean << report.afterMax
	        << "leave-one-out" << report.leaveOneOutMean << "excluded" << report.excluded;
	QVERIFY(report.afterMean < report.beforeMean);
	QVERIFY(report.afterMean < 5.0);
	result.correction.apply(cameraRGB, *image, true, true);
	// every value of image->getRGB() is finite and within [0, 1]
}
```

  The 5.0 bound is the spec's "sign of a bug" line. If the real file lands above it, stop and report the printed numbers instead of loosening the bound.

- [ ] **Step 2: Run** build-and-test. Expected: this test passes already if Tasks 2–5 are right (it uses no new code); record the printed numbers in the commit message. If it fails, fix the cause in the owning task's code before going on.
- [ ] **Step 3: Implement** `Camera::open` and the `WelcomeModule` flow.
- [ ] **Step 4: Run** build-and-test. Expected: all pass.
- [ ] **Step 5: Verify in the running app** (`./debug.sh`), and note each result:
  1. First start with no saved file: result tab shows "No correction".
  2. Capture (loads the bundled chart file): image looks colour-correct, result tab shows gains, matrix and delta-E figures matching the end-to-end test, patches panel shows small differences.
  3. Untick "Tone curve", then "Matrix": the image changes each time; "Tone curve" is disabled while "Matrix" is off.
  4. Quit and restart: the result tab shows the saved correction and its source line before anything is captured.
  5. "Open raw file" with the bundled NEF: works like capture. With a text file renamed to `.NEF`: message, no crash, correction still shown.
  6. Remove the current image from the thumbnails, then flip a switch: nothing happens, no crash.
  7. A chart-less raw file is not available yet (Ferdi will shoot them); say so in the hand-over instead of claiming that path was seen working in the app.
- [ ] **Step 6: Update `README.md`** and **commit** — "Added color correction flow to the welcome module".

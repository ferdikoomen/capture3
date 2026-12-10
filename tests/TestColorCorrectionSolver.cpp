#include "TestColorCorrectionSolver.h"

#include <cmath>

#include "TestHelpers.h"
#include "../src/engine/objects/colorChart/ColorChart.h"
#include "../src/engine/objects/colorCorrection/ColorCorrection.h"
#include "../src/utils/ColorCorrectionSolverUtils.h"
#include "../src/utils/ColorDistanceUtils.h"
#include "../src/utils/ColorSpaceUtils.h"


namespace Capture3
{

	// Largest delta-E2000 between the corrected detected fit patches and the reference, skipping the given labels
	static double maxFitDeltaE(
		const ColorCorrection &correction,
		const ColorChart &reference,
		const ColorChart &detected,
		const QStringList &skip = QStringList()
	)
	{
		double result = 0;
		const std::vector<ColorChartPatch *> &referencePatches = reference.getPatchesFit();
		const std::vector<ColorChartPatch *> &detectedPatches = detected.getPatchesFit();
		for (size_t i = 0; i < referencePatches.size(); i++) {
			if (skip.contains(detectedPatches[i]->getLabel())) {
				continue;
			}
			double xyz[3];
			double lab[3];
			correction.apply(detectedPatches[i]->getRGB(), xyz, true, false);
			XYZtoLAB(xyz, lab, 1);
			result = std::max(result, calculateDeltaCIE2000(lab, referencePatches[i]->getLAB()));
		}
		return result;
	}


	void TestColorCorrectionSolver::recoversKnownCorrection()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));
		QVERIFY(result.correction.report.excluded.isEmpty());
		QCOMPARE(result.correction.gains[1], 1.0);
		QVERIFY(std::abs(result.correction.gains[0] - 2.0) < 0.1);
		QVERIFY(std::abs(result.correction.gains[2] - 1.5) < 0.075);
		QVERIFY(maxFitDeltaE(result.correction, reference, detected) < 0.05);
	}


	void TestColorCorrectionSolver::isIndependentOfExposure()
	{
		ColorChart reference, detectedA, detectedB;
		makeSyntheticChart(reference, detectedA, TEST_MATRIX, TEST_GAINS, 1.25);
		makeSyntheticChart(reference, detectedB, TEST_MATRIX, TEST_GAINS, 2.5);
		const ColorCorrectionResult resultA = solveColorCorrection(reference, detectedA);
		const ColorCorrectionResult resultB = solveColorCorrection(reference, detectedB);
		QVERIFY2(resultA.accepted, qPrintable(resultA.message));
		QVERIFY2(resultB.accepted, qPrintable(resultB.message));

		const std::vector<ColorChartPatch *> &patchesA = detectedA.getPatchesFit();
		const std::vector<ColorChartPatch *> &patchesB = detectedB.getPatchesFit();
		for (size_t i = 0; i < patchesA.size(); i++) {
			double xyzA[3];
			double xyzB[3];
			resultA.correction.apply(patchesA[i]->getRGB(), xyzA, true, false);
			resultB.correction.apply(patchesB[i]->getRGB(), xyzB, true, false);
			for (int c = 0; c < 3; c++) {
				QVERIFY(std::abs(xyzA[c] - xyzB[c]) < 1e-6);
			}
		}
	}


	void TestColorCorrectionSolver::excludesClippedPatches()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		detected.D07.setRGB(0.99, 0.5, 0.5);
		detected.M05.setRGB(0.3, 0.0, 0.2);
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));

		QStringList excluded = result.correction.report.excluded;
		excluded.sort();
		QCOMPARE(excluded, QStringList({"D7", "M5"}));
		QVERIFY(maxFitDeltaE(result.correction, reference, detected, excluded) < 0.05);
	}


	void TestColorCorrectionSolver::rejectsWhenTooManyClipped()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const std::vector<ColorChartPatch *> &patches = detected.getPatchesFit();
		for (size_t i = 0; i < 40; i++) {
			patches[i]->setRGB(1, 1, 1);
		}
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY(!result.accepted);
		QVERIFY2(result.message.contains("clipped"), qPrintable(result.message));
	}


	void TestColorCorrectionSolver::rejectsScrambledChart()
	{
		// Rotate the reference values of the fit patches by 7 positions
		ColorChart reference, scrambled, detected;
		const std::vector<ColorChartPatch *> &source = reference.getPatchesFit();
		const std::vector<ColorChartPatch *> &target = scrambled.getPatchesFit();
		for (size_t i = 0; i < target.size(); i++) {
			const double *lab = source[(i + 7) % source.size()]->getLAB();
			target[i]->setLAB(lab[0], lab[1], lab[2]);
		}
		makeSyntheticChart(scrambled, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY(!result.accepted);
		QVERIFY(!result.message.isEmpty());
	}


	void TestColorCorrectionSolver::rejectsChartEqualToNothing()
	{
		ColorChart reference, detected;
		for (ColorChartPatch *patch : detected.getPatches()) {
			patch->setRGB(0.2, 0.2, 0.2);
		}
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY(!result.accepted);
		QVERIFY(!result.message.isEmpty());
	}
}

#include "TestColorCorrectionReport.h"

#include <cmath>

#include "TestHelpers.h"
#include "../src/engine/objects/colorChart/ColorChart.h"
#include "../src/utils/ColorCorrectionSolverUtils.h"


namespace Capture3
{

	void TestColorCorrectionReport::perfectChartReportsNearZeroAfter()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));

		const ColorCorrectionReport &report = result.correction.report;
		QVERIFY(report.afterMean < 0.05);
		// The tone curve (fitted on the neutrals only) leaves up to about 0.15 on the brightest colour patches
		QVERIFY(report.afterMax < 0.2);
		QVERIFY(report.leaveOneOutMean < 0.05);
		QVERIFY(report.beforeMean > 5);
		QVERIFY(report.afterMedian <= report.afterMax);
		QVERIFY(report.beforeMedian <= report.beforeMax);
	}


	void TestColorCorrectionReport::leaveOneOutIsNotBelowAfterForNoisyChart()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const std::vector<ColorChartPatch *> &patches = detected.getPatches();
		for (size_t i = 0; i < patches.size(); i++) {
			const double *rgb = patches[i]->getRGB();
			double noisy[3];
			for (size_t c = 0; c < 3; c++) {
				noisy[c] = rgb[c] * (1.0 + 0.02 * std::sin((double) (i * 3 + c) * 2.7));
			}
			patches[i]->setRGB(noisy[0], noisy[1], noisy[2]);
		}
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));

		const ColorCorrectionReport &report = result.correction.report;
		QVERIFY(report.leaveOneOutMean >= report.afterMean - 0.05);
		QVERIFY(report.leaveOneOutMax > 0);
	}


	void TestColorCorrectionReport::evenLightingHasZeroSpread()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));
		QVERIFY(result.correction.report.lightingSpreadWhite < 0.01);
		QVERIFY(result.correction.report.lightingSpreadGrey < 0.01);
	}


	void TestColorCorrectionReport::unevenLightingIsMeasured()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		for (ColorChartPatch *patch : detected.getPatchesBorder()) {
			if (patch->getLabel().startsWith('N')) {
				const double *rgb = patch->getRGB();
				patch->setRGB(rgb[0] * 0.9, rgb[1] * 0.9, rgb[2] * 0.9);
			}
		}
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));
		QVERIFY(result.correction.report.lightingSpreadWhite > 0.08);
		QVERIFY(result.correction.report.lightingSpreadWhite < 0.12);
	}
}

#include "TestColorCorrectionApply.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "TestHelpers.h"
#include "../src/engine/objects/colorChart/ColorChart.h"
#include "../src/engine/objects/colorCorrection/ColorCorrection.h"
#include "../src/engine/objects/image/Image.h"
#include "../src/utils/ColorCorrectionSolverUtils.h"
#include "../src/utils/ColorSpaceUtils.h"


namespace Capture3
{

	// Solved correction for the synthetic chart
	static ColorCorrection solveSyntheticChart(ColorChart &reference, ColorChart &detected)
	{
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		if (!result.accepted) {
			qWarning("%s", qPrintable(result.message));
		}
		return result.correction;
	}


	// Mean |L corrected - L reference| (real units) over the neutral fit patches
	static double meanNeutralLightnessError(
		const ColorCorrection &correction,
		const ColorChart &reference,
		const ColorChart &detected,
		const bool useToneCurve
	)
	{
		const std::vector<ColorChartPatch *> &referenceFit = reference.getPatchesFit();
		const std::vector<ColorChartPatch *> &detectedFit = detected.getPatchesFit();
		const std::vector<ColorChartPatch *> &neutrals = detected.getPatchesFitNeutral();
		double sum = 0;
		for (const ColorChartPatch *patch : neutrals) {
			const size_t index = std::find(detectedFit.begin(), detectedFit.end(), patch) - detectedFit.begin();
			if (index >= detectedFit.size()) {
				qWarning("%s is not a fit patch", qPrintable(patch->getLabel()));
				return -1;
			}
			double xyz[3];
			double lab[3];
			correction.apply(patch->getRGB(), xyz, true, useToneCurve);
			XYZtoLAB(xyz, lab, 1);
			sum += std::abs(lab[0] - referenceFit[index]->getLAB()[0]) * 100.0;
		}
		return sum / (double) neutrals.size();
	}


	void TestColorCorrectionApply::toneCurveRemovesNeutralNonLinearity()
	{
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		for (ColorChartPatch *patch : detected.getPatches()) {
			const double *rgb = patch->getRGB();
			patch->setRGB(std::pow(rgb[0], 1.1), std::pow(rgb[1], 1.1), std::pow(rgb[2], 1.1));
		}
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));

		const double without = meanNeutralLightnessError(result.correction, reference, detected, false);
		const double with = meanNeutralLightnessError(result.correction, reference, detected, true);
		QVERIFY2(with < without, qPrintable(QString("with %1, without %2").arg(with).arg(without)));
		QVERIFY2(with < 1.0, qPrintable(QString("with %1").arg(with)));
	}


	void TestColorCorrectionApply::toneCurveIsMonotoneAndStartsAtZero()
	{
		ColorChart reference, detected;
		const ColorCorrection correction = solveSyntheticChart(reference, detected);
		const std::vector<double> &curve = correction.toneCurve;
		QCOMPARE(curve.size(), (size_t) 256);
		QCOMPARE(curve[0], 0.0);
		for (size_t i = 1; i < curve.size(); i++) {
			QVERIFY(curve[i] >= curve[i - 1]);
		}
	}


	void TestColorCorrectionApply::toneCurveIsLinearBelowDarkestNeutral()
	{
		// An additive offset on the neutrals (flare): extrapolated to 0 the fitted curve goes negative
		ColorChart reference, detected;
		makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
		for (ColorChartPatch *patch : detected.getPatchesFitNeutral()) {
			const double *rgb = patch->getRGB();
			patch->setRGB(rgb[0] + 0.01, rgb[1] + 0.01, rgb[2] + 0.01);
		}
		const ColorCorrectionResult result = solveColorCorrection(reference, detected);
		QVERIFY2(result.accepted, qPrintable(result.message));
		const ColorCorrection &correction = result.correction;
		const std::vector<double> &curve = correction.toneCurve;
		const size_t last = curve.size() - 1;

		// Only sample 0 is zero
		QCOMPARE(curve[0], 0.0);
		for (size_t i = 1; i < curve.size(); i++) {
			QVERIFY2(curve[i] > 0, qPrintable(QString("sample %1 is %2").arg(i).arg(curve[i])));
		}

		// Darkest neutral after the matrix (every neutral of the synthetic chart is usable)
		double minY = 1;
		for (const ColorChartPatch *patch : detected.getPatchesFitNeutral()) {
			double xyz[3];
			correction.apply(patch->getRGB(), xyz, true, false);
			minY = std::min(minY, xyz[1]);
		}

		// The samples below it lie on one line through the origin
		QVERIFY2(minY * (double) last >= 2, qPrintable(QString("darkest neutral Y %1").arg(minY)));
		const double slope = curve[1] * (double) last;
		for (size_t i = 1; (double) i / (double) last < minY; i++) {
			const double expected = slope * (double) i / (double) last;
			QVERIFY2(
				std::abs(curve[i] - expected) < 1e-12,
				qPrintable(QString("sample %1 is %2, expected %3").arg(i).arg(curve[i]).arg(expected))
			);
		}
	}


	void TestColorCorrectionApply::matrixOffForcesToneCurveOff()
	{
		ColorChart reference, detected;
		ColorCorrection correction = solveSyntheticChart(reference, detected);

		// Make the tone curve far from identity so a leak would show
		for (size_t i = 0; i < correction.toneCurve.size(); i++) {
			const double t = (double) i / (double) (correction.toneCurve.size() - 1);
			correction.toneCurve[i] = std::sqrt(t);
		}
		for (const ColorChartPatch *patch : detected.getPatchesFit()) {
			double a[3];
			double b[3];
			correction.apply(patch->getRGB(), a, false, true);
			correction.apply(patch->getRGB(), b, false, false);
			QCOMPARE(a[0], b[0]);
			QCOMPARE(a[1], b[1]);
			QCOMPARE(a[2], b[2]);
		}
	}


	void TestColorCorrectionApply::matrixOffIsStageOneAsSRGB()
	{
		ColorChart reference, detected;
		const ColorCorrection correction = solveSyntheticChart(reference, detected);
		for (const ColorChartPatch *patch : detected.getPatchesFit()) {
			const double *rgb = patch->getRGB();
			const double stage1[3] = {
				rgb[0] * correction.exposure * correction.gains[0],
				rgb[1] * correction.exposure * correction.gains[1],
				rgb[2] * correction.exposure * correction.gains[2]
			};
			double expected[3];
			double actual[3];
			RGBtoXYZ(stage1, expected, 1);
			correction.apply(rgb, actual, false, false);
			for (int c = 0; c < 3; c++) {
				QVERIFY(std::abs(actual[c] - expected[c]) < 1e-12);
			}
		}
	}


	void TestColorCorrectionApply::imageApplyMatchesSingleColour()
	{
		ColorChart reference, detected;
		const ColorCorrection correction = solveSyntheticChart(reference, detected);

		cv::Mat cameraRGB(4, 4, CV_64FC3);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				cameraRGB.at<cv::Vec3d>(y, x) = cv::Vec3d(0.05 + 0.06 * x, 0.1 + 0.05 * y, 0.9 - 0.05 * (x + y));
			}
		}

		const bool settings[3][2] = {{true, true}, {true, false}, {false, false}};
		for (const auto &setting : settings) {
			Image image(4, 4);
			correction.apply(cameraRGB, image, setting[0], setting[1]);
			const double *xyz = image.getXYZ().getData();
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					const cv::Vec3d &pixel = cameraRGB.at<cv::Vec3d>(y, x);
					const double rgb[3] = {pixel[0], pixel[1], pixel[2]};
					double expected[3];
					correction.apply(rgb, expected, setting[0], setting[1]);
					const int index = (y * 4 + x) * 3;
					for (int c = 0; c < 3; c++) {
						QVERIFY(std::abs(xyz[index + c] - expected[c]) < 1e-12);
					}
				}
			}
		}
	}


	void TestColorCorrectionApply::noNaNForHostilePixels()
	{
		ColorChart reference, detected;
		const ColorCorrection correction = solveSyntheticChart(reference, detected);

		const double pixels[5][3] = {{0, 0, 0}, {1, 1, 1}, {1, 0, 0}, {0, 0, 1}, {5, 5, 5}};
		cv::Mat cameraRGB(1, 5, CV_64FC3);
		for (int i = 0; i < 5; i++) {
			cameraRGB.at<cv::Vec3d>(0, i) = cv::Vec3d(pixels[i][0], pixels[i][1], pixels[i][2]);
		}

		const bool settings[3][2] = {{true, true}, {true, false}, {false, false}};
		for (const auto &setting : settings) {
			Image image(5, 1);
			correction.apply(cameraRGB, image, setting[0], setting[1]);
			const ImageChannel *channels[3] = {&image.getXYZ(), &image.getRGB(), &image.getLAB()};
			for (const ImageChannel *channel : channels) {
				const double *data = channel->getData();
				for (int i = 0; i < 15; i++) {
					QVERIFY(std::isfinite(data[i]));
				}
			}
		}
	}


	void TestColorCorrectionApply::createChartHoldsCorrectedValues()
	{
		ColorChart reference, detected;
		const ColorCorrection correction = solveSyntheticChart(reference, detected);
		const std::unique_ptr<ColorChart> chart(correction.createChart(detected, true, true));
		QVERIFY(chart != nullptr);

		const std::vector<ColorChartPatch *> &source = detected.getPatches();
		const std::vector<ColorChartPatch *> &target = chart->getPatches();
		QCOMPARE(target.size(), source.size());
		for (size_t i = 0; i < source.size(); i++) {
			double expected[3];
			correction.apply(source[i]->getRGB(), expected, true, true);
			QCOMPARE(target[i]->getLabel(), source[i]->getLabel());
			QCOMPARE(target[i]->getXYZ()[0], expected[0]);
			QCOMPARE(target[i]->getXYZ()[1], expected[1]);
			QCOMPARE(target[i]->getXYZ()[2], expected[2]);
		}
	}


	void TestColorCorrectionApply::matrixRGBMapsStageOneToLinearSRGB()
	{
		ColorChart reference, detected;
		const ColorCorrection correction = solveSyntheticChart(reference, detected);
		double matrixRGB[9];
		correction.getMatrixRGB(matrixRGB);

		// A mid grey fit patch, so the sRGB result lies inside 0-1 and XYZtoRGB does not clip it
		const double *rgb = detected.G05.getRGB();
		const double stage1[3] = {
			rgb[0] * correction.exposure * correction.gains[0],
			rgb[1] * correction.exposure * correction.gains[1],
			rgb[2] * correction.exposure * correction.gains[2]
		};
		double xyz[3];
		double expected[3];
		correction.apply(rgb, xyz, true, false);
		XYZtoRGB(xyz, expected, 1);
		for (int row = 0; row < 3; row++) {
			const double actual =
				matrixRGB[row * 3 + 0] * stage1[0] +
				matrixRGB[row * 3 + 1] * stage1[1] +
				matrixRGB[row * 3 + 2] * stage1[2];
			QVERIFY(actual > 0 && actual < 1);
			QVERIFY(std::abs(actual - expected[row]) < 1e-9);
		}
	}
}

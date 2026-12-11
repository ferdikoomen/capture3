#include "TestEndToEnd.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "../src/constants/ColorCorrectionConstants.h"
#include "../src/engine/objects/colorChart/ColorChart.h"
#include "../src/engine/objects/colorChart/ColorChartPatch.h"
#include "../src/engine/objects/colorCorrection/ColorCorrection.h"
#include "../src/engine/objects/image/Image.h"
#include "../src/engine/objects/raw/RawProcessor.h"
#include "../src/utils/ColorChartDetectionUtils.h"
#include "../src/utils/ColorCorrectionSolverUtils.h"
#include "../src/utils/ColorDistanceUtils.h"
#include "../src/utils/ColorSpaceUtils.h"


namespace Capture3
{

	namespace
	{
		bool isUsable(const ColorChartPatch *patch)
		{
			const double *rgb = patch->getRGB();
			for (unsigned int c = 0; c < 3; c++) {
				if (rgb[c] <= COLOR_CORRECTION_CLIP_MIN || rgb[c] >= COLOR_CORRECTION_CLIP_MAX) {
					return false;
				}
			}
			return true;
		}

		// Chroma in real units of a Lab value normalised to 0-1
		double chromaOf(const double *lab)
		{
			return std::hypot((lab[1] - 0.5) * 256.0, (lab[2] - 0.5) * 256.0);
		}
	}


	void TestEndToEnd::testFileProducesAcceptedCorrection()
	{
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

		// Tone curve check: the report figures recomputed with the tone curve off, over the same usable fit patches
		const ColorCorrection &correction = result.correction;
		const std::vector<ColorChartPatch *> &referenceFit = reference.getPatchesFit();
		const std::vector<ColorChartPatch *> &detectedFit = detected->getPatchesFit();
		double sum = 0;
		double max = 0;
		unsigned int count = 0;
		for (size_t i = 0; i < detectedFit.size(); i++) {
			if (!isUsable(detectedFit[i])) {
				continue;
			}
			double xyz[3];
			double lab[3];
			correction.apply(detectedFit[i]->getRGB(), xyz, true, false);
			XYZtoLAB(xyz, lab, 1);
			const double deltaE = calculateDeltaCIE2000(lab, referenceFit[i]->getLAB());
			sum += deltaE;
			max = std::max(max, deltaE);
			count++;
		}
		QVERIFY(count > 0);
		const double meanWithoutToneCurve = sum / (double) count;

		// Tone curve samples that are exactly 0 (crushed to black)
		const unsigned int zeros = (unsigned int) std::count(correction.toneCurve.begin(), correction.toneCurve.end(), 0.0);

		// Darkest usable neutral fit patch (by reference Y): its Y after the matrix, and after the tone curve
		const ColorChartPatch *darkest = nullptr;
		const ColorChartPatch *darkestReference = nullptr;
		for (const ColorChartPatch *patch : detected->getPatchesFitNeutral()) {
			const size_t index = std::find(detectedFit.begin(), detectedFit.end(), patch) - detectedFit.begin();
			if (index >= detectedFit.size() || !isUsable(patch)) {
				continue;
			}
			if (darkestReference == nullptr || referenceFit[index]->getXYZ()[1] < darkestReference->getXYZ()[1]) {
				darkest = patch;
				darkestReference = referenceFit[index];
			}
		}
		QVERIFY(darkest != nullptr);
		double darkestMatrix[3];
		double darkestToneCurve[3];
		correction.apply(darkest->getRGB(), darkestMatrix, true, false);
		correction.apply(darkest->getRGB(), darkestToneCurve, true, true);

		qInfo() << "without tone curve: after" << meanWithoutToneCurve << max
		        << "zero tone curve samples" << zeros << "of" << correction.toneCurve.size()
		        << "tone curve at 1" << correction.toneCurve.back()
		        << "darkest neutral" << darkest->getLabel()
		        << "corrected Y" << darkestMatrix[1] << "after tone curve" << darkestToneCurve[1]
		        << "reference Y" << darkestReference->getXYZ()[1];
		QCOMPARE(correction.toneCurve[0], 0.0);
		QCOMPARE(zeros, 1u);

		// A dark, saturated colour (the usable colour fit patch with the highest reference chroma, scaled
		// to corrected Y 0.008, below the darkest neutral) keeps non-zero XYZ and chroma with both stages on
		const ColorChartPatch *saturated = nullptr;
		double saturatedChroma = 0;
		for (const ColorChartPatch *patch : detected->getPatchesColor()) {
			const size_t index = std::find(detectedFit.begin(), detectedFit.end(), patch) - detectedFit.begin();
			if (index >= detectedFit.size() || !isUsable(patch)) {
				continue;
			}
			const double chroma = chromaOf(referenceFit[index]->getLAB());
			if (chroma > saturatedChroma) {
				saturated = patch;
				saturatedChroma = chroma;
			}
		}
		QVERIFY(saturated != nullptr);
		double saturatedXYZ[3];
		correction.apply(saturated->getRGB(), saturatedXYZ, true, false);
		const double scale = 0.008 / saturatedXYZ[1];
		const double darkRGB[3] = {
			saturated->getRGB()[0] * scale,
			saturated->getRGB()[1] * scale,
			saturated->getRGB()[2] * scale
		};
		double darkXYZ[3];
		double darkLab[3];
		correction.apply(darkRGB, darkXYZ, true, true);
		XYZtoLAB(darkXYZ, darkLab, 1);
		const double darkChroma = chromaOf(darkLab);
		qInfo() << "dark" << saturated->getLabel() << "XYZ" << darkXYZ[0] << darkXYZ[1] << darkXYZ[2] << "chroma" << darkChroma;
		QVERIFY(darkXYZ[0] > 0 && darkXYZ[1] > 0 && darkXYZ[2] > 0);
		QVERIFY(darkChroma > 1.0);

		result.correction.apply(cameraRGB, *image, true, true);

		// Every value of image->getRGB() is finite and within [0, 1]
		const double *data = image->getRGB().getData();
		const size_t size = (size_t) image->getSize().getWidth() * image->getSize().getHeight() * 3;
		size_t invalid = 0;
		for (size_t i = 0; i < size; i++) {
			if (!std::isfinite(data[i]) || data[i] < 0.0 || data[i] > 1.0) {
				invalid++;
			}
		}
		QCOMPARE(invalid, (size_t) 0);
	}
}

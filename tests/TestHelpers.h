#ifndef CAPTURE3_TEST_HELPERS_H
#define CAPTURE3_TEST_HELPERS_H

#include <opencv2/core.hpp>

#include "../src/engine/objects/colorChart/ColorChart.h"


namespace Capture3
{

	// ProPhoto RGB to XYZ D50, keeps every SG patch positive
	static const double TEST_MATRIX[9] = {0.7977, 0.1352, 0.0313, 0.2880, 0.7119, 0.0001, 0.0, 0.0, 0.8249};
	static const double TEST_GAINS[3] = {2.0, 1.0, 1.5};
	static const double TEST_EXPOSURE = 1.25;


	// Fills `detected` so that camera RGB = inverse(matrix) · XYZref, divided per channel by (exposure · gains[c]).
	static void makeSyntheticChart(
		const ColorChart &reference,
		ColorChart &detected,
		const double matrix[9],
		const double gains[3],
		const double exposure
	)
	{
		const cv::Mat forward(3, 3, CV_64F, const_cast<double *>(matrix));
		const cv::Mat inverse = forward.inv();

		const std::vector<ColorChartPatch *> &referencePatches = reference.getPatches();
		const std::vector<ColorChartPatch *> &detectedPatches = detected.getPatches();
		for (size_t i = 0; i < referencePatches.size(); i++) {
			const double *xyz = referencePatches[i]->getXYZ();
			double rgb[3];
			for (int c = 0; c < 3; c++) {
				const double value =
					inverse.at<double>(c, 0) * xyz[0] +
					inverse.at<double>(c, 1) * xyz[1] +
					inverse.at<double>(c, 2) * xyz[2];
				rgb[c] = value / (exposure * gains[c]);
			}
			detectedPatches[i]->setRGB(rgb[0], rgb[1], rgb[2]);
		}
	}
}

#endif // CAPTURE3_TEST_HELPERS_H

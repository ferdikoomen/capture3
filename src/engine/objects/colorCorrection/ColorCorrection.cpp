#include "ColorCorrection.h"

#include <algorithm>

#include "../colorChart/ColorChart.h"
#include "../image/Image.h"
#include "../../../constants/ColorCorrectionConstants.h"
#include "../../../utils/ColorSpaceUtils.h"


namespace Capture3
{

	ColorCorrection::ColorCorrection() :
		exposure(1),
		gains{1, 1, 1},
		matrix{0, 0, 0, 0, 0, 0, 0, 0, 0},
		toneCurve(COLOR_CORRECTION_TONE_CURVE_SIZE),
		sourceAperture(0),
		sourceShutterSpeed(0),
		sourceIso(0)
	{
		// Linear sRGB → XYZ D50
		std::copy(RGB_TO_XYZ_MATRIX, RGB_TO_XYZ_MATRIX + 9, matrix);

		// Identity tone curve
		for (unsigned int i = 0; i < COLOR_CORRECTION_TONE_CURVE_SIZE; i++) {
			toneCurve[i] = (double) i / (double) (COLOR_CORRECTION_TONE_CURVE_SIZE - 1);
		}
	}


	double ColorCorrection::lookupToneCurve(const double Y) const
	{
		const size_t last = toneCurve.size() - 1;
		if (Y >= 1) {
			return Y * toneCurve[last];
		}
		const double position = Y * (double) last;
		const size_t index = std::min((size_t) position, last - 1);
		const double mu = position - (double) index;
		return toneCurve[index] * (1.0 - mu) + toneCurve[index + 1] * mu;
	}


	void ColorCorrection::apply(const double *rgb, double *xyz, const bool useMatrix, const bool useToneCurve) const
	{
		// Stage 1: exposure and white balance
		const double stage1[3] = {
			rgb[0] * exposure * gains[0],
			rgb[1] * exposure * gains[1],
			rgb[2] * exposure * gains[2]
		};

		// Without the matrix stage 1 is linear sRGB (same arithmetic as RGBtoXYZ, without its parallel region)
		const double *forward = useMatrix ? matrix : RGB_TO_XYZ_MATRIX;
		xyz[0] = (stage1[0] * forward[0]) + (stage1[1] * forward[1]) + (stage1[2] * forward[2]);
		xyz[1] = (stage1[0] * forward[3]) + (stage1[1] * forward[4]) + (stage1[2] * forward[5]);
		xyz[2] = (stage1[0] * forward[6]) + (stage1[1] * forward[7]) + (stage1[2] * forward[8]);

		// Tone curve on luminance only, chromaticity kept
		if (useMatrix && useToneCurve && xyz[1] > 0) {
			const double scale = lookupToneCurve(xyz[1]) / xyz[1];
			xyz[0] *= scale;
			xyz[1] *= scale;
			xyz[2] *= scale;
		}
	}


	void ColorCorrection::apply(const cv::Mat &cameraRGB, Image &image, const bool useMatrix, const bool useToneCurve) const
	{
		const int width = (int) image.getSize().getWidth();
		const int height = (int) image.getSize().getHeight();
		CV_Assert(cameraRGB.type() == CV_64FC3 && cameraRGB.cols == width && cameraRGB.rows == height);

		double *xyz = image.getXYZ().getData();

		#pragma omp parallel for schedule(static)
		for (int y = 0; y < height; y++) {
			const double *row = cameraRGB.ptr<double>(y);
			for (int x = 0; x < width; x++) {
				apply(&row[x * 3], &xyz[((size_t) y * width + x) * 3], useMatrix, useToneCurve);
			}
		}

		image.convertXYZ();
		image.gammaCorrection();
	}


	ColorChart *ColorCorrection::createChart(const ColorChart &detected, const bool useMatrix, const bool useToneCurve) const
	{
		auto *chart = new ColorChart();
		const std::vector<ColorChartPatch *> &source = detected.getPatches();
		const std::vector<ColorChartPatch *> &target = chart->getPatches();
		for (size_t i = 0; i < source.size(); i++) {
			double xyz[3];
			apply(source[i]->getRGB(), xyz, useMatrix, useToneCurve);
			target[i]->setXYZ(xyz[0], xyz[1], xyz[2]);
		}
		return chart;
	}


	void ColorCorrection::getMatrixRGB(double *out) const
	{
		for (unsigned int row = 0; row < 3; row++) {
			for (unsigned int col = 0; col < 3; col++) {
				out[row * 3 + col] =
					XYZ_TO_RGB_MATRIX[row * 3 + 0] * matrix[0 * 3 + col] +
					XYZ_TO_RGB_MATRIX[row * 3 + 1] * matrix[1 * 3 + col] +
					XYZ_TO_RGB_MATRIX[row * 3 + 2] * matrix[2 * 3 + col];
			}
		}
	}
}

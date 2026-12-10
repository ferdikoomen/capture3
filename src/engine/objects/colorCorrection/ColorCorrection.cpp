#include "ColorCorrection.h"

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
		// Take the linear sRGB → XYZ D50 matrix from RGBtoXYZ, one column per primary
		for (unsigned int c = 0; c < 3; c++) {
			double rgb[3] = {0, 0, 0};
			double xyz[3];
			rgb[c] = 1;
			RGBtoXYZ(rgb, xyz, 1);
			matrix[0 * 3 + c] = xyz[0];
			matrix[1 * 3 + c] = xyz[1];
			matrix[2 * 3 + c] = xyz[2];
		}

		// Identity tone curve
		for (unsigned int i = 0; i < COLOR_CORRECTION_TONE_CURVE_SIZE; i++) {
			toneCurve[i] = (double) i / (double) (COLOR_CORRECTION_TONE_CURVE_SIZE - 1);
		}
	}


	void ColorCorrection::apply(const double *rgb, double *xyz, const bool useMatrix, const bool useToneCurve) const
	{
		// Stage 1: exposure and white balance
		const double stage1[3] = {
			rgb[0] * exposure * gains[0],
			rgb[1] * exposure * gains[1],
			rgb[2] * exposure * gains[2]
		};

		if (!useMatrix) {
			RGBtoXYZ(stage1, xyz, 1);
			return;
		}

		xyz[0] = matrix[0] * stage1[0] + matrix[1] * stage1[1] + matrix[2] * stage1[2];
		xyz[1] = matrix[3] * stage1[0] + matrix[4] * stage1[1] + matrix[5] * stage1[2];
		xyz[2] = matrix[6] * stage1[0] + matrix[7] * stage1[1] + matrix[8] * stage1[2];

		// The tone curve is not solved yet and stays identity, so it leaves Y unchanged
		(void) useToneCurve;
	}
}

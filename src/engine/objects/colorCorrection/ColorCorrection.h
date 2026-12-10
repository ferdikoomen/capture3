#ifndef CAPTURE3_COLOR_CORRECTION_H
#define CAPTURE3_COLOR_CORRECTION_H


#include <vector>
#include <QtCore/QString>


#include "ColorCorrectionReport.h"


namespace Capture3
{
	// Correction from linear camera RGB to D50 XYZ, solved from a color chart.
	// Stage 1 (always applied): rgb[c] · exposure · gains[c].
	// Matrix (optional): stage-1 RGB → XYZ D50; when off, stage 1 is treated as linear sRGB.
	// Tone curve (optional, only with the matrix): maps Y.
	class ColorCorrection final
	{
		public:
			// Identity: exposure 1, gains 1, matrix = linear sRGB → XYZ D50, tone curve identity
			ColorCorrection();

			// One color: rgb = linear camera RGB, xyz = D50 XYZ
			void apply(const double *rgb, double *xyz, const bool useMatrix, const bool useToneCurve) const;

			// Overall factor
			double exposure;

			// Normalised white balance gains, gains[1] == 1
			double gains[3];

			// Row-major, stage-1 RGB → XYZ D50
			double matrix[9];

			// Samples of Y-out for Y-in uniform over [0, 1]
			std::vector<double> toneCurve;

			ColorCorrectionReport report;

			QString sourceFileName;

			// ISO 8601
			QString created;

			double sourceAperture;
			double sourceShutterSpeed;
			double sourceIso;
	};
}

#endif // CAPTURE3_COLOR_CORRECTION_H

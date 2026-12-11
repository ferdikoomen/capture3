#ifndef CAPTURE3_COLOR_CORRECTION_H
#define CAPTURE3_COLOR_CORRECTION_H


#include <vector>
#include <opencv2/core.hpp>
#include <QtCore/QString>


#include "ColorCorrectionReport.h"


namespace Capture3
{
	class ColorChart;
	class Image;

	// Correction from linear camera RGB to D50 XYZ, solved from a color chart.
	// Stage 1 (always applied): rgb[c] · exposure · gains[c].
	// Matrix (optional): stage-1 RGB → XYZ D50; when off, stage 1 is treated as linear sRGB.
	// Tone curve (optional, only with the matrix): maps Y, scales X and Z by the same factor.
	class ColorCorrection final
	{
		public:
			// Identity: exposure 1, gains 1, matrix = linear sRGB → XYZ D50, tone curve identity
			ColorCorrection();

			// One color: rgb = linear camera RGB, xyz = D50 XYZ. useMatrix == false forces the tone curve off.
			void apply(const double *rgb, double *xyz, const bool useMatrix, const bool useToneCurve) const;

			// cameraRGB: CV_64FC3, linear camera RGB, same size as image.
			// Writes image XYZ, then image.convertXYZ(), then image.gammaCorrection().
			void apply(const cv::Mat &cameraRGB, Image &image, const bool useMatrix, const bool useToneCurve) const;

			// AppDataLocation + "/color-correction.json"
			static QString defaultFilePath();

			// Writes the correction as JSON (full double precision), creating the folder. False on I/O failure.
			bool save(const QString &filePath) const;

			// Reads a correction. False when the file is missing (error stays empty) or invalid (error says why).
			// `this` is only changed on success.
			bool load(const QString &filePath, QString &error);

			// New chart whose patches hold the corrected values of `detected` (set with setXYZ). Caller owns it.
			ColorChart *createChart(const ColorChart &detected, const bool useMatrix, const bool useToneCurve) const;

			// 3×3, row-major: stage-1 RGB → linear sRGB (XYZ D50 → sRGB times `matrix`)
			void getMatrixRGB(double *out) const;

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

		private:
			// Y-out for Y-in, by linear interpolation between the samples
			double lookupToneCurve(const double Y) const;
	};
}

#endif // CAPTURE3_COLOR_CORRECTION_H

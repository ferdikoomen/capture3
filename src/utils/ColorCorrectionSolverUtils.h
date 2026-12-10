#ifndef CAPTURE3_COLOR_CORRECTION_SOLVER_UTILS_H
#define CAPTURE3_COLOR_CORRECTION_SOLVER_UTILS_H


#include <algorithm>
#include <cmath>
#include <vector>
#include <opencv2/core.hpp>
#include <QtCore/QString>


#include "../constants/ColorCorrectionConstants.h"
#include "../engine/objects/colorChart/ColorChart.h"
#include "../engine/objects/colorChart/ColorChartPatch.h"
#include "../engine/objects/colorCorrection/ColorCorrection.h"
#include "../engine/objects/curve/Curve.h"
#include "ColorDistanceUtils.h"
#include "ColorSpaceUtils.h"


namespace Capture3
{

	struct ColorCorrectionResult final
	{
		// True when the chart passed the acceptance checks
		bool accepted = false;

		// Empty when accepted, otherwise why it was rejected
		QString message;

		// Valid only when accepted
		ColorCorrection correction;
	};


	// Delta-E2000 (real CIE units) of matrix · stage1 against the reference Lab, per sample.
	// stage1 and referenceLab hold three values per sample, Lab normalised to 0-1.
	static void calculateColorCorrectionDeltaE(
		const double *matrix,
		const std::vector<double> &stage1,
		const std::vector<double> &referenceLab,
		std::vector<double> &deltaE
	)
	{
		const unsigned int count = (unsigned int) (stage1.size() / 3);
		std::vector<double> xyz(stage1.size());
		std::vector<double> lab(stage1.size());
		for (unsigned int i = 0; i < count; i++) {
			const double *rgb = &stage1[i * 3];
			xyz[i * 3 + 0] = matrix[0] * rgb[0] + matrix[1] * rgb[1] + matrix[2] * rgb[2];
			xyz[i * 3 + 1] = matrix[3] * rgb[0] + matrix[4] * rgb[1] + matrix[5] * rgb[2];
			xyz[i * 3 + 2] = matrix[6] * rgb[0] + matrix[7] * rgb[1] + matrix[8] * rgb[2];
		}
		XYZtoLAB(xyz.data(), lab.data(), count);

		deltaE.resize(count);
		for (unsigned int i = 0; i < count; i++) {
			deltaE[i] = calculateDeltaCIE2000(&lab[i * 3], &referenceLab[i * 3]);
		}
	}


	static double calculateColorCorrectionMeanDeltaE(
		const double *matrix,
		const std::vector<double> &stage1,
		const std::vector<double> &referenceLab
	)
	{
		std::vector<double> deltaE;
		calculateColorCorrectionDeltaE(matrix, stage1, referenceLab, deltaE);
		double sum = 0;
		for (const double value : deltaE) {
			sum += value;
		}
		return deltaE.empty() ? 0 : sum / (double) deltaE.size();
	}


	// Levenberg-Marquardt on the nine matrix values with a numeric Jacobian. The residuals are
	// sqrt(deltaE + epsilon), so the sum of squares is the sum of delta-E (plus a constant) and
	// the minimum is the minimum of the mean delta-E. Epsilon keeps the residuals smooth near zero.
	static void refineColorCorrectionMatrix(
		double *matrix,
		const std::vector<double> &stage1,
		const std::vector<double> &referenceLab
	)
	{
		const double epsilon = 1e-3;
		const double step = 1e-7;
		const unsigned int iterations = 100;
		const int params = 9;

		std::vector<double> deltaE;
		const auto residuals = [&](const double *values, cv::Mat &result) -> double {
			calculateColorCorrectionDeltaE(values, stage1, referenceLab, deltaE);
			result.create((int) deltaE.size(), 1, CV_64F);
			double cost = 0;
			for (size_t i = 0; i < deltaE.size(); i++) {
				const double value = std::sqrt(deltaE[i] + epsilon);
				result.at<double>((int) i, 0) = value;
				cost += value * value;
			}
			return cost;
		};

		double current[params];
		std::copy(matrix, matrix + params, current);

		cv::Mat residual;
		double cost = residuals(current, residual);
		const int count = residual.rows;
		double lambda = 1e-3;

		for (unsigned int iteration = 0; iteration < iterations; iteration++) {

			// Numeric Jacobian (forward differences)
			cv::Mat jacobian(count, params, CV_64F);
			cv::Mat shifted;
			for (int j = 0; j < params; j++) {
				double values[params];
				std::copy(current, current + params, values);
				values[j] += step;
				residuals(values, shifted);
				for (int i = 0; i < count; i++) {
					jacobian.at<double>(i, j) = (shifted.at<double>(i, 0) - residual.at<double>(i, 0)) / step;
				}
			}
			const cv::Mat normal = jacobian.t() * jacobian;
			const cv::Mat gradient = jacobian.t() * residual;

			// Raise the damping until a step lowers the cost
			bool improved = false;
			double trialCost = cost;
			cv::Mat trialResidual;
			double trial[params];
			while (lambda < 1e10) {
				cv::Mat damped = normal.clone();
				for (int j = 0; j < params; j++) {
					damped.at<double>(j, j) += lambda * (normal.at<double>(j, j) + 1e-12);
				}
				cv::Mat delta;
				cv::solve(damped, -gradient, delta, cv::DECOMP_SVD);
				for (int j = 0; j < params; j++) {
					trial[j] = current[j] + delta.at<double>(j, 0);
				}
				trialCost = residuals(trial, trialResidual);
				if (trialCost < cost) {
					improved = true;
					lambda = std::max(lambda / 10.0, 1e-12);
					break;
				}
				lambda *= 10.0;
			}
			if (!improved) {
				break;
			}

			const double gain = cost - trialCost;
			std::copy(trial, trial + params, current);
			residual = trialResidual;
			cost = trialCost;
			if (gain < cost * 1e-10) {
				break;
			}
		}

		std::copy(current, current + params, matrix);
	}


	// Tone curve from (corrected Y, reference Y) points, sampled uniformly over [0, 1]. The fitted curve is
	// only used between the darkest and brightest corrected Y: below it the line from the origin to the
	// curve at the darkest point, above it the ratio curve / Y of the brightest point is held (as in
	// ColorCorrection::lookupToneCurve for Y >= 1). Sample 0 is 0 and the samples are made non-decreasing.
	static void fitColorCorrectionToneCurve(
		const std::vector<double> &correctedY,
		const std::vector<double> &referenceY,
		std::vector<double> &toneCurve
	)
	{
		Curve curve;
		for (size_t i = 0; i < correctedY.size(); i++) {
			curve.add(correctedY[i], referenceY[i], nullptr);
		}
		curve.finalize();

		const auto range = std::minmax_element(correctedY.begin(), correctedY.end());
		const double minY = *range.first;
		const double maxY = *range.second;
		const double slopeDark = curve.getY(minY) / minY;
		const double slopeBright = curve.getY(maxY) / maxY;

		const unsigned int size = COLOR_CORRECTION_TONE_CURVE_SIZE;
		toneCurve.resize(size);
		toneCurve[0] = 0;
		for (unsigned int i = 1; i < size; i++) {
			const double Y = (double) i / (double) (size - 1);
			double value;
			if (Y < minY) {
				value = Y * slopeDark;
			} else if (Y > maxY) {
				value = Y * slopeBright;
			} else {
				value = curve.getY(Y);
			}
			toneCurve[i] = std::max(value, toneCurve[i - 1]);
		}
	}


	// Linear matrix: least squares of stage1 · M^T = XYZ over the samples not equal to `skip`
	static void solveColorCorrectionLinearMatrix(
		const std::vector<double> &stage1,
		const std::vector<double> &referenceXYZ,
		double *matrix,
		const int skip = -1
	)
	{
		const int count = (int) (stage1.size() / 3);
		const int rows = skip >= 0 ? count - 1 : count;
		cv::Mat A(rows, 3, CV_64F);
		cv::Mat B(rows, 3, CV_64F);
		int row = 0;
		for (int i = 0; i < count; i++) {
			if (i == skip) {
				continue;
			}
			for (int c = 0; c < 3; c++) {
				A.at<double>(row, c) = stage1[i * 3 + c];
				B.at<double>(row, c) = referenceXYZ[i * 3 + c];
			}
			row++;
		}
		cv::Mat X;
		cv::solve(A, B, X, cv::DECOMP_SVD);
		for (int r = 0; r < 3; r++) {
			for (int col = 0; col < 3; col++) {
				matrix[r * 3 + col] = X.at<double>(col, r);
			}
		}
	}


	static double calculateColorCorrectionMedian(std::vector<double> values)
	{
		if (values.empty()) {
			return 0;
		}
		std::sort(values.begin(), values.end());
		const size_t middle = values.size() / 2;
		return values.size() % 2 == 1 ? values[middle] : (values[middle - 1] + values[middle]) / 2.0;
	}


	// (max - min) / mean of the stage-1 green of the unclipped border patches whose reference L (real
	// units) lies inside [minL, maxL]. Zero with fewer than two such patches.
	static double calculateColorCorrectionLightingSpread(
		const ColorChart &reference,
		const ColorChart &detected,
		const ColorCorrection &correction,
		const double minL,
		const double maxL
	)
	{
		const std::vector<ColorChartPatch *> &referenceBorder = reference.getPatchesBorder();
		const std::vector<ColorChartPatch *> &detectedBorder = detected.getPatchesBorder();
		std::vector<double> values;
		for (size_t i = 0; i < detectedBorder.size(); i++) {
			const double L = referenceBorder[i]->getLAB()[0] * 100.0;
			const double *rgb = detectedBorder[i]->getRGB();
			bool inside = true;
			for (unsigned int c = 0; c < 3; c++) {
				if (rgb[c] <= COLOR_CORRECTION_CLIP_MIN || rgb[c] >= COLOR_CORRECTION_CLIP_MAX) {
					inside = false;
				}
			}
			if (inside && L >= minL && L <= maxL) {
				values.push_back(rgb[1] * correction.exposure * correction.gains[1]);
			}
		}
		if (values.size() < 2) {
			return 0;
		}
		const auto range = std::minmax_element(values.begin(), values.end());
		double sum = 0;
		for (const double value : values) {
			sum += value;
		}
		const double mean = sum / (double) values.size();
		return mean > 0 ? (*range.second - *range.first) / mean : 0;
	}


	// refine == false keeps the linear least squares matrix (to compare against the refined one)
	static ColorCorrectionResult solveColorCorrection(
		const ColorChart &reference,
		const ColorChart &detected,
		const bool refine = true
	)
	{
		ColorCorrectionResult result;
		ColorCorrection &correction = result.correction;

		const std::vector<ColorChartPatch *> &referenceFit = reference.getPatchesFit();
		const std::vector<ColorChartPatch *> &detectedFit = detected.getPatchesFit();
		const unsigned int fitCount = (unsigned int) detectedFit.size();

		// Usable patches: every raw channel inside (min, max)
		std::vector<bool> usable(fitCount, false);
		unsigned int usableCount = 0;
		for (unsigned int i = 0; i < fitCount; i++) {
			const double *rgb = detectedFit[i]->getRGB();
			bool inside = true;
			for (unsigned int c = 0; c < 3; c++) {
				if (rgb[c] <= COLOR_CORRECTION_CLIP_MIN || rgb[c] >= COLOR_CORRECTION_CLIP_MAX) {
					inside = false;
				}
			}
			usable[i] = inside;
			if (inside) {
				usableCount++;
			} else {
				correction.report.excluded.append(detectedFit[i]->getLabel());
			}
		}
		if (usableCount < COLOR_CORRECTION_MIN_PATCHES) {
			result.message = QString("too many clipped patches (%1 of %2 usable)").arg(usableCount).arg(fitCount);
			return result;
		}

		// Position of a detected patch in the fit list (the lists have the same order in both charts)
		const auto fitIndex = [&](const ColorChartPatch *patch) -> unsigned int {
			return (unsigned int) (std::find(detectedFit.begin(), detectedFit.end(), patch) - detectedFit.begin());
		};

		// Stage 1: per channel least squares gain that maps the raw neutrals to the reference Y
		double numerator[3] = {0, 0, 0};
		double denominator[3] = {0, 0, 0};
		for (const ColorChartPatch *patch : detected.getPatchesFitNeutral()) {
			const unsigned int index = fitIndex(patch);
			if (index >= fitCount || !usable[index]) {
				continue;
			}
			const double *rgb = patch->getRGB();
			const double Y = referenceFit[index]->getXYZ()[1];
			for (unsigned int c = 0; c < 3; c++) {
				numerator[c] += rgb[c] * Y;
				denominator[c] += rgb[c] * rgb[c];
			}
		}
		if (denominator[0] <= 0 || denominator[1] <= 0 || denominator[2] <= 0) {
			result.message = "no usable neutral patches";
			return result;
		}
		const double gain[3] = {
			numerator[0] / denominator[0],
			numerator[1] / denominator[1],
			numerator[2] / denominator[2]
		};
		correction.exposure = gain[1];
		correction.gains[0] = gain[0] / gain[1];
		correction.gains[1] = 1.0;
		correction.gains[2] = gain[2] / gain[1];

		// The usable grey ramp patches, sorted by reference L, must have strictly increasing stage-1 green
		std::vector<unsigned int> ramp;
		for (const ColorChartPatch *patch : detected.getPatchesRamp()) {
			const unsigned int index = fitIndex(patch);
			if (index < fitCount && usable[index]) {
				ramp.push_back(index);
			}
		}
		if (ramp.size() < COLOR_CORRECTION_MIN_RAMP_PATCHES) {
			result.message = QString("grey ramp has too few usable patches (%1 of %2)")
				.arg(ramp.size())
				.arg(detected.getPatchesRamp().size());
			return result;
		}
		std::sort(ramp.begin(), ramp.end(), [&](const unsigned int a, const unsigned int b) {
			return referenceFit[a]->getLAB()[0] < referenceFit[b]->getLAB()[0];
		});
		for (size_t i = 1; i < ramp.size(); i++) {
			const double previous = detectedFit[ramp[i - 1]]->getRGB()[1] * gain[1];
			const double next = detectedFit[ramp[i]]->getRGB()[1] * gain[1];
			if (!(next > previous)) {
				result.message = "grey ramp out of order";
				return result;
			}
		}

		// Collect stage-1 RGB, reference XYZ and reference Lab of the usable patches
		std::vector<double> stage1;
		std::vector<double> referenceXYZ;
		std::vector<double> referenceLab;
		for (unsigned int i = 0; i < fitCount; i++) {
			if (!usable[i]) {
				continue;
			}
			const double *rgb = detectedFit[i]->getRGB();
			const double *xyz = referenceFit[i]->getXYZ();
			const double *lab = referenceFit[i]->getLAB();
			for (unsigned int c = 0; c < 3; c++) {
				stage1.push_back(rgb[c] * correction.exposure * correction.gains[c]);
				referenceXYZ.push_back(xyz[c]);
				referenceLab.push_back(lab[c]);
			}
		}

		solveColorCorrectionLinearMatrix(stage1, referenceXYZ, correction.matrix);

		const double linearMean = calculateColorCorrectionMeanDeltaE(correction.matrix, stage1, referenceLab);
		if (!(linearMean <= COLOR_CORRECTION_MAX_DELTA_E)) {
			result.message = QString("fit too poor (mean delta-E %1)").arg(linearMean, 0, 'f', 1);
			return result;
		}

		// Refine on delta-E2000, keep the linear result unless the mean is lower
		if (refine) {
			double refined[9];
			std::copy(correction.matrix, correction.matrix + 9, refined);
			refineColorCorrectionMatrix(refined, stage1, referenceLab);
			if (calculateColorCorrectionMeanDeltaE(refined, stage1, referenceLab) < linearMean) {
				std::copy(refined, refined + 9, correction.matrix);
			}
		}

		// Tone curve: corrected Y against reference Y of the usable neutral fit patches
		std::vector<double> correctedY;
		std::vector<double> neutralY;
		for (const ColorChartPatch *patch : detected.getPatchesFitNeutral()) {
			const unsigned int index = fitIndex(patch);
			if (index >= fitCount || !usable[index]) {
				continue;
			}
			double xyz[3];
			correction.apply(patch->getRGB(), xyz, true, false);
			correctedY.push_back(xyz[1]);
			neutralY.push_back(referenceFit[index]->getXYZ()[1]);
		}
		fitColorCorrectionToneCurve(correctedY, neutralY, correction.toneCurve);

		// Quality report
		ColorCorrectionReport &report = correction.report;
		std::vector<double> beforeDeltaE;
		std::vector<double> afterDeltaE;
		for (unsigned int i = 0; i < fitCount; i++) {
			if (!usable[i]) {
				continue;
			}
			double xyz[3];
			double lab[3];
			correction.apply(detectedFit[i]->getRGB(), xyz, false, false);
			XYZtoLAB(xyz, lab, 1);
			beforeDeltaE.push_back(calculateDeltaCIE2000(lab, referenceFit[i]->getLAB()));
			correction.apply(detectedFit[i]->getRGB(), xyz, true, true);
			XYZtoLAB(xyz, lab, 1);
			afterDeltaE.push_back(calculateDeltaCIE2000(lab, referenceFit[i]->getLAB()));
		}
		const auto summarize = [](const std::vector<double> &values, double &mean, double &median, double &max) {
			double sum = 0;
			for (const double value : values) {
				sum += value;
			}
			mean = sum / (double) values.size();
			median = calculateColorCorrectionMedian(values);
			max = *std::max_element(values.begin(), values.end());
		};
		summarize(beforeDeltaE, report.beforeMean, report.beforeMedian, report.beforeMax);
		summarize(afterDeltaE, report.afterMean, report.afterMedian, report.afterMax);

		// Leave one out: the linear matrix without a patch, scored on that patch
		double leaveOneOutSum = 0;
		double leaveOneOutMax = 0;
		for (unsigned int i = 0; i < usableCount; i++) {
			double matrix[9];
			solveColorCorrectionLinearMatrix(stage1, referenceXYZ, matrix, (int) i);
			const std::vector<double> sample(stage1.begin() + i * 3, stage1.begin() + i * 3 + 3);
			const std::vector<double> sampleLab(referenceLab.begin() + i * 3, referenceLab.begin() + i * 3 + 3);
			const double deltaE = calculateColorCorrectionMeanDeltaE(matrix, sample, sampleLab);
			leaveOneOutSum += deltaE;
			leaveOneOutMax = std::max(leaveOneOutMax, deltaE);
		}
		report.leaveOneOutMean = leaveOneOutSum / (double) usableCount;
		report.leaveOneOutMax = leaveOneOutMax;

		// Lighting spread over the border patches (reference L in real units)
		report.lightingSpreadWhite = calculateColorCorrectionLightingSpread(reference, detected, correction, 90.0, 100.0);
		report.lightingSpreadGrey = calculateColorCorrectionLightingSpread(reference, detected, correction, 40.0, 60.0);

		result.accepted = true;
		return result;
	}
}


#endif // CAPTURE3_COLOR_CORRECTION_SOLVER_UTILS_H

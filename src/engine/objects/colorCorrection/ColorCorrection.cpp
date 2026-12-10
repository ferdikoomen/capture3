#include "ColorCorrection.h"

#include <algorithm>
#include <cmath>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>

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


	namespace
	{
		QJsonArray toJsonArray(const double *values, const size_t count)
		{
			QJsonArray array;
			for (size_t i = 0; i < count; i++) {
				array.append(values[i]);
			}
			return array;
		}

		// Exactly `count` finite numbers
		bool readNumbers(const QJsonValue &value, const size_t count, double *out)
		{
			if (!value.isArray()) {
				return false;
			}
			const QJsonArray array = value.toArray();
			if ((size_t) array.size() != count) {
				return false;
			}
			for (size_t i = 0; i < count; i++) {
				const QJsonValue item = array[(qsizetype) i];
				if (!item.isDouble() || !std::isfinite(item.toDouble())) {
					return false;
				}
				out[i] = item.toDouble();
			}
			return true;
		}

		bool readNumber(const QJsonValue &value, double &out)
		{
			return readNumbers(QJsonArray{value}, 1, &out);
		}

		// Optional number: absent keeps `out`, present must be finite
		bool readOptionalNumber(const QJsonObject &object, const QString &key, double &out)
		{
			return !object.contains(key) || readNumber(object[key], out);
		}
	}


	QString ColorCorrection::defaultFilePath()
	{
		return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/color-correction.json";
	}


	bool ColorCorrection::save(const QString &filePath) const
	{
		QJsonObject source;
		source["fileName"] = sourceFileName;
		source["aperture"] = sourceAperture;
		source["shutterSpeed"] = sourceShutterSpeed;
		source["iso"] = sourceIso;

		QJsonObject before;
		before["mean"] = report.beforeMean;
		before["median"] = report.beforeMedian;
		before["max"] = report.beforeMax;

		QJsonObject after;
		after["mean"] = report.afterMean;
		after["median"] = report.afterMedian;
		after["max"] = report.afterMax;

		QJsonObject leaveOneOut;
		leaveOneOut["mean"] = report.leaveOneOutMean;
		leaveOneOut["max"] = report.leaveOneOutMax;

		QJsonObject reportObject;
		reportObject["before"] = before;
		reportObject["after"] = after;
		reportObject["leaveOneOut"] = leaveOneOut;
		reportObject["lightingSpreadWhite"] = report.lightingSpreadWhite;
		reportObject["lightingSpreadGrey"] = report.lightingSpreadGrey;
		reportObject["excluded"] = QJsonArray::fromStringList(report.excluded);

		QJsonObject root;
		root["version"] = (int) COLOR_CORRECTION_FORMAT_VERSION;
		root["created"] = created;
		root["source"] = source;
		root["exposure"] = exposure;
		root["gains"] = toJsonArray(gains, 3);
		root["matrix"] = toJsonArray(matrix, 9);
		root["toneCurve"] = toJsonArray(toneCurve.data(), toneCurve.size());
		root["report"] = reportObject;

		if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) {
			return false;
		}
		QSaveFile file(filePath);
		if (!file.open(QIODevice::WriteOnly)) {
			return false;
		}
		if (file.write(QJsonDocument(root).toJson()) < 0) {
			return false;
		}
		return file.commit();
	}


	bool ColorCorrection::load(const QString &filePath, QString &error)
	{
		error.clear();

		QFile file(filePath);
		if (!file.exists()) {
			return false;
		}
		if (!file.open(QIODevice::ReadOnly)) {
			error = "Could not read " + filePath;
			return false;
		}

		QJsonParseError parseError;
		const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
		if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
			error = "Not a valid color correction file";
			return false;
		}
		const QJsonObject root = document.object();

		// Parse into a temporary so that `this` stays untouched on any failure
		ColorCorrection parsed;

		double version = 0;
		if (!readNumber(root["version"], version) || version != (double) COLOR_CORRECTION_FORMAT_VERSION) {
			error = "Unsupported color correction version";
			return false;
		}
		if (!readNumber(root["exposure"], parsed.exposure) || parsed.exposure <= 0) {
			error = "Invalid exposure";
			return false;
		}
		if (!readNumbers(root["gains"], 3, parsed.gains) ||
			parsed.gains[0] <= 0 || parsed.gains[1] <= 0 || parsed.gains[2] <= 0) {
			error = "Invalid white balance gains";
			return false;
		}
		if (!readNumbers(root["matrix"], 9, parsed.matrix)) {
			error = "Invalid matrix";
			return false;
		}
		parsed.toneCurve.assign(COLOR_CORRECTION_TONE_CURVE_SIZE, 0);
		if (!readNumbers(root["toneCurve"], COLOR_CORRECTION_TONE_CURVE_SIZE, parsed.toneCurve.data()) ||
			parsed.toneCurve[0] != 0 ||
			!std::is_sorted(parsed.toneCurve.begin(), parsed.toneCurve.end())) {
			error = "Invalid tone curve";
			return false;
		}

		parsed.created = root["created"].toString();

		const QJsonObject source = root["source"].toObject();
		parsed.sourceFileName = source["fileName"].toString();
		if (!readOptionalNumber(source, "aperture", parsed.sourceAperture) ||
			!readOptionalNumber(source, "shutterSpeed", parsed.sourceShutterSpeed) ||
			!readOptionalNumber(source, "iso", parsed.sourceIso)) {
			error = "Invalid source information";
			return false;
		}

		const QJsonObject reportObject = root["report"].toObject();
		const QJsonObject before = reportObject["before"].toObject();
		const QJsonObject after = reportObject["after"].toObject();
		const QJsonObject leaveOneOut = reportObject["leaveOneOut"].toObject();
		ColorCorrectionReport &r = parsed.report;
		if (!readOptionalNumber(before, "mean", r.beforeMean) ||
			!readOptionalNumber(before, "median", r.beforeMedian) ||
			!readOptionalNumber(before, "max", r.beforeMax) ||
			!readOptionalNumber(after, "mean", r.afterMean) ||
			!readOptionalNumber(after, "median", r.afterMedian) ||
			!readOptionalNumber(after, "max", r.afterMax) ||
			!readOptionalNumber(leaveOneOut, "mean", r.leaveOneOutMean) ||
			!readOptionalNumber(leaveOneOut, "max", r.leaveOneOutMax) ||
			!readOptionalNumber(reportObject, "lightingSpreadWhite", r.lightingSpreadWhite) ||
			!readOptionalNumber(reportObject, "lightingSpreadGrey", r.lightingSpreadGrey)) {
			error = "Invalid quality report";
			return false;
		}
		for (const QJsonValue &label : reportObject["excluded"].toArray()) {
			r.excluded.append(label.toString());
		}

		*this = parsed;
		return true;
	}
}

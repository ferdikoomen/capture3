#ifndef CAPTURE3_COLOR_CORRECTION_MESSAGE_UTILS_H
#define CAPTURE3_COLOR_CORRECTION_MESSAGE_UTILS_H


#include <cmath>
#include <QtCore/QDateTime>
#include <QtCore/QStringList>


#include "../constants/ColorCorrectionConstants.h"
#include "../engine/objects/colorCorrection/ColorCorrection.h"


namespace Capture3
{

	// True when two exposure values are both known (above 0) and differ by more than 1 %
	static bool colorCorrectionValueDiffers(const double value, const double source)
	{
		return value > 0 && source > 0 && std::abs(value - source) > source * 0.01;
	}


	// True when the aperture, shutter speed or ISO of an image (EXIF, 0 = unknown) differs
	// from the chart capture the correction was solved from
	static bool colorCorrectionExposureDiffers(
		const double aperture,
		const double shutterSpeed,
		const double iso,
		const ColorCorrection &correction
	)
	{
		return colorCorrectionValueDiffers(aperture, correction.sourceAperture) ||
			colorCorrectionValueDiffers(shutterSpeed, correction.sourceShutterSpeed) ||
			colorCorrectionValueDiffers(iso, correction.sourceIso);
	}


	// Status line for an image shown uncorrected because there is no saved correction.
	// chartRejected: a chart-like shape was found in the image and rejected (reported separately).
	static QString colorCorrectionUncorrectedMessage(const bool chartRejected)
	{
		return chartRejected
			? QString("No saved correction — image shown uncorrected")
			: QString("No chart found and no saved correction — image shown uncorrected");
	}


	// Warnings and status lines for an image the correction is applied to, in display order:
	// excluded patches, uneven lighting, changed exposure and, when the chart was not in
	// this image, where the correction came from.
	static QStringList colorCorrectionMessages(
		const ColorCorrection &correction,
		const bool chartInImage,
		const double aperture,
		const double shutterSpeed,
		const double iso
	)
	{
		QStringList messages;

		const ColorCorrectionReport &report = correction.report;
		if (!report.excluded.isEmpty()) {
			messages << QString("%1 patches excluded: %2").arg(report.excluded.size()).arg(report.excluded.join(", "));
		}
		if (report.lightingSpreadWhite > COLOR_CORRECTION_LIGHTING_SPREAD_MAX) {
			messages << QString("Lighting spread %1 % on white border patches").arg(std::round(report.lightingSpreadWhite * 100.0));
		}
		if (report.lightingSpreadGrey > COLOR_CORRECTION_LIGHTING_SPREAD_MAX) {
			messages << QString("Lighting spread %1 % on grey border patches").arg(std::round(report.lightingSpreadGrey * 100.0));
		}
		if (colorCorrectionExposureDiffers(aperture, shutterSpeed, iso, correction)) {
			messages << "Exposure differs from the chart capture";
		}
		if (!chartInImage) {
			const QDateTime created = QDateTime::fromString(correction.created, Qt::ISODate);
			const QString date = created.isValid() ? created.toString("yyyy-MM-dd") : correction.created;
			const QString source = correction.sourceFileName.isEmpty() ? QString("unknown") : correction.sourceFileName;
			messages << "Using saved correction from " + source + (date.isEmpty() ? QString() : ", " + date);
		}

		return messages;
	}
}


#endif // CAPTURE3_COLOR_CORRECTION_MESSAGE_UTILS_H

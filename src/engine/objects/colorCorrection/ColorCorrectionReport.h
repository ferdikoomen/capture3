#ifndef CAPTURE3_COLOR_CORRECTION_REPORT_H
#define CAPTURE3_COLOR_CORRECTION_REPORT_H


#include <QtCore/QStringList>


namespace Capture3
{
	// Quality figures of a solved correction, delta-E values in real CIE units
	struct ColorCorrectionReport final
	{
		double beforeMean = 0;
		double beforeMedian = 0;
		double beforeMax = 0;
		double afterMean = 0;
		double afterMedian = 0;
		double afterMax = 0;
		double leaveOneOutMean = 0;
		double leaveOneOutMax = 0;
		double lightingSpreadWhite = 0;
		double lightingSpreadGrey = 0;

		// Labels of the fit patches that were left out of the fit (clipped)
		QStringList excluded;
	};
}

#endif // CAPTURE3_COLOR_CORRECTION_REPORT_H

#ifndef CAPTURE3_TEST_COLOR_CORRECTION_APPLY_H
#define CAPTURE3_TEST_COLOR_CORRECTION_APPLY_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorCorrectionApply final : public QObject
	{
		Q_OBJECT

		private slots:

			void toneCurveRemovesNeutralNonLinearity();

			void toneCurveIsMonotoneAndStartsAtZero();

			void toneCurveIsLinearBelowDarkestNeutral();

			void matrixOffForcesToneCurveOff();

			void matrixOffIsStageOneAsSRGB();

			void imageApplyMatchesSingleColour();

			void noNaNForHostilePixels();

			void createChartHoldsCorrectedValues();

			void matrixRGBMapsStageOneToLinearSRGB();
	};
}

#endif // CAPTURE3_TEST_COLOR_CORRECTION_APPLY_H

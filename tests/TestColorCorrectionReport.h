#ifndef CAPTURE3_TEST_COLOR_CORRECTION_REPORT_H
#define CAPTURE3_TEST_COLOR_CORRECTION_REPORT_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorCorrectionReport final : public QObject
	{
		Q_OBJECT

		private slots:

			void perfectChartReportsNearZeroAfter();

			void leaveOneOutIsNotBelowAfterForNoisyChart();

			void evenLightingHasZeroSpread();

			void unevenLightingIsMeasured();
	};
}

#endif // CAPTURE3_TEST_COLOR_CORRECTION_REPORT_H

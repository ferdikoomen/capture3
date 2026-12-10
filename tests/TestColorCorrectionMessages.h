#ifndef CAPTURE3_TEST_COLOR_CORRECTION_MESSAGES_H
#define CAPTURE3_TEST_COLOR_CORRECTION_MESSAGES_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorCorrectionMessages final : public QObject
	{
		Q_OBJECT

		private slots:

			void exposureWithinOnePercentIsTheSame();

			void exposureAboveOnePercentDiffers();

			void unknownExposureIsNotCompared();

			void cleanChartHasNoMessages();

			void excludedPatchesAreListed();

			void lightingSpreadAboveLimitIsReported();

			void savedCorrectionNamesSourceAndDate();

			void uncorrectedMessageDependsOnRejectedChart();

			void messagesComeInOrder();
	};
}

#endif // CAPTURE3_TEST_COLOR_CORRECTION_MESSAGES_H

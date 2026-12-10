#ifndef CAPTURE3_TEST_COLOR_CORRECTION_SOLVER_H
#define CAPTURE3_TEST_COLOR_CORRECTION_SOLVER_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorCorrectionSolver final : public QObject
	{
		Q_OBJECT

		private slots:

			void recoversKnownCorrection();

			void isIndependentOfExposure();

			void excludesClippedPatches();

			void rejectsWhenTooManyClipped();

			void rejectsScrambledChart();

			void rejectsChartEqualToNothing();

			void rejectsTooFewUsableRampPatches();

			void rejectsPermutedColorPatches();

			void refinementLowersMeanDeltaE();
	};
}

#endif // CAPTURE3_TEST_COLOR_CORRECTION_SOLVER_H

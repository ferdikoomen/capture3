#ifndef CAPTURE3_TEST_COLOR_CORRECTION_COMPONENT_H
#define CAPTURE3_TEST_COLOR_CORRECTION_COMPONENT_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorCorrectionComponent final : public QObject
	{
		Q_OBJECT

		private slots:

			void matrixOffDisablesToneCurve();

			void stagesChangedFiresOncePerUserChange();

			void showAndResetDoNotFireStagesChanged();

			void showKeepsSwitchState();

			void resetDisablesSwitches();

			void showFillsExposureAndGains();

			void setMessagesReplacesPreviousOnes();

			void setMatrixFillsNineFields();

			void setMatrixClampsAndZeroesOffsets();

			void openButtonIsBelowCaptureButton();
	};
}

#endif // CAPTURE3_TEST_COLOR_CORRECTION_COMPONENT_H

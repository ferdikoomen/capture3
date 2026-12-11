#ifndef CAPTURE3_TEST_COLOR_CORRECTION_FILE_H
#define CAPTURE3_TEST_COLOR_CORRECTION_FILE_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorCorrectionFile final : public QObject
	{
		Q_OBJECT

		private slots:

			void roundTripAppliesIdentically();

			void doublesSurviveTheFileExactly();

			void saveCreatesMissingFolder();

			void saveFailsOnUnwritablePath();

			void defaultFilePathNamesTheFile();

			void missingFileIsNotAnError();

			void damagedFilesAreRejected_data();

			void damagedFilesAreRejected();
	};
}

#endif // CAPTURE3_TEST_COLOR_CORRECTION_FILE_H

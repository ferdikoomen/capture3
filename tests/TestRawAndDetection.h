#ifndef CAPTURE3_TEST_RAW_AND_DETECTION_H
#define CAPTURE3_TEST_RAW_AND_DETECTION_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestRawAndDetection final : public QObject
	{
		Q_OBJECT

		private slots:

			void blankImageHasNoChart();

			void testFileLoadsAndHasChart();

			void missingFileReturnsNull();

			void nonRawFileReturnsNull();
	};
}

#endif // CAPTURE3_TEST_RAW_AND_DETECTION_H

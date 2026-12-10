#include "TestRawAndDetection.h"

#include <memory>

#include <QTemporaryFile>
#include <QtSql/QSqlDatabase>

#include "../src/constants/CameraConstants.h"
#include "../src/engine/objects/camera/Camera.h"
#include "../src/engine/objects/colorChart/ColorChart.h"
#include "../src/engine/objects/image/Image.h"
#include "../src/engine/objects/raw/RawProcessor.h"
#include "../src/utils/ColorChartDetectionUtils.h"


namespace Capture3
{

	void TestRawAndDetection::blankImageHasNoChart()
	{
		Image image(CAMERA_RAW_WIDTH, CAMERA_RAW_HEIGHT);
		std::unique_ptr<ColorChart> chart(detectColorChart(&image));
		QVERIFY(chart == nullptr);
	}


	void TestRawAndDetection::testFileLoadsAndHasChart()
	{
		RawProcessor processor;
		std::unique_ptr<Image> image(processor.processFile(CAPTURE3_TEST_NEF));
		QVERIFY(image != nullptr);
		QVERIFY(image->getMeta().exifIso > 0);
		QVERIFY(image->getMeta().exifShutterSpeed > 0);
		QCOMPARE(image->getMeta().fileName, QString("DSC_0001.NEF"));
		image->convertRGB();
		std::unique_ptr<ColorChart> chart(detectColorChart(image.get()));
		QVERIFY(chart != nullptr);
	}


	void TestRawAndDetection::missingFileReturnsNull()
	{
		RawProcessor processor;
		QVERIFY(processor.processFile("/nonexistent/file.NEF") == nullptr);
	}


	void TestRawAndDetection::nonRawFileReturnsNull()
	{
		QTemporaryFile file;
		QVERIFY(file.open());
		file.write("this is not a raw file");
		file.flush();

		RawProcessor processor;
		QVERIFY(processor.processFile(file.fileName()) == nullptr);
	}


	void TestRawAndDetection::cameraOpensFileWithoutConnection()
	{
		// No camera is connected in the tests, opening a file must not need one
		{
			Project project;
			Camera camera(project);
			std::unique_ptr<Image> image(camera.open(CAPTURE3_TEST_NEF));
			QVERIFY(image != nullptr);
			QCOMPARE(image->getMeta().fileName, QString("DSC_0001.NEF"));
			QVERIFY(camera.open("/nonexistent/file.NEF") == nullptr);
		}

		// The project registers the default database connection, remove it so a later project can add it again
		QSqlDatabase::removeDatabase(QSqlDatabase::defaultConnection);
	}
}

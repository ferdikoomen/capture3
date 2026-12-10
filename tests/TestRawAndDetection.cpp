#include "TestRawAndDetection.h"

#include <memory>

#include <QTemporaryFile>

#include "../src/constants/CameraConstants.h"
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
		QVERIFY(!image->getMeta().fileName.isEmpty());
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
}

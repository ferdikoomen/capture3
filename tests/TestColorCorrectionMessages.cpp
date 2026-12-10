#include "TestColorCorrectionMessages.h"

#include "../src/engine/objects/colorCorrection/ColorCorrection.h"
#include "../src/utils/ColorCorrectionMessageUtils.h"


namespace Capture3
{

	namespace
	{
		ColorCorrection makeCorrection()
		{
			ColorCorrection correction;
			correction.sourceFileName = "DSC_0001.NEF";
			correction.created = "2026-12-10T14:30:00";
			correction.sourceAperture = 8.0;
			correction.sourceShutterSpeed = 0.01;
			correction.sourceIso = 100.0;
			return correction;
		}
	}


	void TestColorCorrectionMessages::exposureWithinOnePercentIsTheSame()
	{
		const ColorCorrection correction = makeCorrection();
		QVERIFY(!colorCorrectionExposureDiffers(8.0, 0.01, 100.0, correction));
		QVERIFY(!colorCorrectionExposureDiffers(8.07, 0.01009, 100.9, correction));
		QVERIFY(!colorCorrectionExposureDiffers(7.93, 0.00991, 99.1, correction));
	}


	void TestColorCorrectionMessages::exposureAboveOnePercentDiffers()
	{
		const ColorCorrection correction = makeCorrection();
		QVERIFY(colorCorrectionExposureDiffers(8.1, 0.01, 100.0, correction));
		QVERIFY(colorCorrectionExposureDiffers(8.0, 0.0125, 100.0, correction));
		QVERIFY(colorCorrectionExposureDiffers(8.0, 0.01, 98.0, correction));
	}


	void TestColorCorrectionMessages::unknownExposureIsNotCompared()
	{
		// 0 means unknown, on either side
		const ColorCorrection correction = makeCorrection();
		QVERIFY(!colorCorrectionExposureDiffers(0.0, 0.0, 0.0, correction));
		ColorCorrection unknown = makeCorrection();
		unknown.sourceAperture = 0;
		unknown.sourceShutterSpeed = 0;
		unknown.sourceIso = 0;
		QVERIFY(!colorCorrectionExposureDiffers(11.0, 1.0, 800.0, unknown));
		QVERIFY(colorCorrectionExposureDiffers(0.0, 0.0, 800.0, correction));
	}


	void TestColorCorrectionMessages::cleanChartHasNoMessages()
	{
		const ColorCorrection correction = makeCorrection();
		QCOMPARE(colorCorrectionMessages(correction, true, 8.0, 0.01, 100.0), QStringList());
	}


	void TestColorCorrectionMessages::excludedPatchesAreListed()
	{
		ColorCorrection correction = makeCorrection();
		correction.report.excluded = QStringList() << "A1" << "D1";
		QCOMPARE(
			colorCorrectionMessages(correction, true, 8.0, 0.01, 100.0),
			QStringList() << "2 patches excluded: A1, D1"
		);
	}


	void TestColorCorrectionMessages::lightingSpreadAboveLimitIsReported()
	{
		ColorCorrection correction = makeCorrection();
		correction.report.lightingSpreadWhite = 0.05;
		correction.report.lightingSpreadGrey = 0.04;
		QCOMPARE(colorCorrectionMessages(correction, true, 8.0, 0.01, 100.0), QStringList());

		correction.report.lightingSpreadWhite = 0.071;
		QCOMPARE(
			colorCorrectionMessages(correction, true, 8.0, 0.01, 100.0),
			QStringList() << "Lighting spread 7 % on white border patches"
		);

		correction.report.lightingSpreadWhite = 0.01;
		correction.report.lightingSpreadGrey = 0.12;
		QCOMPARE(
			colorCorrectionMessages(correction, true, 8.0, 0.01, 100.0),
			QStringList() << "Lighting spread 12 % on grey border patches"
		);
	}


	void TestColorCorrectionMessages::savedCorrectionNamesSourceAndDate()
	{
		const ColorCorrection correction = makeCorrection();
		QCOMPARE(
			colorCorrectionMessages(correction, false, 8.0, 0.01, 100.0),
			QStringList() << "Using saved correction from DSC_0001.NEF, 2026-12-10"
		);
	}


	void TestColorCorrectionMessages::uncorrectedMessageDependsOnRejectedChart()
	{
		QCOMPARE(
			colorCorrectionUncorrectedMessage(false),
			QString("No chart found and no saved correction — image shown uncorrected")
		);
		QCOMPARE(
			colorCorrectionUncorrectedMessage(true),
			QString("No saved correction — image shown uncorrected")
		);
	}


	void TestColorCorrectionMessages::messagesComeInOrder()
	{
		ColorCorrection correction = makeCorrection();
		correction.report.excluded = QStringList() << "B2";
		correction.report.lightingSpreadWhite = 0.08;
		correction.report.lightingSpreadGrey = 0.06;
		QCOMPARE(
			colorCorrectionMessages(correction, false, 5.6, 0.01, 100.0),
			QStringList()
				<< "1 patches excluded: B2"
				<< "Lighting spread 8 % on white border patches"
				<< "Lighting spread 6 % on grey border patches"
				<< "Exposure differs from the chart capture"
				<< "Using saved correction from DSC_0001.NEF, 2026-12-10"
		);
	}
}

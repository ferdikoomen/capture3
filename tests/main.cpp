#include <QApplication>
#include <QtTest>

#include "TestColorChart.h"
#include "TestColorCorrectionApply.h"
#include "TestColorCorrectionComponent.h"
#include "TestColorCorrectionFile.h"
#include "TestColorCorrectionMessages.h"
#include "TestColorCorrectionReport.h"
#include "TestColorCorrectionSolver.h"
#include "TestEndToEnd.h"
#include "TestRawAndDetection.h"


int main(int argc, char *argv[])
{
	QApplication app(argc, argv);

	int status = 0;
	{
		Capture3::TestColorChart test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestRawAndDetection test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestColorCorrectionSolver test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestColorCorrectionApply test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestColorCorrectionReport test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestColorCorrectionFile test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestColorCorrectionComponent test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestColorCorrectionMessages test;
		status |= QTest::qExec(&test, argc, argv);
	}
	{
		Capture3::TestEndToEnd test;
		status |= QTest::qExec(&test, argc, argv);
	}
	return status;
}

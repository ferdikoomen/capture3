#include <QApplication>
#include <QtTest>

#include "TestColorChart.h"


int main(int argc, char *argv[])
{
	QApplication app(argc, argv);

	int status = 0;
	{
		Capture3::TestColorChart test;
		status |= QTest::qExec(&test, argc, argv);
	}
	return status;
}

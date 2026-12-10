#ifndef CAPTURE3_TEST_COLOR_CHART_H
#define CAPTURE3_TEST_COLOR_CHART_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestColorChart final : public QObject
	{
		Q_OBJECT

		private slots:

			void fitPatches();

			void fitAndBorderAreDisjointAndComplete();
	};
}

#endif // CAPTURE3_TEST_COLOR_CHART_H

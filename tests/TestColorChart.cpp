#include "TestColorChart.h"

#include <algorithm>

#include "../src/engine/objects/colorChart/ColorChart.h"


namespace Capture3
{

	void TestColorChart::fitPatches()
	{
		ColorChart chart;
		QCOMPARE(chart.getPatchesFit().size(), size_t(96));
		QCOMPARE(chart.getPatchesFitNeutral().size(), size_t(14));
		QCOMPARE(chart.getPatchesRamp().size(), size_t(12));
		QCOMPARE(chart.getPatchesBorder().size(), size_t(44));
		QCOMPARE(chart.getPatchesFit()[0], &chart.B02);
		QVERIFY(std::find(chart.getPatchesFit().begin(), chart.getPatchesFit().end(), &chart.A01) == chart.getPatchesFit().end());
	}


	void TestColorChart::fitAndBorderAreDisjointAndComplete()
	{
		ColorChart chart;
		QCOMPARE(chart.getPatches().size(), size_t(140));
		for (ColorChartPatch *patch : chart.getPatches()) {
			const auto &fit = chart.getPatchesFit();
			const auto &border = chart.getPatchesBorder();
			const long inFit = std::count(fit.begin(), fit.end(), patch);
			const long inBorder = std::count(border.begin(), border.end(), patch);
			QCOMPARE(inFit + inBorder, 1L);
		}
	}
}

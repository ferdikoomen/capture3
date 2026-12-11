#include "ProfileResultPanel.h"


namespace Capture3
{

	ProfileResultPanel::ProfileResultPanel() :
		PanelComponent(),
		tabs(),
		colorCorrection(),
		colorProfileGraph(),
		colorProfileMatrix()
	{
		// Add items
		tabs.addTab(&colorCorrection);
		tabs.addTab(&colorProfileMatrix);
		tabs.addTab(&colorProfileGraph);
		addTabs(&tabs);
	}


	ProfileResultPanel::~ProfileResultPanel()
	{
		//
	}


	ColorCorrectionComponent &ProfileResultPanel::getColorCorrection()
	{
		return colorCorrection;
	}


	ColorProfileGraphComponent &ProfileResultPanel::getColorProfileGraph()
	{
		return colorProfileGraph;
	}


	ColorProfileMatrixComponent &ProfileResultPanel::getColorProfileMatrix()
	{
		return colorProfileMatrix;
	}
}
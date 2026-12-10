#include "ThumbnailsPanel.h"


namespace Capture3
{

	ThumbnailsPanel::ThumbnailsPanel() :
		PanelComponent(),
		tabs(),
		thumbnails()
	{
		// Add items
		tabs.addTab(&thumbnails);
		addTabs(&tabs);
	}


	ThumbnailsPanel::~ThumbnailsPanel()
	{
		//
	}


	ThumbnailsComponent &ThumbnailsPanel::getThumbnails()
	{
		return thumbnails;
	}
}
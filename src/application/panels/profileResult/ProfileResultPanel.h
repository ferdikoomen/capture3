#ifndef CAPTURE3_PROFILE_RESULT_PANEL_H
#define CAPTURE3_PROFILE_RESULT_PANEL_H


#include "../../components/panel/PanelComponent.h"
#include "../../components/panelTabs/PanelTabsComponent.h"
#include "../../components/colorCorrection/ColorCorrectionComponent.h"
#include "../../components/colorProfileGraph/ColorProfileGraphComponent.h"
#include "../../components/colorProfileMatrix/ColorProfileMatrixComponent.h"


namespace Capture3
{
	class ProfileResultPanel final : public PanelComponent
	{
		Q_OBJECT

		public:
			ProfileResultPanel();

			virtual ~ProfileResultPanel();

			ColorCorrectionComponent &getColorCorrection();

			ColorProfileGraphComponent &getColorProfileGraph();

			ColorProfileMatrixComponent &getColorProfileMatrix();

		private:
			PanelTabsComponent tabs;
			ColorCorrectionComponent colorCorrection;
			ColorProfileGraphComponent colorProfileGraph;
			ColorProfileMatrixComponent colorProfileMatrix;

	};
}


#endif // CAPTURE3_PROFILE_RESULT_PANEL_H

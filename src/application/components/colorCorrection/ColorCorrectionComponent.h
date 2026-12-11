#ifndef CAPTURE3_COLOR_CORRECTION_COMPONENT_H
#define CAPTURE3_COLOR_CORRECTION_COMPONENT_H


#include <QtWidgets/QCheckBox>
#include <QtWidgets/QLabel>
#include <QtCore/QStringList>


#include "../panelTab/PanelTabComponent.h"
#include "../panelGroup/PanelGroupComponent.h"
#include "../table/TableComponent.h"
#include "../../../engine/objects/colorCorrection/ColorCorrection.h"


namespace Capture3
{
	class ColorCorrectionComponent final : public PanelTabComponent
	{
		Q_OBJECT

		public:
			ColorCorrectionComponent();

			virtual ~ColorCorrectionComponent();

			// Shows gains, exposure, matrix, report and source line, and enables the switches
			// (their checked state is kept, so the user's choice survives a new correction)
			void show(const ColorCorrection &correction);

			// "No correction" state, switches disabled (their checked state is kept)
			void reset();

			// Warnings and status lines, replaces the previous ones
			void setMessages(const QStringList &messages);

			bool useMatrix() const;

			// False whenever useMatrix() is false
			bool useToneCurve() const;

		signals:

			void onStagesChanged();

		private slots:

			void onMatrixToggled();

			void onToneCurveToggled();

		private:
			void updateSwitches(const bool enabled);

			PanelGroupComponent groupStages;
			PanelGroupComponent groupBalance;
			PanelGroupComponent groupMatrix;
			PanelGroupComponent groupReport;
			PanelGroupComponent groupMessages;
			QCheckBox checkboxMatrix;
			QCheckBox checkboxToneCurve;
			QLabel labelExposureTitle;
			QLabel labelExposure;
			QLabel labelGainRTitle;
			QLabel labelGainR;
			QLabel labelGainGTitle;
			QLabel labelGainG;
			QLabel labelGainBTitle;
			QLabel labelGainB;
			TableComponent tableMatrix;
			TableComponent tableReport;
			QLabel labelSource;
			QLabel labelMessages;
	};
}


#endif // CAPTURE3_COLOR_CORRECTION_COMPONENT_H

#ifndef CAPTURE3_WELCOME_MODULE_H
#define CAPTURE3_WELCOME_MODULE_H


#include <memory>
#include <opencv2/core.hpp>
#include <QtWidgets/QPushButton>


#include "../../panels/camera/CameraPanel.h"
#include "../../panels/thumbnails/ThumbnailsPanel.h"
#include "../../panels/image/ImagePanel.h"
#include "../../panels/imageData/ImageDataPanel.h"
#include "../../panels/dynamicRange/DynamicRangePanel.h"
#include "../../panels/profileCurves/ProfileCurvesPanel.h"
#include "../../panels/profileResult/ProfileResultPanel.h"
#include "../../panels/patches/PatchesPanel.h"
#include "../../components/module/ModuleComponent.h"
#include "../../components/thumbnails/ThumbnailsComponent.h"
#include "../../components/progressBar/ProgressBarComponent.h"
#include "../../components/progressDialog/ProgressDialogComponent.h"
#include "../../../engine/Engine.h"
#include "../../../engine/objects/colorChart/ColorChart.h"
#include "../../../engine/objects/colorCorrection/ColorCorrection.h"
#include "../../../engine/objects/colorProfile/ColorProfile.h"
#include "../../../engine/objects/image/Image.h"
#include "../../../engine/objects/project/Project.h"
#include "../../../engine/objects/whiteBalance/WhiteBalance.h"
#include "../../../engine/objects/whiteLevel/WhiteLevel.h"
#include "../../../utils/ColorChartDetectionUtils.h"
#include "../../../utils/ColorChartPreviewUtils.h"
#include "../../../utils/ImageExportUtils.h"
#include "../../../utils/ImageImportUtils.h"


namespace Capture3
{
	class WelcomeModule final : public ModuleComponent
	{
		Q_OBJECT

		public:
			WelcomeModule(Engine &engine);

			virtual ~WelcomeModule();

		public slots:

			void showImage(const Image *image);

			void removeImage(const Image *image);

			void exportImage(const Image *image);

			void capture();

			void open();

			void applyStages();

		private:
			// Detects the chart, solves or reuses the correction, applies it and shows the results.
			// Takes ownership of the image (nullptr: the raw file could not be read).
			void process(Image *image);

			// Builds the corrected chart from the detected one with the current stage switches, and
			// shows it against the reference in the patches, curves and graph panels
			void showCorrectedChart(const ColorChart *reference, const ColorChart *detected);

			Engine &engine;

			// The active correction (solved from the last accepted chart, or loaded at start-up)
			std::unique_ptr<ColorCorrection> colorCorrection;

			// Results of the last accepted chart. Note that the color profile and white balance
			// contain references to the color charts, so the charts should be declared first.
			// Corrected: all stages as switched; balanced: white balance only (for the matrix tab).
			std::unique_ptr<ColorChart> colorChartReference;
			std::unique_ptr<ColorChart> colorChartDetected;
			std::unique_ptr<ColorChart> colorChartCorrected;
			std::unique_ptr<ColorChart> colorChartBalanced;
			std::unique_ptr<ColorProfile> colorProfile;
			std::unique_ptr<WhiteBalance> whiteBalance;

			// Linear camera RGB of the most recent image, to re-apply the stages to it. The image
			// is owned by the project; currentImage is reset when it is removed.
			cv::Mat cameraRGB;
			Image *currentImage;
			bool currentImageHasChart;

			// The image in the viewer (nullptr after a remove)
			const Image *shownImage;

			CameraPanel cameraPanel;
			ThumbnailsPanel thumbnailsPanel;
			ImagePanel imagePanel;
			ImageDataPanel imageDataPanel;
			DynamicRangePanel dynamicRangePanel;
			ProfileCurvesPanel profileCurvesPanel;
			ProfileResultPanel profileResultPanel;
			PatchesPanel patchesPanel;
	};
}


#endif // CAPTURE3_WELCOME_MODULE_H

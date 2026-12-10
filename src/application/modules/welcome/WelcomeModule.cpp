#include "WelcomeModule.h"


namespace Capture3
{

	WelcomeModule::WelcomeModule(Engine &engine) :
		ModuleComponent("Welcome"),
		engine(engine),
		cameraPanel(engine.getCamera()),
		thumbnailsPanel(),
		imagePanel(),
		imageDataPanel(),
		dynamicRangePanel(),
		profileCurvesPanel(),
		profileResultPanel(),
		patchesPanel()
	{
		// Add items
		addWidget(&cameraPanel);
		addWidget(&thumbnailsPanel);
		addWidget(&imagePanel);
		addWidget(&imageDataPanel);
		// addWidget(&dynamicRangePanel);
		// addWidget(&profileResultPanel);
		addWidget(&profileCurvesPanel);
		addWidget(&patchesPanel);

		QObject::connect(&thumbnailsPanel.getThumbnails(), &ThumbnailsComponent::onSelectClicked, this, &WelcomeModule::showImage);
		QObject::connect(&thumbnailsPanel.getThumbnails(), &ThumbnailsComponent::onRemoveClicked, this, &WelcomeModule::removeImage);
		QObject::connect(&thumbnailsPanel.getThumbnails(), &ThumbnailsComponent::onExportClicked, this, &WelcomeModule::exportImage);
		QObject::connect(&cameraPanel.getCameraControl().getButton(), &QPushButton::clicked, this, &WelcomeModule::capture);
	}


	WelcomeModule::~WelcomeModule()
	{
		QObject::disconnect(&thumbnailsPanel.getThumbnails(), nullptr, this, nullptr);
		QObject::disconnect(&cameraPanel.getCameraControl().getButton(), nullptr, this, nullptr);
	}


	void WelcomeModule::showImage(const Image *image)
	{
		thumbnailsPanel.getThumbnails().select(image);
		imagePanel.getImageViewer().show(image);
		imageDataPanel.getImageHistogram().show(image);
		imageDataPanel.getImageGraph().show(image);
		imageDataPanel.getImageWaveform().show(image);
	}


	void WelcomeModule::removeImage(const Image *image)
	{
		// Remove image from interface
		thumbnailsPanel.getThumbnails().remove(image);
		imagePanel.getImageViewer().reset();
		imageDataPanel.getImageHistogram().reset();
		imageDataPanel.getImageGraph().reset();
		imageDataPanel.getImageWaveform().reset();

		// Remove image from project, note that this deletes the
		// image, so we cannot use the pointer after this call.
		engine.getProject().remove(image);
	}


	void WelcomeModule::exportImage(const Image *image)
	{
		exportImageDialog(image->getRGB().getMat());
	}


	void WelcomeModule::capture()
	{
		// Capture / load background image
		Image *image = engine.getCamera().capture(
			cameraPanel.getCameraControl().getIndexAperture(),
			cameraPanel.getCameraControl().getIndexShutterSpeed(),
			cameraPanel.getCameraControl().getIndexIso(),
			cameraPanel.getCameraControl().getIndexShots(),
			cameraPanel.getCameraControl().getIndexRange(),
			cameraPanel.getCameraControl().getIndexStep(),
			cameraPanel.getCameraControl().getIndexMergeShots(),
			cameraPanel.getCameraControl().getIndexMergeRange(),
			cameraPanel.getCameraControl().getFocusNear(),
			cameraPanel.getCameraControl().getFocusFar()
		);
		if (image == nullptr) {
			return;
		}
		image->convertRGB();

		// Detect color chart, when there is none we just show the image
		std::unique_ptr<ColorChart> chartDetected(detectColorChart(image));
		if (chartDetected == nullptr) {
			image->gammaCorrection();
			engine.getProject().add(image);
			thumbnailsPanel.getThumbnails().add(image);
			showImage(image);
			return;
		}

		// Create color profile
		auto chartReference = std::make_unique<ColorChart>();
		auto profile = std::make_unique<ColorProfile>(chartReference.get(), chartDetected.get());
		auto balance = std::make_unique<WhiteBalance>(chartReference.get(), chartDetected.get());

		// Display the color chart image with gamma correction
		image->gammaCorrection();

		// Generate previews of the color charts
		Image *previewReference = generatePreview(chartReference.get());
		Image *previewDetected = generatePreview(chartDetected.get());

		// Store images in project, the project is now the owner of these
		// images and will delete them when they are removed (or on exit).
		engine.getProject().add(image);
		engine.getProject().add(previewReference);
		engine.getProject().add(previewDetected);

		// Show!
		thumbnailsPanel.getThumbnails().add(image);
		thumbnailsPanel.getThumbnails().add(previewReference);
		thumbnailsPanel.getThumbnails().add(previewDetected);
		patchesPanel.getColorChart().show(profile.get());
		profileCurvesPanel.getColorProfileCurves().show(profile.get());
		profileCurvesPanel.getWhiteBalanceCurves().show(balance.get());
		profileResultPanel.getColorProfileGraph().show(chartReference.get(), chartDetected.get());
		profileResultPanel.getColorProfileMatrix().show(chartReference.get(), chartDetected.get());
		showImage(image);

		// Replace (and delete) the results of the previous capture. At this point all components show
		// the new results. The color charts are replaced last, since the other objects reference them.
		whiteBalance = std::move(balance);
		colorProfile = std::move(profile);
		colorChartDetected = std::move(chartDetected);
		colorChartReference = std::move(chartReference);
	}

}

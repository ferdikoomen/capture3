#include "WelcomeModule.h"


#include <QtCore/QDateTime>
#include <QtCore/QStringList>
#include <QtWidgets/QFileDialog>


#include "../../../utils/ColorCorrectionMessageUtils.h"
#include "../../../utils/ColorCorrectionSolverUtils.h"


namespace Capture3
{

	WelcomeModule::WelcomeModule(Engine &engine) :
		ModuleComponent("Welcome"),
		engine(engine),
		cameraRGB(),
		currentImage(nullptr),
		currentImageHasChart(false),
		shownImage(nullptr),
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
		addWidget(&profileResultPanel);
		addWidget(&profileCurvesPanel);
		addWidget(&patchesPanel);

		// Load the saved correction, a file that cannot be read is ignored (never applied)
		auto saved = std::make_unique<ColorCorrection>();
		QString error;
		if (saved->load(ColorCorrection::defaultFilePath(), error)) {
			colorCorrection = std::move(saved);
			profileResultPanel.getColorCorrection().show(*colorCorrection);
		} else if (!error.isEmpty()) {
			profileResultPanel.getColorCorrection().setMessages(QStringList() << "Saved correction ignored: " + error);
		}

		QObject::connect(&thumbnailsPanel.getThumbnails(), &ThumbnailsComponent::onSelectClicked, this, &WelcomeModule::showImage);
		QObject::connect(&thumbnailsPanel.getThumbnails(), &ThumbnailsComponent::onRemoveClicked, this, &WelcomeModule::removeImage);
		QObject::connect(&thumbnailsPanel.getThumbnails(), &ThumbnailsComponent::onExportClicked, this, &WelcomeModule::exportImage);
		QObject::connect(&cameraPanel.getCameraControl().getButton(), &QPushButton::clicked, this, &WelcomeModule::capture);
		QObject::connect(&cameraPanel.getCameraControl().getButtonOpen(), &QPushButton::clicked, this, &WelcomeModule::open);
		QObject::connect(&profileResultPanel.getColorCorrection(), &ColorCorrectionComponent::onStagesChanged, this, &WelcomeModule::applyStages);
	}


	WelcomeModule::~WelcomeModule()
	{
		QObject::disconnect(&thumbnailsPanel.getThumbnails(), nullptr, this, nullptr);
		QObject::disconnect(&cameraPanel.getCameraControl().getButton(), nullptr, this, nullptr);
		QObject::disconnect(&cameraPanel.getCameraControl().getButtonOpen(), nullptr, this, nullptr);
		QObject::disconnect(&profileResultPanel.getColorCorrection(), nullptr, this, nullptr);
	}


	void WelcomeModule::showImage(const Image *image)
	{
		shownImage = image;
		thumbnailsPanel.getThumbnails().select(image);
		imagePanel.getImageViewer().show(image);
		imageDataPanel.getImageHistogram().show(image);
		imageDataPanel.getImageGraph().show(image);
		imageDataPanel.getImageWaveform().show(image);
	}


	void WelcomeModule::removeImage(const Image *image)
	{
		// The stages can no longer be re-applied to a removed image
		if (image == currentImage) {
			currentImage = nullptr;
			currentImageHasChart = false;
			cameraRGB.release();
		}

		// Remove image from interface
		shownImage = nullptr;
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
		process(engine.getCamera().capture(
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
		));
	}


	void WelcomeModule::open()
	{
		// Pick one raw file and process it as a single shot (no camera needed)
		const QString filePath = QFileDialog::getOpenFileName(this, "Open raw file", QString(), "Raw files (*.nef *.NEF)");
		if (filePath.isEmpty()) {
			return;
		}
		process(engine.getCamera().open(filePath));
	}


	void WelcomeModule::process(Image *image)
	{
		ColorCorrectionComponent &result = profileResultPanel.getColorCorrection();
		if (image == nullptr) {
			result.setMessages(QStringList() << "Could not read the raw file");
			return;
		}

		// Keep the linear camera RGB, so the stages can be re-applied when a switch changes
		cameraRGB = image->getRGB().getMat().clone();
		currentImage = image;
		currentImageHasChart = false;

		// Detect color chart
		QStringList messages;
		bool chartRejected = false;
		image->convertRGB();
		std::unique_ptr<ColorChart> chartDetected(detectColorChart(image));
		std::unique_ptr<ColorChart> chartReference;

		// Solve a correction from the chart, an accepted one becomes the active correction and is saved
		if (chartDetected != nullptr) {
			chartReference = std::make_unique<ColorChart>();
			const ColorCorrectionResult solved = solveColorCorrection(*chartReference, *chartDetected);
			if (solved.accepted) {
				auto correction = std::make_unique<ColorCorrection>(solved.correction);
				correction->sourceFileName = image->getMeta().fileName;
				correction->created = QDateTime::currentDateTime().toString(Qt::ISODate);
				correction->sourceAperture = image->getMeta().exifAperture;
				correction->sourceShutterSpeed = image->getMeta().exifShutterSpeed;
				correction->sourceIso = image->getMeta().exifIso;
				if (!correction->save(ColorCorrection::defaultFilePath())) {
					messages << "Could not save the correction to " + ColorCorrection::defaultFilePath();
				}
				colorCorrection = std::move(correction);
				currentImageHasChart = true;
			} else {
				messages << "A chart-like shape was found and rejected: " + solved.message;
				chartRejected = true;
				chartDetected.reset();
				chartReference.reset();
			}
		}

		// Apply the active correction with the current switches, or show the image uncorrected
		if (colorCorrection == nullptr) {
			messages << colorCorrectionUncorrectedMessage(chartRejected);
			image->gammaCorrection();
			result.reset();
		} else {
			result.show(*colorCorrection);
			colorCorrection->apply(cameraRGB, *image, result.useMatrix(), result.useToneCurve());
			messages << colorCorrectionMessages(
				*colorCorrection,
				currentImageHasChart,
				image->getMeta().exifAperture,
				image->getMeta().exifShutterSpeed,
				image->getMeta().exifIso
			);
		}
		result.setMessages(messages);

		// Store images in project, the project is now the owner of these
		// images and will delete them when they are removed (or on exit).
		engine.getProject().add(image);
		thumbnailsPanel.getThumbnails().add(image);

		// Without an accepted chart in this image the chart panels keep their previous content
		if (!currentImageHasChart) {
			showImage(image);
			return;
		}

		// Show the corrected chart against the reference, and the white balanced chart with the
		// solved matrix in the matrix tab (the sliders can be moved, that does not change the correction)
		std::unique_ptr<ColorChart> chartBalanced(colorCorrection->createChart(*chartDetected, false, false));
		double matrixRGB[9];
		colorCorrection->getMatrixRGB(matrixRGB);
		showCorrectedChart(chartReference.get(), chartDetected.get());
		profileResultPanel.getColorProfileMatrix().show(chartReference.get(), chartBalanced.get());
		profileResultPanel.getColorProfileMatrix().setMatrix(matrixRGB);

		// Generate previews of the color charts
		Image *previewReference = generatePreview(chartReference.get());
		Image *previewCorrected = generatePreview(colorChartCorrected.get());
		engine.getProject().add(previewReference);
		engine.getProject().add(previewCorrected);
		thumbnailsPanel.getThumbnails().add(previewReference);
		thumbnailsPanel.getThumbnails().add(previewCorrected);
		showImage(image);

		// Replace (and delete) the charts of the previous capture. At this point all components show
		// the new results, and the objects that referenced the old charts were replaced in showCorrectedChart.
		colorChartBalanced = std::move(chartBalanced);
		colorChartDetected = std::move(chartDetected);
		colorChartReference = std::move(chartReference);
	}


	void WelcomeModule::applyStages()
	{
		if (colorCorrection == nullptr) {
			return;
		}

		// Re-render the chart panels from the last accepted chart (the one the active correction
		// was solved from), also when the current image has no chart
		if (colorChartDetected != nullptr) {
			showCorrectedChart(colorChartReference.get(), colorChartDetected.get());
		}

		// Re-apply to the kept camera RGB, nothing is solved again. The viewer only follows
		// when it shows the current image, not when another thumbnail is selected.
		if (currentImage != nullptr) {
			ColorCorrectionComponent &result = profileResultPanel.getColorCorrection();
			colorCorrection->apply(cameraRGB, *currentImage, result.useMatrix(), result.useToneCurve());
			if (shownImage == currentImage) {
				showImage(currentImage);
			}
		}
	}


	void WelcomeModule::showCorrectedChart(const ColorChart *reference, const ColorChart *detected)
	{
		ColorCorrectionComponent &result = profileResultPanel.getColorCorrection();
		std::unique_ptr<ColorChart> chartCorrected(colorCorrection->createChart(*detected, result.useMatrix(), result.useToneCurve()));
		auto profile = std::make_unique<ColorProfile>(reference, chartCorrected.get());
		auto balance = std::make_unique<WhiteBalance>(reference, chartCorrected.get());

		// Show!
		patchesPanel.getColorChart().show(profile.get());
		profileCurvesPanel.getColorProfileCurves().show(profile.get());
		profileCurvesPanel.getWhiteBalanceCurves().show(balance.get());
		profileResultPanel.getColorProfileGraph().show(reference, chartCorrected.get());

		// Replace (and delete) the previous results. The corrected chart is replaced last,
		// since the color profile and white balance reference it.
		whiteBalance = std::move(balance);
		colorProfile = std::move(profile);
		colorChartCorrected = std::move(chartCorrected);
	}

}

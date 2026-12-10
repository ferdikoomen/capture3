#include "RenderComponent.h"


namespace Capture3
{

	RenderComponent::RenderComponent(
		const unsigned int width,
		const unsigned int height
	) :
		QRhiWidget(),

		// Render resources
		renderInterface(nullptr),
		renderSampleCount(0),

		// Matrix
		cameraMatrix(),
		worldMatrix(),
		projectionMatrix(),

		// Data
		dataPositions(),
		dataColors(),
		dataCount(0),
		dataCountPoints(0),
		dataCountLines(0),
		dataCountTriangles(0),
		dataOffsetPoints(0),
		dataOffsetLines(0),
		dataOffsetTriangles(0),
		background(40.0f / 255.0f),

		// Camera properties
		cameraAlpha(150),
		cameraBeta(225),
		cameraRadius(2.5),
		cameraX(1.3),
		cameraY(1.3),
		cameraZ(1.3),
		mouseLeftDown(false),
		mouseRightDown(false),
		mousePosX(0),
		mousePosY(0),

		// Point and line size
		pointSize(2.0f),
		lineSize(2.0f),

		// View properties
		ratio((double) width / (double) height),

		// Initialized
		invalidated(false)
	{
		// Setup for aspect ratio scaling
		setFocusPolicy(Qt::NoFocus);
		QSizePolicy sizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		sizePolicy.setHeightForWidth(true);
		setSizePolicy(sizePolicy);
		setMinimumSize(1, 1);

		// Use multisampling for smooth lines and points
		setSampleCount(4);

		// Set projection matrix
		projectionMatrix.setToIdentity();
		projectionMatrix.perspective(45.0f, (float) ratio, 0.01f, 100.0f);
		cameraMatrix.setToIdentity();
		cameraMatrix.translate(0, 0, 0);
		updateCamera();
	}


	RenderComponent::~RenderComponent()
	{
		//
	}


	int RenderComponent::heightForWidth(int width) const
	{
		return (int) std::round(width / ratio);
	}


	QSize RenderComponent::sizeHint() const
	{
		int w = width();
		return {w, heightForWidth(w)};
	}


	void RenderComponent::setData(
		const std::vector<float> &positions,
		const std::vector<float> &colors,
		const unsigned int countPoints,
		const unsigned int countLines,
		const unsigned int countTriangles,
		const unsigned int offsetPoints,
		const unsigned int offsetLines,
		const unsigned int offsetTriangles
	)
	{
		// Store counts
		dataCountPoints = countPoints;
		dataCountLines = countLines;
		dataCountTriangles = countTriangles;
		dataOffsetPoints = offsetPoints;
		dataOffsetLines = offsetLines;
		dataOffsetTriangles = offsetTriangles;
		dataCount = countPoints + countLines + countTriangles;

		// Copy positions and colors (3 values for each vertex), we upload this data to the graphics
		// card when the next frame is rendered and at that time the input could be changed or removed.
		const size_t dataSize = std::min((size_t) dataCount * 3, std::min(positions.size(), colors.size()));
		dataCount = (unsigned int) (dataSize / 3);
		dataPositions.assign(positions.begin(), positions.begin() + dataSize);
		dataColors.assign(colors.begin(), colors.begin() + dataSize);
		invalidated = true;

		if (isEnabled() && isVisible()) {
			update();
		}
	}


	void RenderComponent::setPointSize(const float value)
	{
		pointSize = value;
	}


	void RenderComponent::setLineSize(const float value)
	{
		lineSize = value;
	}


	void RenderComponent::reset()
	{
		dataPositions.clear();
		dataColors.clear();
		dataCount = 0;
		dataCountPoints = 0;
		dataCountLines = 0;
		dataCountTriangles = 0;
		dataOffsetPoints = 0;
		dataOffsetLines = 0;
		dataOffsetTriangles = 0;
		invalidated = true;

		if (isEnabled() && isVisible()) {
			update();
		}
	}


	QByteArray RenderComponent::readBytes(const QString &path)
	{
		QFile file(path);
		if (file.open(QFile::ReadOnly)) {
			return file.readAll();
		}
		return QByteArray();
	}


	void RenderComponent::initialize(QRhiCommandBuffer *commandBuffer)
	{
		Q_UNUSED(commandBuffer);

		// This method is called when the widget is shown, resized or moved to another window.
		// We only need to (re)create the resources when the render interface or the number
		// of samples has changed, since the pipelines depend on these.
		if (renderInterface != rhi()) {
			releaseResources();
			renderInterface = rhi();
		}
		if (renderSampleCount != renderTarget()->sampleCount()) {
			renderSampleCount = renderTarget()->sampleCount();
			pipelinePoints.reset();
			pipelineLines.reset();
			pipelineTriangles.reset();
		}
		if (pipelinePoints != nullptr) {
			return;
		}

		// Load shaders, these are compiled when we build the application (see CMakeLists.txt)
		const QShader shaderPoints = QShader::fromSerialized(readBytes(FILE_SHADER_POINTS));
		const QShader shaderVertex = QShader::fromSerialized(readBytes(FILE_SHADER_VERTEX));
		const QShader shaderFragment = QShader::fromSerialized(readBytes(FILE_SHADER_FRAGMENT));

		// Create uniform buffer (matrix + point size, see shaders)
		if (bufferUniforms == nullptr) {
			bufferUniforms.reset(renderInterface->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, UNIFORM_SIZE));
			bufferUniforms->create();
		}

		// Link uniform buffer to the vertex shader
		if (bindings == nullptr) {
			bindings.reset(renderInterface->newShaderResourceBindings());
			bindings->setBindings({
				QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage, bufferUniforms.get())
			});
			bindings->create();
		}

		// Create a pipeline for each type of primitive
		pipelinePoints.reset(createPipeline(QRhiGraphicsPipeline::Points, shaderPoints, shaderFragment));
		pipelineLines.reset(createPipeline(QRhiGraphicsPipeline::Lines, shaderVertex, shaderFragment));
		pipelineTriangles.reset(createPipeline(QRhiGraphicsPipeline::Triangles, shaderVertex, shaderFragment));
	}


	QRhiGraphicsPipeline *RenderComponent::createPipeline(
		const QRhiGraphicsPipeline::Topology topology,
		const QShader &vertexShader,
		const QShader &fragmentShader
	)
	{
		// We have two buffers (positions and colors) with 3 values for each vertex
		QRhiVertexInputLayout inputLayout;
		inputLayout.setBindings({
			{3 * sizeof(float)},
			{3 * sizeof(float)}
		});
		inputLayout.setAttributes({
			{0, 0, QRhiVertexInputAttribute::Float3, 0},
			{1, 1, QRhiVertexInputAttribute::Float3, 0}
		});

		QRhiGraphicsPipeline *pipeline = renderInterface->newGraphicsPipeline();
		pipeline->setTopology(topology);
		pipeline->setSampleCount(renderSampleCount);
		pipeline->setDepthTest(true);
		pipeline->setDepthWrite(true);
		pipeline->setLineWidth(lineSize); // Note: Not always supported!
		pipeline->setShaderStages({
			{QRhiShaderStage::Vertex, vertexShader},
			{QRhiShaderStage::Fragment, fragmentShader}
		});
		pipeline->setVertexInputLayout(inputLayout);
		pipeline->setShaderResourceBindings(bindings.get());
		pipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
		pipeline->create();
		return pipeline;
	}


	void RenderComponent::releaseResources()
	{
		// Release everything that is created with the render interface
		pipelinePoints.reset();
		pipelineLines.reset();
		pipelineTriangles.reset();
		bindings.reset();
		bufferUniforms.reset();
		bufferPositions.reset();
		bufferColors.reset();
		invalidated = true;
	}


	void RenderComponent::render(QRhiCommandBuffer *commandBuffer)
	{
		if (pipelinePoints == nullptr) {
			return;
		}

		QRhiResourceUpdateBatch *updates = renderInterface->nextResourceUpdateBatch();

		// Check if we need to upload new data
		if (invalidated) {
			invalidated = false;

			const auto dataSize = (quint32) (dataCount * 3 * sizeof(float));
			if (dataSize > 0) {

				// Create new buffers when the size has changed
				if (bufferPositions == nullptr || bufferPositions->size() != dataSize) {
					bufferPositions.reset(renderInterface->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, dataSize));
					bufferColors.reset(renderInterface->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, dataSize));
					bufferPositions->create();
					bufferColors->create();
				}
				updates->uploadStaticBuffer(bufferPositions.get(), dataPositions.data());
				updates->uploadStaticBuffer(bufferColors.get(), dataColors.data());
			}
		}

		// Update matrix and point size, the correction matrix takes care
		// of the differences in coordinate systems between graphics APIs.
		const QMatrix4x4 corrected = renderInterface->clipSpaceCorrMatrix() * matrix;
		const auto size = (float) (pointSize * devicePixelRatio());
		updates->updateDynamicBuffer(bufferUniforms.get(), 0, 16 * sizeof(float), corrected.constData());
		updates->updateDynamicBuffer(bufferUniforms.get(), 16 * sizeof(float), sizeof(float), &size);

		// Clear the widget and start drawing
		const QColor clearColor = QColor::fromRgbF(background, background, background, 1.0f);
		const QSize outputSize = renderTarget()->pixelSize();
		commandBuffer->beginPass(renderTarget(), clearColor, {1.0f, 0}, updates);

		// Only draw when we have items
		if (dataCount > 0 && bufferPositions != nullptr && bufferColors != nullptr) {

			const QRhiCommandBuffer::VertexInput buffers[] = {
				{bufferPositions.get(), 0},
				{bufferColors.get(), 0}
			};

			// Draw points
			if (dataCountPoints > 0 && dataOffsetPoints + dataCountPoints <= dataCount) {
				commandBuffer->setGraphicsPipeline(pipelinePoints.get());
				commandBuffer->setViewport(QRhiViewport(0, 0, (float) outputSize.width(), (float) outputSize.height()));
				commandBuffer->setShaderResources();
				commandBuffer->setVertexInput(0, 2, buffers);
				commandBuffer->draw(dataCountPoints, 1, dataOffsetPoints);
			}

			// Draw lines
			if (dataCountLines > 0 && dataOffsetLines + dataCountLines <= dataCount) {
				commandBuffer->setGraphicsPipeline(pipelineLines.get());
				commandBuffer->setViewport(QRhiViewport(0, 0, (float) outputSize.width(), (float) outputSize.height()));
				commandBuffer->setShaderResources();
				commandBuffer->setVertexInput(0, 2, buffers);
				commandBuffer->draw(dataCountLines, 1, dataOffsetLines);
			}

			// Draw triangles
			if (dataCountTriangles > 0 && dataOffsetTriangles + dataCountTriangles <= dataCount) {
				commandBuffer->setGraphicsPipeline(pipelineTriangles.get());
				commandBuffer->setViewport(QRhiViewport(0, 0, (float) outputSize.width(), (float) outputSize.height()));
				commandBuffer->setShaderResources();
				commandBuffer->setVertexInput(0, 2, buffers);
				commandBuffer->draw(dataCountTriangles, 1, dataOffsetTriangles);
			}
		}

		commandBuffer->endPass();
	}


	void RenderComponent::mousePressEvent(QMouseEvent *event)
	{
		mouseLeftDown = (event->button() == Qt::LeftButton);
		mouseRightDown = (event->button() == Qt::RightButton);
		mousePosX = event->position().x();
		mousePosY = event->position().y();
		event->accept();
	}


	void RenderComponent::mouseReleaseEvent(QMouseEvent *event)
	{
		mouseLeftDown = false;
		mouseRightDown = false;
		event->accept();
	}


	void RenderComponent::mouseMoveEvent(QMouseEvent *event)
	{
		// Move camera
		if (mouseLeftDown) {
			cameraAlpha += (mousePosY - event->position().y());
			cameraBeta += (mousePosX - event->position().x());
			updateCamera();
			update();
		} else if (mouseRightDown) {
			cameraRadius -= (mousePosY - event->position().y()) / (50.0 / cameraRadius);
			updateCamera();
			update();
		}

		// Save mouse position
		mousePosX = event->position().x();
		mousePosY = event->position().y();
		event->accept();
	}


	void RenderComponent::wheelEvent(QWheelEvent *event)
	{
		event->ignore();
	}


	void RenderComponent::updateCamera()
	{
		// Cap camera position
		cameraAlpha = cameraAlpha < 95.0 ? 95.0 : cameraAlpha > 265.0 ? 265.0 : cameraAlpha;
		cameraRadius = cameraRadius < 0.1 ? 0.1 : cameraRadius > 10.0 ? 10.0 : cameraRadius;

		// Calculate positions based on simple orb control
		const double deg2rad = M_PI / 180.0;
		cameraX = cameraRadius * std::cos(cameraAlpha * deg2rad) * std::cos(cameraBeta * deg2rad);
		cameraY = cameraRadius * std::cos(cameraAlpha * deg2rad) * std::sin(cameraBeta * deg2rad);
		cameraZ = cameraRadius * std::sin(cameraAlpha * deg2rad);

		// Update matrix
		cameraMatrix = QMatrix4x4();
		cameraMatrix.lookAt(
			QVector3D((float) cameraX, (float) cameraY, (float) cameraZ),
			QVector3D(0.0f, 0.0f, 0.0f),
			QVector3D(0.0f, 0.0f, 1.0f)
		);

		// Calculate final matrix
		matrix = projectionMatrix * cameraMatrix * worldMatrix;
	}
}
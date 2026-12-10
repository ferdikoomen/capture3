#ifndef CAPTURE3_RENDER_COMPONENT_H
#define CAPTURE3_RENDER_COMPONENT_H


#include <cmath>
#include <memory>
#include <vector>
#include <rhi/qrhi.h>
#include <QtWidgets/QWidget>
#include <QtWidgets/QRhiWidget>
#include <QtGui/QMatrix4x4>
#include <QtGui/QScreen>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QWheelEvent>
#include <QtGui/QResizeEvent>
#include <QtCore/QFile>


#include "../../../constants/ResourceConstants.h"


namespace Capture3
{
	class RenderComponent : public QRhiWidget
	{
		Q_OBJECT

		public:
			RenderComponent(
				const unsigned int width,
				const unsigned int height
			);

			~RenderComponent() override;

			int heightForWidth(int width) const override;

			QSize sizeHint() const override;

			void setData(
				const std::vector<float> &positions,
				const std::vector<float> &colors,
				const unsigned int countPoints = 0,
				const unsigned int countLines = 0,
				const unsigned int countTriangles = 0,
				const unsigned int offsetPoints = 0,
				const unsigned int offsetLines = 0,
				const unsigned int offsetTriangles = 0
			);

			void setPointSize(const float value);

			void setLineSize(const float value);

			void reset();

		protected:
			// Note: The widget is rendered with the Qt Rendering Hardware Interface (RHI),
			// this uses the native graphics API of the platform (Metal on macOS).
			void initialize(QRhiCommandBuffer *commandBuffer) override;

			void render(QRhiCommandBuffer *commandBuffer) override;

			void releaseResources() override;

			void mousePressEvent(QMouseEvent *event) override;

			void mouseReleaseEvent(QMouseEvent *event) override;

			void mouseMoveEvent(QMouseEvent *event) override;

			void wheelEvent(QWheelEvent *event) override;

		private:
			// Size of the uniform buffer: matrix (16 floats) + point size (1 float), aligned to 16 bytes
			static const quint32 UNIFORM_SIZE = 80;

			static QByteArray readBytes(const QString &path);

			QRhiGraphicsPipeline *createPipeline(const QRhiGraphicsPipeline::Topology topology, const QShader &vertexShader, const QShader &fragmentShader);

			void updateCamera();

			QRhi *renderInterface;
			int renderSampleCount;
			std::unique_ptr<QRhiBuffer> bufferPositions;
			std::unique_ptr<QRhiBuffer> bufferColors;
			std::unique_ptr<QRhiBuffer> bufferUniforms;
			std::unique_ptr<QRhiShaderResourceBindings> bindings;
			std::unique_ptr<QRhiGraphicsPipeline> pipelinePoints;
			std::unique_ptr<QRhiGraphicsPipeline> pipelineLines;
			std::unique_ptr<QRhiGraphicsPipeline> pipelineTriangles;
			QMatrix4x4 cameraMatrix;
			QMatrix4x4 worldMatrix;
			QMatrix4x4 projectionMatrix;
			QMatrix4x4 matrix;
			std::vector<float> dataPositions;
			std::vector<float> dataColors;
			unsigned int dataCount;
			unsigned int dataCountPoints;
			unsigned int dataCountLines;
			unsigned int dataCountTriangles;
			unsigned int dataOffsetPoints;
			unsigned int dataOffsetLines;
			unsigned int dataOffsetTriangles;
			const float background;
			bool invalidated;
			double cameraAlpha;
			double cameraBeta;
			double cameraRadius;
			double cameraX;
			double cameraY;
			double cameraZ;
			const double ratio;
			bool mouseLeftDown;
			bool mouseRightDown;
			int mousePosX;
			int mousePosY;
			float pointSize;
			float lineSize;
	};
}

#endif // CAPTURE3_RENDER_COMPONENT_H

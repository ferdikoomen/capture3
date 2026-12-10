#ifndef CAPTURE3_RAW_PROCESSOR_H
#define CAPTURE3_RAW_PROCESSOR_H


#include <vector>
#include <memory>
#include <limits>
#include <algorithm>
#include <cmath>
#include <omp.h>
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <libraw/libraw.h>
#include <libraw/libraw_types.h>
#include <QtCore/QString>
#include <QtCore/QHash>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>


#include "RawFile.h"
#include "../../objects/image/Image.h"
#include "../../../engine/objects/image/ImageChannel.h"
#include "../../../constants/CameraConstants.h"
#include "../../../utils/ArrayUtils.h"


namespace Capture3
{
	class RawProcessor final
	{

		public:
			RawProcessor();

			virtual ~RawProcessor();

			RawProcessor(const RawProcessor &) = delete;

			RawProcessor &operator=(const RawProcessor &) = delete;

			// Note: The processor takes ownership of the file

			void add(
				const unsigned int indexFocus,
				const unsigned int indexExposure,
				const unsigned int indexShot,
				RawFile *file
			);

			Image *process(
				const unsigned int mergeShots,
				const unsigned int mergeRange
			);

			// Process a single file, returns nullptr when the file
			// cannot be opened or is not usable. The caller owns the image.

			Image *processFile(const QString &filePath);

		private:
			void openImages(
				std::vector<cv::Mat> &images,
				const unsigned int mergeShots,
				const unsigned int mergeRange
			);

			cv::Mat mergeImages(std::vector<cv::Mat> &images, const unsigned int type);

			void alignImages(std::vector<cv::Mat> &images);

			Image *stackImages(std::vector<cv::Mat> &images);

			LibRaw processor;
			std::vector<std::vector<std::vector<std::unique_ptr<RawFile>>>> files;
			unsigned int outputWidth;
			unsigned int outputHeight;
			unsigned int outputArea;
			cv::Size outputSize;
			bool hasExif;
			double exifAperture;
			double exifShutterSpeed;
			double exifIso;
	};
}

#endif // CAPTURE3_RAW_PROCESSOR_H

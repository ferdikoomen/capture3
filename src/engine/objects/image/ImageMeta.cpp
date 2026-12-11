#include "ImageMeta.h"


namespace Capture3
{

	ImageMeta::ImageMeta() :
		fileName("image"),
		filePath(""),
		settingAperture(0),
		settingShutterSpeed(0),
		settingIso(0),
		settingShots(0),
		settingRange(0),
		settingStep(0),
		exifAperture(0),
		exifShutterSpeed(0),
		exifIso(0)
	{
		//
	}


	ImageMeta::~ImageMeta()
	{
		//
	}

}
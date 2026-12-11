#ifndef CAPTURE3_COLOR_CORRECTION_CONSTANTS_H
#define CAPTURE3_COLOR_CORRECTION_CONSTANTS_H


namespace Capture3
{

	// A fit patch is usable when every raw channel is above the minimum and below the maximum
	static const double COLOR_CORRECTION_CLIP_MAX = 0.98;
	static const double COLOR_CORRECTION_CLIP_MIN = 0.0;


	// Acceptance thresholds (delta-E in real CIE units)
	static const unsigned int COLOR_CORRECTION_MIN_PATCHES = 60;
	static const unsigned int COLOR_CORRECTION_MIN_RAMP_PATCHES = 6;
	static const double COLOR_CORRECTION_MAX_DELTA_E = 10.0;


	// Lighting warning above this relative spread
	static const double COLOR_CORRECTION_LIGHTING_SPREAD_MAX = 0.05;


	// Number of samples in the tone curve
	static const unsigned int COLOR_CORRECTION_TONE_CURVE_SIZE = 256;


	// Version of the saved correction file
	static const unsigned int COLOR_CORRECTION_FORMAT_VERSION = 1;

}


#endif // CAPTURE3_COLOR_CORRECTION_CONSTANTS_H

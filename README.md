# Capture3

Capture3 is a C++ desktop application that can capture and process photos through a tethered connection with a digital camera.
It started out as a research project to learn more about digital cameras, image processing, color spaces, C++, OpenCV and multi-threading. 
The main features are:

1. **Tethered capturing:** Automatically capture multiple photos with different [exposure values](https://en.wikipedia.org/wiki/Exposure_value) and focus planes, without touching the camera.
2. **Automatic color calibration:** This works by detecting a [X-Rite ColorChecker Digital SG](http://xritephoto.com/colorchecker-digital-sg) target in a photo, then automatically detecting each of the 140 colored patches and calculating a white point and color matrix from these values. 
3. **Exposure merging:** Merge photos with different exposure brackets to create a [HDR](https://en.wikipedia.org/wiki/High-dynamic-range_imaging) image.
4. **Focus merging:** Merge photos with different focal planes through a technique called [focus stacking](https://en.wikipedia.org/wiki/Focus_stacking) to create one result image with a higher DOF (Depth Of Field).
5. **Color space visualizer:** Preview images in [RGB](https://en.wikipedia.org/wiki/RGB_color_space), [HSB](https://en.wikipedia.org/wiki/HSL_and_HSV), [XYZ](https://en.wikipedia.org/wiki/CIE_1931_color_space) and [LAB](https://en.wikipedia.org/wiki/Lab_color_space) color spaces, including [3D color space graphs](screenshots/screenshot-panel-graph.png).

Capture3 is developed using [JetBrains CLion](https://www.jetbrains.com/clion/) and can be built on a Mac (Apple Silicon or Intel) with a recent version of macOS.
Although it could support other camera's, it's only tested using a [Nikon D3300](http://imaging.nikon.com/lineup/dslr/d3300/) and [Sigma 35mm f/1.4 DG HSM Art](https://www.sigmaphoto.com/lenses/standard-lenses/35mm-f14-dg-hsm-a) lens.

## Learn more
- [Qt6](https://www.qt.io) → Application framework used to create the GUI
- [OpenCV](http://opencv.org) → Image processing library
- [OpenMP](http://www.openmp.org) → Amazing multi-threading library
- [Imatest](http://www.imatest.com/docs/) → Great resource on color targets and color matrix calculations
- [Bruce Lindbloom](http://www.brucelindbloom.com) → Great resource color space math
- [Oscar de Lama](http://www.odelama.com/photo/) → Great resource on RAW processing

## Screenshots
<img src="screenshots/screenshot-interface-empty.png" alt="Empty interface" width="870">
<img src="screenshots/screenshot-interface-full.png" alt="Full interface" width="870">
<img align="left" src="screenshots/screenshot-panel-histogram.png" alt="Histogram panel" width="266">
<img align="left" src="screenshots/screenshot-panel-graph.png" alt="3D color space panel" width="266">
<img src="screenshots/screenshot-panel-waveform.png" alt="Waveform panel" width="266">

## Requirements
- macOS with Xcode command line tools (Apple Clang)
- [Homebrew](https://brew.sh)
- [CMake 3.21+](https://cmake.org) and [Ninja](https://ninja-build.org)
- [NodeJS](https://nodejs.org) (only used to compile the SCSS stylesheet)

## Libraries
Installed with Homebrew, see [INSTALL.md](INSTALL.md). Last built and tested with:
- qt 6.12
- opencv 5.1
- libraw 0.22
- libgphoto2 2.5.34
- libomp 23.1

## Install
```bash
brew install cmake ninja pkgconf node
brew install qt opencv libraw libgphoto2 libomp
npm install
```

## Run
```bash
./debug.sh
```

## Release
```bash
./release.sh
```

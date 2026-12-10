# Install Xcode command line tools

```
xcode-select --install
```



# Install Homebrew

https://brew.sh

Then install the build tools and dependencies:

```
brew install cmake ninja pkgconf node
brew install qt opencv libraw libgphoto2 libomp
```

That is all: the project is built with the default Apple Clang compiler and uses
the Homebrew builds of Qt 6 and OpenCV, so there is no need to install GCC or to
compile OpenCV from source anymore. Multi-threading (OpenMP) is provided by `libomp`.

CMake locates Homebrew by itself (`/opt/homebrew` on Apple Silicon, `/usr/local` on Intel).



# Build the stylesheet

The Qt stylesheet is written in SCSS and compiled with [Sass](https://sass-lang.com):

```
npm install
npm run build
```



# Build and run

```
./debug.sh
```

Or by hand:

```
cmake -S . -B build/debug -G Ninja -D CMAKE_BUILD_TYPE=Debug
cmake --build build/debug
open build/debug/bin/Capture3.app
```



# Release

```
./release.sh
```

This creates a standalone `build/release/install/Capture3.app` (Qt frameworks, Qt plugins,
Homebrew libraries and the gphoto2 camera drivers are copied into the bundle), signs it and
builds a DMG. The app does not need Homebrew on the machine where it runs.
Code signing requires a "Developer ID Application" certificate, the DMG requires
[DMG Canvas](https://www.araelium.com/dmgcanvas).

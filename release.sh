#!/bin/sh
set -e


# Build the stylesheet
npm install
npm run build


# Clean directory
rm -rf build/release


# Run CMake, with the default (Apple Clang) compiler and without the tests
cmake -S . -B build/release -G Ninja -D CMAKE_BUILD_TYPE=Release -D BUILD_TESTING=OFF


# Build the application and create a standalone app bundle
cmake --build build/release
cmake --install build/release


# Code APP
codesign --force --deep --verbose --sign "Developer ID Application: Ferdi Koomen" build/release/install/Capture3.app
codesign --verbose --verify build/release/install/Capture3.app


# Build a DMG file
dmgcanvas installer/installer.dmgCanvas build/release/install/Capture3.dmg


# Code sign DMG file
codesign --verbose --sign "Developer ID Application: Ferdi Koomen" build/release/install/Capture3.dmg
codesign --verbose --verify build/release/install/Capture3.dmg

#!/bin/sh
set -e


# Build the stylesheet
npm install
npm run build


# Run CMake, with the default (Apple Clang) compiler
cmake -S . -B build/debug -G Ninja -D CMAKE_BUILD_TYPE=Debug


# Build the application
cmake --build build/debug


# Start the application
./build/debug/bin/Capture3.app/Contents/MacOS/Capture3

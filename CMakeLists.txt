#
# MINIMUM VERSION OF CMAKE
#
cmake_minimum_required(VERSION 3.21)


#
# PROJECT INFO
#
project(Capture3 VERSION 1.0.0 LANGUAGES CXX)
set(DESCRIPTION "Capture3 - Copyright (c) 2016-2026, Ferdi Koomen")
set(COMPANY "Ferdi Koomen")
set(COPYRIGHT "Copyright (c) 2016-2026, Ferdi Koomen. All rights reserved.")
set(IDENTIFIER "com.capture3.application")


#
# USE DEFAULT COMPILER (APPLE CLANG) AND C++17
#
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif ()


#
# HOMEBREW (/opt/homebrew on Apple Silicon, /usr/local on Intel)
#
find_program(BREW brew)
if (BREW)
    execute_process(COMMAND ${BREW} --prefix OUTPUT_VARIABLE HOMEBREW_PREFIX OUTPUT_STRIP_TRAILING_WHITESPACE)
    list(APPEND CMAKE_PREFIX_PATH "${HOMEBREW_PREFIX}" "${HOMEBREW_PREFIX}/opt/qt" "${HOMEBREW_PREFIX}/opt/libomp")
endif ()


#
# QT 6 DEPENDENCIES
#
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets Sql)
qt_standard_project_setup()


#
# OPENCV, OPENMP, LIBRAW AND GPHOTO2
#
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs geometry)
find_package(OpenMP REQUIRED COMPONENTS CXX)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBRAW REQUIRED IMPORTED_TARGET libraw)
pkg_check_modules(GPHOTO2 REQUIRED IMPORTED_TARGET libgphoto2 libgphoto2_port)


#
# OUTPUT DIRECTORIES
#
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "Install prefix" FORCE)


#
# PROJECT FILES
#
file(GLOB_RECURSE SOURCE_FILES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE HEADER_FILES CONFIGURE_DEPENDS "src/*.h")
set(RESOURCE_FILES "resources/resources.qrc")
set(MACOSX_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/icon.icns")
set(TEST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/test/DSC_0001.NEF")
set_source_files_properties(${MACOSX_APP_ICON} ${TEST_FILE} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")


#
# EXECUTABLE
#
qt_add_executable(${PROJECT_NAME} MACOSX_BUNDLE
        ${SOURCE_FILES}
        ${HEADER_FILES}
        ${RESOURCE_FILES}
        ${MACOSX_APP_ICON}
        ${TEST_FILE}
        )
target_compile_definitions(${PROJECT_NAME} PRIVATE GL_SILENCE_DEPRECATION) # Apple deprecated all of OpenGL
target_link_options(${PROJECT_NAME} PRIVATE -Wl,-no_warn_duplicate_libraries)


#
# LIBRARIES
#
target_link_libraries(${PROJECT_NAME} PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::OpenGL
        Qt6::OpenGLWidgets
        Qt6::Sql
        ${OpenCV_LIBS}
        OpenMP::OpenMP_CXX
        PkgConfig::LIBRAW
        PkgConfig::GPHOTO2
        )


#
# MAC OSX BUNDLE PROPERTIES
#
set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/resources/plist/Info.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME ${PROJECT_NAME}
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_LONG_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_INFO_STRING ${DESCRIPTION}
        MACOSX_BUNDLE_GUI_IDENTIFIER ${IDENTIFIER}
        MACOSX_BUNDLE_COPYRIGHT ${COPYRIGHT}
        MACOSX_BUNDLE_ICON_FILE icon.icns
        )


#
# INSTALL BUNDLE
# This creates a standalone app (using macdeployqt) that contains
# all the Qt frameworks, Qt plugins and Homebrew libraries.
#
install(TARGETS ${PROJECT_NAME} BUNDLE DESTINATION .)
qt_generate_deploy_app_script(
        TARGET ${PROJECT_NAME}
        OUTPUT_SCRIPT DEPLOY_SCRIPT
        NO_UNSUPPORTED_PLATFORM_ERROR
        DEPLOY_TOOL_OPTIONS "-libpath=${HOMEBREW_PREFIX}/lib"
)
install(SCRIPT ${DEPLOY_SCRIPT})


#
# FIX BUNDLE
# Remove unused Qt plugins, remove Homebrew rpaths and sign the bundle.
#
install(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FixBundle.cmake")

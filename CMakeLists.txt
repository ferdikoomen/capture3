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
# Note: The Qt Rendering Hardware Interface (used for the 3D graphs) is part of the private
# Gui module, its API can change between Qt versions, so rebuild the project after a Qt update.
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui GuiPrivate Widgets Sql Test ShaderTools)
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
list(REMOVE_ITEM SOURCE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
file(GLOB_RECURSE TEST_FILES CONFIGURE_DEPENDS "tests/*.cpp" "tests/*.h")
set(RESOURCE_FILES "resources/resources.qrc")
set(MACOSX_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon/icon.icns")
set(TEST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/test/DSC_0001.NEF")
set_source_files_properties(${MACOSX_APP_ICON} ${TEST_FILE} PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")


#
# CORE LIBRARY
# Everything except main.cpp, shared by the application and the tests.
#
add_library(capture3core STATIC
        ${SOURCE_FILES}
        ${HEADER_FILES}
        )
target_link_libraries(capture3core PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::GuiPrivate
        Qt6::Sql
        ${OpenCV_LIBS}
        OpenMP::OpenMP_CXX
        PkgConfig::LIBRAW
        PkgConfig::GPHOTO2
        )


#
# EXECUTABLE
#
qt_add_executable(${PROJECT_NAME} MACOSX_BUNDLE
        src/main.cpp
        ${RESOURCE_FILES}
        ${MACOSX_APP_ICON}
        ${TEST_FILE}
        )
target_link_libraries(${PROJECT_NAME} PRIVATE capture3core)
target_link_options(${PROJECT_NAME} PRIVATE -Wl,-no_warn_duplicate_libraries)


#
# SHADERS
# The 3D graphs are rendered with the Qt Rendering Hardware Interface (RHI), that uses the
# native graphics API of the platform (Metal on macOS). The shaders are compiled for these
# APIs when we build the application and are added to the resources (:/shaders/*.qsb).
#
qt_add_shaders(${PROJECT_NAME} "shaders"
        PREFIX "/shaders"
        BASE "resources/shaders"
        FILES
        "resources/shaders/simple.vert"
        "resources/shaders/points.vert"
        "resources/shaders/simple.frag"
        )


#
# TESTS
# Release builds (release.sh) configure with -D BUILD_TESTING=OFF.
#
option(BUILD_TESTING "Build the tests" ON)
if (BUILD_TESTING)
    enable_testing()
    qt_add_executable(Capture3Tests ${TEST_FILES})
    target_link_libraries(Capture3Tests PRIVATE capture3core Qt6::Test)
    target_link_options(Capture3Tests PRIVATE -Wl,-no_warn_duplicate_libraries)
    target_compile_definitions(Capture3Tests PRIVATE CAPTURE3_TEST_NEF="${TEST_FILE}")
    add_test(NAME Capture3Tests COMMAND Capture3Tests)
endif ()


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


#
# INSTALL CAMERA DRIVERS
# The gphoto2 library loads the camera drivers (camlibs) and port drivers (iolibs)
# when the application is running, so macdeployqt does not know about them. We copy
# them into the bundle and tell macdeployqt to also bundle their dependencies.
# See main.cpp for the code that tells gphoto2 where to find these drivers.
#
pkg_get_variable(GPHOTO2_CAMLIBS_DIR libgphoto2 driverdir)
pkg_get_variable(GPHOTO2_IOLIBS_DIR libgphoto2_port driverdir)
file(GLOB GPHOTO2_CAMLIBS "${GPHOTO2_CAMLIBS_DIR}/*.so")
file(GLOB GPHOTO2_IOLIBS "${GPHOTO2_IOLIBS_DIR}/*.so")
set(GPHOTO2_CAMLIBS_BUNDLE "${PROJECT_NAME}.app/Contents/PlugIns/gphoto2/camlibs")
set(GPHOTO2_IOLIBS_BUNDLE "${PROJECT_NAME}.app/Contents/PlugIns/gphoto2/iolibs")
install(FILES ${GPHOTO2_CAMLIBS} DESTINATION "${GPHOTO2_CAMLIBS_BUNDLE}")
install(FILES ${GPHOTO2_IOLIBS} DESTINATION "${GPHOTO2_IOLIBS_BUNDLE}")
set(DEPLOY_OPTIONS "-libpath=${HOMEBREW_PREFIX}/lib")
foreach (DRIVER ${GPHOTO2_CAMLIBS})
    get_filename_component(DRIVER_NAME "${DRIVER}" NAME)
    list(APPEND DEPLOY_OPTIONS "-executable=${GPHOTO2_CAMLIBS_BUNDLE}/${DRIVER_NAME}")
endforeach ()
foreach (DRIVER ${GPHOTO2_IOLIBS})
    get_filename_component(DRIVER_NAME "${DRIVER}" NAME)
    list(APPEND DEPLOY_OPTIONS "-executable=${GPHOTO2_IOLIBS_BUNDLE}/${DRIVER_NAME}")
endforeach ()


#
# DEPLOY BUNDLE
#
qt_generate_deploy_app_script(
        TARGET ${PROJECT_NAME}
        OUTPUT_SCRIPT DEPLOY_SCRIPT
        NO_UNSUPPORTED_PLATFORM_ERROR
        DEPLOY_TOOL_OPTIONS ${DEPLOY_OPTIONS}
)
install(SCRIPT ${DEPLOY_SCRIPT})


#
# FIX BUNDLE
# Remove unused Qt plugins, remove Homebrew rpaths and sign the bundle.
#
install(SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FixBundle.cmake")

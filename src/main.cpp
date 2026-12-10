#include <QtWidgets/QApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>


#include "constants/ApplicationConstants.h"
#include "application/Application.h"


int main(int argc, char *argv[])
{
	// Start application wrapper
	QApplication::setApplicationName(Capture3::APPLICATION_NAME);
	QApplication::setApplicationVersion(Capture3::APPLICATION_VERSION);
	QApplication::setOrganizationName(Capture3::APPLICATION_COMPANY);
	QApplication::setQuitOnLastWindowClosed(true);
	QApplication::setDesktopSettingsAware(true);
	QApplication app(argc, argv);

	// The release bundle contains the camera drivers of gphoto2 (see CMakeLists.txt),
	// so we need to tell gphoto2 to load them from the bundle. When the drivers are not
	// bundled (debug build), gphoto2 loads them from its own install location (Homebrew).
	const QDir drivers(QApplication::applicationDirPath() + "/../PlugIns/gphoto2");
	if (drivers.exists("camlibs") && drivers.exists("iolibs")) {
		qputenv("CAMLIBS", QFile::encodeName(drivers.absoluteFilePath("camlibs")));
		qputenv("IOLIBS", QFile::encodeName(drivers.absoluteFilePath("iolibs")));
	}

	// Run application
	Capture3::Application application;

	// Wait for event loop exit
	return app.exec();
}
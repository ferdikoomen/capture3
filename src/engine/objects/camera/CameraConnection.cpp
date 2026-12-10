#include "CameraConnection.h"

namespace Capture3
{

	CameraConnection::CameraConnection(
		const QString &cameraModel,
		const QString &cameraPort
	) :
		cameraModel(cameraModel),
		cameraPort(cameraPort),
		connected(false),
		camera(nullptr),
		context(nullptr),
		cameraPortInfoList(nullptr),
		cameraAbilitiesList(nullptr)
	{
		connect();
	}


	CameraConnection::~CameraConnection()
	{
		disconnect();
	}


	bool CameraConnection::connect()
	{
		// Release any previous connection
		disconnect();

		// Kill any USB processes that claim the camera
		system("killall PTPCamera 2>/dev/null");

		// Create new camera object and context
		if (gp_camera_new(&camera) != GP_OK) {
			camera = nullptr;
			return false;
		}
		context = gp_context_new();

		// Find port
		if (gp_port_info_list_new(&cameraPortInfoList) != GP_OK) {
			cameraPortInfoList = nullptr;
			return false;
		}
		gp_port_info_list_load(cameraPortInfoList);
		const int indexPort = gp_port_info_list_lookup_path(cameraPortInfoList, cameraPort.toLatin1().constData());

		if (indexPort >= 0) {

			// Find port information (owned by the port list)
			GPPortInfo cameraPortInfo;
			if (gp_port_info_list_get_info(cameraPortInfoList, indexPort, &cameraPortInfo) == GP_OK) {

				// Find camera model
				if (gp_abilities_list_new(&cameraAbilitiesList) != GP_OK) {
					cameraAbilitiesList = nullptr;
					return false;
				}
				gp_abilities_list_load(cameraAbilitiesList, context);
				const int indexModel = gp_abilities_list_lookup_model(cameraAbilitiesList, cameraModel.toLatin1().constData());

				if (indexModel >= 0) {

					// Find camera model options
					CameraAbilities cameraAbilities;
					if (gp_abilities_list_get_abilities(cameraAbilitiesList, indexModel, &cameraAbilities) == GP_OK) {

						// Set camera port and abilities
						gp_camera_set_port_info(camera, cameraPortInfo);
						gp_camera_set_abilities(camera, cameraAbilities);

						// Init camera (can take up to 10 seconds)
						connected = (gp_camera_init(camera, context) == GP_OK);
					}
				}
			}
		}

		return connected;
	}


	void CameraConnection::disconnect()
	{
		// Note: This method can be called multiple times (and from the
		// destructor), so we only release the objects that we still own.
		if (camera != nullptr) {
			if (connected) {
				gp_camera_exit(camera, context);
				gp_camera_unref(camera);
			} else {
				// When the camera failed to initialize, it is not released when we
				// remove our reference, so in that case we need to free it directly.
				gp_camera_free(camera);
			}
			camera = nullptr;
		}
		if (cameraAbilitiesList != nullptr) {
			gp_abilities_list_free(cameraAbilitiesList);
			cameraAbilitiesList = nullptr;
		}
		if (cameraPortInfoList != nullptr) {
			gp_port_info_list_free(cameraPortInfoList);
			cameraPortInfoList = nullptr;
		}
		if (context != nullptr) {
			gp_context_unref(context);
			context = nullptr;
		}
		connected = false;
	}


	CameraPreview CameraConnection::capturePreview()
	{
		// Return object (NULL by default)
		CameraPreview image;

		if (connected) {

			// Create preview file handler
			CameraFile *file = nullptr;
			if (gp_file_new(&file) == GP_OK) {

				// Capture preview
				if (gp_camera_capture_preview(camera, file, context) == GP_OK) {

					// Read data (JPEG format)
					const char *fileData = nullptr;
					unsigned long int fileSize = 0;
					if (gp_file_get_data_and_size(file, &fileData, &fileSize) == GP_OK) {

						// Parse jpeg data
						image.load(fileData, fileSize);
					}
				}

				// Cleanup file handler
				gp_file_free(file);
			}
		}

		return image;
	}


	void CameraConnection::capture(const QString &path)
	{
		if (connected) {

			// Flags
			bool success = false;
			unsigned int count = 0;

			// In some cases the capture does not record a file, this can be due
			// to focus issues, camera connection, etc, etc. So we want to try
			// to capture a file (with a max of 3x).
			while (!success && count < 3) {

				// Count this attempt
				count++;

				// Start capture
				if (gp_camera_trigger_capture(camera, context) == GP_OK) {

					// Make sure that we never wait forever
					QElapsedTimer timer;
					timer.start();

					// Wait until capture is done
					while (timer.elapsed() < CAPTURE_TIMEOUT) {

						// Receive events from camera
						CameraEventType eventType = GP_EVENT_UNKNOWN;
						void *eventData = nullptr;
						if (gp_camera_wait_for_event(camera, 1000, &eventType, &eventData, context) != GP_OK) {
							break;
						}

						// When we receive a file, we download it to the given path
						if (eventType == GP_EVENT_FILE_ADDED && eventData != nullptr) {

							// Fetch file path on camera
							const auto *filePath = (const CameraFilePath *) eventData;

							// Download file. Note that the file descriptor is owned (and
							// closed) by the camera file, so we should not close it here.
							const int fd = ::open(QFile::encodeName(path).constData(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
							if (fd >= 0) {
								CameraFile *file = nullptr;
								if (gp_file_new_from_fd(&file, fd) == GP_OK) {

									// Only delete the file from the camera when we have a copy
									if (gp_camera_file_get(camera, filePath->folder, filePath->name, GP_FILE_TYPE_NORMAL, file, context) == GP_OK) {
										gp_camera_file_delete(camera, filePath->folder, filePath->name, context);
										success = true;
									}
									gp_file_free(file);
								} else {
									::close(fd);
								}
							}
						}

						// The event data is allocated by the camera library
						free(eventData);

						// Capture is done (does not mean we have a file)
						if (eventType == GP_EVENT_CAPTURE_COMPLETE || success) {
							break;
						}
					}
				}
			}
		}
	}


	void CameraConnection::getValue(const QString &name, QVariant &var)
	{
		if (connected) {

			// Grab widget
			CameraWidget *widget = nullptr;
			if (gp_camera_get_single_config(camera, name.toLatin1().constData(), &widget, context) == GP_OK) {

				// Grab widget type
				CameraWidgetType type;
				if (gp_widget_get_type(widget, &type) == GP_OK) {

					// Read value based on type, the camera library
					// expects a different pointer type for each of them.
					int valueInt = 0;
					float valueFloat = 0;
					const char *valueString = nullptr;

					switch (type) {

						case GP_WIDGET_TOGGLE:
						case GP_WIDGET_DATE:
							if (gp_widget_get_value(widget, &valueInt) == GP_OK) {
								var.setValue(valueInt);
							}
							break;

						case GP_WIDGET_RANGE:
							if (gp_widget_get_value(widget, &valueFloat) == GP_OK) {
								var.setValue((double) valueFloat);
							}
							break;

						case GP_WIDGET_TEXT:
						case GP_WIDGET_RADIO:
						case GP_WIDGET_MENU:
							if (gp_widget_get_value(widget, &valueString) == GP_OK && valueString != nullptr) {
								var.setValue(QString(valueString));
							}
							break;

						default:
							break;
					}
				}

				// Cleanup widget
				gp_widget_free(widget);
			}
		}
	}


	void CameraConnection::setValue(const QString &name, const QVariant &var)
	{
		if (connected) {

			// Grab widget
			CameraWidget *widget = nullptr;
			if (gp_camera_get_single_config(camera, name.toLatin1().constData(), &widget, context) == GP_OK) {

				// Grab widget type
				CameraWidgetType type;
				if (gp_widget_get_type(widget, &type) == GP_OK) {

					// Grab widget read/write status
					int readonly = 0;
					gp_widget_get_readonly(widget, &readonly);

					// Write value based on type
					if (!readonly) {

						// Possible values
						int valueInt;
						float valueFloat;
						QByteArray valueString;

						switch (type) {

							case GP_WIDGET_TOGGLE:
							case GP_WIDGET_DATE:
								valueInt = var.toInt();
								gp_widget_set_value(widget, &valueInt);
								gp_camera_set_single_config(camera, name.toLatin1().constData(), widget, context);
								break;

							case GP_WIDGET_RANGE:
								valueFloat = var.toFloat();
								gp_widget_set_value(widget, &valueFloat);
								gp_camera_set_single_config(camera, name.toLatin1().constData(), widget, context);
								break;

							case GP_WIDGET_TEXT:
							case GP_WIDGET_RADIO:
							case GP_WIDGET_MENU:
								valueString = var.toString().toLatin1();
								gp_widget_set_value(widget, valueString.constData());
								gp_camera_set_single_config(camera, name.toLatin1().constData(), widget, context);
								break;

							default:
								break;
						}
					}
				}

				// Cleanup widget
				gp_widget_free(widget);
			}
		}
	}

}

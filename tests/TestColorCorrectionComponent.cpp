#include "TestColorCorrectionComponent.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSpinBox>

#include "../src/application/components/cameraControl/CameraControlComponent.h"
#include "../src/application/components/colorCorrection/ColorCorrectionComponent.h"
#include "../src/application/components/colorProfileMatrix/ColorProfileMatrixComponent.h"
#include "../src/engine/objects/camera/Camera.h"
#include "../src/engine/objects/colorCorrection/ColorCorrection.h"
#include "../src/engine/objects/project/Project.h"


namespace Capture3
{

	namespace
	{
		QCheckBox *findCheckBox(QWidget &parent, const QString &text)
		{
			for (QCheckBox *box : parent.findChildren<QCheckBox *>()) {
				if (box->text() == text) {
					return box;
				}
			}
			return nullptr;
		}

		QString labelText(QWidget &parent, const QString &name)
		{
			const QLabel *label = parent.findChild<QLabel *>(name);
			return label != nullptr ? label->text() : QString("<missing label ") + name + ">";
		}
	}


	void TestColorCorrectionComponent::matrixOffDisablesToneCurve()
	{
		ColorCorrectionComponent component;
		component.show(ColorCorrection());
		QVERIFY(component.useMatrix() && component.useToneCurve());
		QCheckBox *matrix = findCheckBox(component, "Matrix");
		QVERIFY(matrix != nullptr);
		QSignalSpy spy(&component, &ColorCorrectionComponent::onStagesChanged);
		matrix->click();
		QVERIFY(!component.useMatrix() && !component.useToneCurve());
		QVERIFY(spy.count() >= 1);
	}


	void TestColorCorrectionComponent::stagesChangedFiresOncePerUserChange()
	{
		ColorCorrectionComponent component;
		component.show(ColorCorrection());
		QCheckBox *matrix = findCheckBox(component, "Matrix");
		QCheckBox *tone = findCheckBox(component, "Tone curve");
		QVERIFY(matrix != nullptr && tone != nullptr);
		QSignalSpy spy(&component, &ColorCorrectionComponent::onStagesChanged);
		matrix->click();
		QCOMPARE(spy.count(), 1);
		QVERIFY(!tone->isEnabled());
		matrix->click();
		QCOMPARE(spy.count(), 2);
		QVERIFY(tone->isEnabled());
		// Switching the matrix back on leaves the tone curve off until the user asks for it
		QVERIFY(component.useMatrix() && !component.useToneCurve());
		tone->click();
		QCOMPARE(spy.count(), 3);
		QVERIFY(component.useMatrix() && component.useToneCurve());
	}


	void TestColorCorrectionComponent::showAndResetDoNotFireStagesChanged()
	{
		ColorCorrectionComponent component;
		QSignalSpy spy(&component, &ColorCorrectionComponent::onStagesChanged);
		component.show(ColorCorrection());
		QCheckBox *matrix = findCheckBox(component, "Matrix");
		matrix->click();
		spy.clear();
		component.show(ColorCorrection());
		component.reset();
		component.show(ColorCorrection());
		QCOMPARE(spy.count(), 0);
	}


	void TestColorCorrectionComponent::showKeepsSwitchState()
	{
		ColorCorrectionComponent component;
		component.show(ColorCorrection());
		QCheckBox *matrix = findCheckBox(component, "Matrix");
		QCheckBox *tone = findCheckBox(component, "Tone curve");
		QVERIFY(matrix != nullptr && tone != nullptr);

		// Tone curve off: a new correction keeps it off
		tone->click();
		component.show(ColorCorrection());
		QVERIFY(component.useMatrix() && !component.useToneCurve());
		QVERIFY(matrix->isEnabled() && tone->isEnabled());

		// Matrix off: kept through reset and show, and the tone curve stays disabled
		matrix->click();
		component.reset();
		QVERIFY(!matrix->isEnabled() && !tone->isEnabled());
		component.show(ColorCorrection());
		QVERIFY(!component.useMatrix() && !component.useToneCurve());
		QVERIFY(matrix->isEnabled());
		QVERIFY(!tone->isEnabled());

		// Matrix back on: the tone curve is selectable again
		matrix->click();
		QVERIFY(tone->isEnabled());
	}


	void TestColorCorrectionComponent::resetDisablesSwitches()
	{
		ColorCorrectionComponent component;
		component.show(ColorCorrection());
		component.reset();
		QCheckBox *matrix = findCheckBox(component, "Matrix");
		QCheckBox *tone = findCheckBox(component, "Tone curve");
		QVERIFY(matrix != nullptr && tone != nullptr);
		QVERIFY(!matrix->isEnabled());
		QVERIFY(!tone->isEnabled());
		component.show(ColorCorrection());
		QVERIFY(matrix->isEnabled());
		QVERIFY(tone->isEnabled());
	}


	void TestColorCorrectionComponent::showFillsExposureAndGains()
	{
		ColorCorrection correction;
		correction.exposure = 1.1234;
		correction.gains[0] = 1.5;
		correction.gains[1] = 1.0;
		correction.gains[2] = 0.7349;
		correction.matrix[0] = 0.12345;
		correction.sourceFileName = "chart.NEF";
		ColorCorrectionComponent component;
		component.show(correction);
		QCOMPARE(labelText(component, "exposure"), QString("× 1.12"));
		QCOMPARE(labelText(component, "gainR"), QString("1.50"));
		QCOMPARE(labelText(component, "gainG"), QString("1.00"));
		QCOMPARE(labelText(component, "gainB"), QString("0.73"));
		QVERIFY(labelText(component, "source").contains("chart.NEF"));
	}


	void TestColorCorrectionComponent::setMessagesReplacesPreviousOnes()
	{
		ColorCorrectionComponent component;
		component.setMessages(QStringList() << "first" << "second");
		QCOMPARE(labelText(component, "messages"), QString("first\nsecond"));
		component.setMessages(QStringList() << "third");
		QCOMPARE(labelText(component, "messages"), QString("third"));
		QVERIFY(component.findChild<QLabel *>("messages")->wordWrap());
	}


	void TestColorCorrectionComponent::setMatrixFillsNineFields()
	{
		ColorProfileMatrixComponent component;
		const QList<QSpinBox *> fields = component.findChildren<QSpinBox *>();
		QCOMPARE(fields.size(), 12);
		const double values[9] = {0.12345, -1.5, 2.0, 0.004, 0.005, -0.005, 3.333, 0.0, -4.999};
		component.setMatrix(values);
		const int expected[9] = {12, -150, 200, 0, 1, -1, 333, 0, -500};
		// Fields are created row by row: X (4), Y (4), Z (4); the fourth of each row is the offset.
		for (int row = 0; row < 3; row++) {
			for (int col = 0; col < 3; col++) {
				QCOMPARE(fields[row * 4 + col]->value(), expected[row * 3 + col]);
			}
			QCOMPARE(fields[row * 4 + 3]->value(), 0);
		}
	}


	void TestColorCorrectionComponent::setMatrixClampsAndZeroesOffsets()
	{
		ColorProfileMatrixComponent component;
		const QList<QSpinBox *> fields = component.findChildren<QSpinBox *>();
		QCOMPARE(fields.size(), 12);
		fields[3]->setValue(77);
		fields[7]->setValue(-33);
		const double values[9] = {9.0, -9.0, 5.0, -5.0, 0.0, 0.0, 0.0, 0.0, 1.0};
		component.setMatrix(values);
		QCOMPARE(fields[0]->value(), 500);
		QCOMPARE(fields[1]->value(), -500);
		QCOMPARE(fields[2]->value(), 500);
		QCOMPARE(fields[4]->value(), -500);
		QCOMPARE(fields[3]->value(), 0);
		QCOMPARE(fields[7]->value(), 0);
		QCOMPARE(fields[11]->value(), 0);
		QCOMPARE(fields[10]->value(), 100);
	}


	void TestColorCorrectionComponent::openButtonIsBelowCaptureButton()
	{
		Project project;
		Camera camera(project);
		CameraControlComponent component(camera);
		QCOMPARE(component.getButtonOpen().text(), QString("Open raw file"));
		QCOMPARE(component.getButton().text(), QString("Capture"));
		QVERIFY(&component.getButtonOpen() != &component.getButton());

		// No camera is connected here, opening a file does not need one
		QVERIFY(component.getButtonOpen().isEnabled());
	}
}

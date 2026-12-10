#include "ColorCorrectionComponent.h"

#include <QtCore/QDateTime>
#include <QtCore/QSignalBlocker>


namespace Capture3
{

	ColorCorrectionComponent::ColorCorrectionComponent() :
		PanelTabComponent("Color Correction"),

		// Groups
		groupStages("Stages"),
		groupBalance("White Balance"),
		groupMatrix("Matrix"),
		groupReport("Quality (delta-E 2000)"),
		groupMessages("Messages"),

		// Switches
		checkboxMatrix("Matrix"),
		checkboxToneCurve("Tone curve"),

		// Labels
		labelExposureTitle("Exposure"),
		labelExposure(),
		labelGainRTitle("Gain R"),
		labelGainR(),
		labelGainGTitle("Gain G"),
		labelGainG(),
		labelGainBTitle("Gain B"),
		labelGainB(),

		// Tables
		tableMatrix(),
		tableReport(),

		// Source and messages
		labelSource(),
		labelMessages()
	{
		// Names, so the labels can be found and styled
		labelExposure.setObjectName("exposure");
		labelGainR.setObjectName("gainR");
		labelGainG.setObjectName("gainG");
		labelGainB.setObjectName("gainB");
		labelSource.setObjectName("source");
		labelMessages.setObjectName("messages");

		// Long lines wrap instead of widening the tab
		labelSource.setWordWrap(true);
		labelMessages.setWordWrap(true);
		labelSource.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
		labelMessages.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
		labelSource.setAlignment(Qt::AlignTop | Qt::AlignLeft);
		labelMessages.setAlignment(Qt::AlignTop | Qt::AlignLeft);

		// Matrix table
		tableMatrix.verticalHeader()->show();
		tableMatrix.verticalHeader()->setDefaultSectionSize(18);
		tableMatrix.horizontalHeader()->setDefaultSectionSize(55);
		tableMatrix.setColumnCount(3);
		tableMatrix.setRowCount(3);
		tableMatrix.setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
		tableMatrix.setHorizontalHeader(0, "R");
		tableMatrix.setHorizontalHeader(1, "G");
		tableMatrix.setHorizontalHeader(2, "B");
		tableMatrix.setVerticalHeader(0, "X");
		tableMatrix.setVerticalHeader(1, "Y");
		tableMatrix.setVerticalHeader(2, "Z");

		// Report table
		tableReport.verticalHeader()->show();
		tableReport.verticalHeader()->setDefaultSectionSize(18);
		tableReport.horizontalHeader()->setDefaultSectionSize(55);
		tableReport.setColumnCount(3);
		tableReport.setRowCount(3);
		tableReport.setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
		tableReport.setHorizontalHeader(0, "Before");
		tableReport.setHorizontalHeader(1, "After");
		tableReport.setHorizontalHeader(2, "Leave-1-out");
		tableReport.setVerticalHeader(0, "Mean");
		tableReport.setVerticalHeader(1, "Median");
		tableReport.setVerticalHeader(2, "Max");

		// Add items
		groupStages.addWidget(&checkboxMatrix, 0, 0);
		groupStages.addWidget(&checkboxToneCurve, 0, 1);
		groupBalance.addWidget(&labelExposureTitle, 0, 0);
		groupBalance.addWidget(&labelExposure, 0, 1);
		groupBalance.addWidget(&labelGainRTitle, 1, 0);
		groupBalance.addWidget(&labelGainR, 1, 1);
		groupBalance.addWidget(&labelGainGTitle, 2, 0);
		groupBalance.addWidget(&labelGainG, 2, 1);
		groupBalance.addWidget(&labelGainBTitle, 3, 0);
		groupBalance.addWidget(&labelGainB, 3, 1);
		groupMatrix.addWidget(&tableMatrix);
		groupReport.addWidget(&tableReport);
		groupReport.addWidget(&labelSource, 1, 0);
		groupMessages.addWidget(&labelMessages);
		addWidget(&groupStages);
		addWidget(&groupBalance);
		addWidget(&groupMatrix);
		addWidget(&groupReport);
		addWidget(&groupMessages);

		// Both stages on until the user switches them off
		checkboxMatrix.setChecked(true);
		checkboxToneCurve.setChecked(true);

		// Connect signals
		QObject::connect(&checkboxMatrix, &QCheckBox::toggled, this, &ColorCorrectionComponent::onMatrixToggled);
		QObject::connect(&checkboxToneCurve, &QCheckBox::toggled, this, &ColorCorrectionComponent::onToneCurveToggled);

		reset();
	}


	ColorCorrectionComponent::~ColorCorrectionComponent()
	{
		// Disconnect signals
		QObject::disconnect(&checkboxMatrix, nullptr, this, nullptr);
		QObject::disconnect(&checkboxToneCurve, nullptr, this, nullptr);
	}


	void ColorCorrectionComponent::show(const ColorCorrection &correction)
	{
		// Numbers, formatted independent of the locale
		labelExposure.setText(QString::fromUtf8("\xC3\x97 ") + QString::number(correction.exposure, 'f', 2));
		labelGainR.setText(QString::number(correction.gains[0], 'f', 2));
		labelGainG.setText(QString::number(correction.gains[1], 'f', 2));
		labelGainB.setText(QString::number(correction.gains[2], 'f', 2));

		// Matrix
		for (unsigned int row = 0; row < 3; row++) {
			for (unsigned int col = 0; col < 3; col++) {
				tableMatrix.addItem(row, col, correction.matrix[row * 3 + col], 4);
			}
		}

		// Report, the leave-one-out figures are only defined for mean and max
		const ColorCorrectionReport &report = correction.report;
		tableReport.addItem(0, 0, report.beforeMean, 1);
		tableReport.addItem(1, 0, report.beforeMedian, 1);
		tableReport.addItem(2, 0, report.beforeMax, 1);
		tableReport.addItem(0, 1, report.afterMean, 1);
		tableReport.addItem(1, 1, report.afterMedian, 1);
		tableReport.addItem(2, 1, report.afterMax, 1);
		tableReport.addItem(0, 2, report.leaveOneOutMean, 1);
		tableReport.addItem(1, 2, QString());
		tableReport.addItem(2, 2, report.leaveOneOutMax, 1);

		// Source
		const QDateTime created = QDateTime::fromString(correction.created, Qt::ISODate);
		const QString date = created.isValid() ? created.toString("yyyy-MM-dd") : correction.created;
		QString source = "Source: " + (correction.sourceFileName.isEmpty() ? QString("unknown") : correction.sourceFileName);
		if (!date.isEmpty()) {
			source += ", " + date;
		}
		labelSource.setText(source);

		// Enable the switches, keeping the user's choice
		updateSwitches(true);
	}


	void ColorCorrectionComponent::reset()
	{
		labelExposure.setText("-");
		labelGainR.setText("-");
		labelGainG.setText("-");
		labelGainB.setText("-");
		tableMatrix.clearContents();
		tableReport.clearContents();
		labelSource.setText("No correction");
		labelMessages.clear();
		updateSwitches(false);
	}


	void ColorCorrectionComponent::setMessages(const QStringList &messages)
	{
		labelMessages.setText(messages.join("\n"));
	}


	bool ColorCorrectionComponent::useMatrix() const
	{
		return checkboxMatrix.isChecked();
	}


	bool ColorCorrectionComponent::useToneCurve() const
	{
		return checkboxMatrix.isChecked() && checkboxToneCurve.isChecked();
	}


	void ColorCorrectionComponent::onMatrixToggled()
	{
		// Matrix off forces the tone curve off, matrix on makes it selectable again
		const bool matrix = checkboxMatrix.isChecked();
		{
			const QSignalBlocker blocker(&checkboxToneCurve);
			if (!matrix) {
				checkboxToneCurve.setChecked(false);
			}
		}
		checkboxToneCurve.setEnabled(matrix && checkboxMatrix.isEnabled());
		emit onStagesChanged();
	}


	void ColorCorrectionComponent::onToneCurveToggled()
	{
		emit onStagesChanged();
	}


	void ColorCorrectionComponent::updateSwitches(const bool enabled)
	{
		// Only the enabled state changes, the checked state is the user's. The tone curve
		// stays disabled while the matrix is off.
		checkboxMatrix.setEnabled(enabled);
		checkboxToneCurve.setEnabled(enabled && checkboxMatrix.isChecked());
	}
}

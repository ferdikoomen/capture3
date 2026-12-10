#include "TestColorCorrectionFile.h"

#include <cstring>

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QTemporaryDir>

#include "TestHelpers.h"
#include "../src/constants/ColorCorrectionConstants.h"
#include "../src/engine/objects/colorChart/ColorChart.h"
#include "../src/engine/objects/colorCorrection/ColorCorrection.h"
#include "../src/utils/ColorCorrectionSolverUtils.h"


namespace Capture3
{

	namespace
	{
		bool sameBits(const double a, const double b)
		{
			return std::memcmp(&a, &b, sizeof(double)) == 0;
		}

		bool sameCorrection(const ColorCorrection &a, const ColorCorrection &b)
		{
			if (!sameBits(a.exposure, b.exposure) || a.toneCurve.size() != b.toneCurve.size()) {
				return false;
			}
			for (int i = 0; i < 3; i++) {
				if (!sameBits(a.gains[i], b.gains[i])) {
					return false;
				}
			}
			for (int i = 0; i < 9; i++) {
				if (!sameBits(a.matrix[i], b.matrix[i])) {
					return false;
				}
			}
			for (size_t i = 0; i < a.toneCurve.size(); i++) {
				if (!sameBits(a.toneCurve[i], b.toneCurve[i])) {
					return false;
				}
			}
			const ColorCorrectionReport &x = a.report;
			const ColorCorrectionReport &y = b.report;
			return sameBits(x.beforeMean, y.beforeMean) && sameBits(x.beforeMedian, y.beforeMedian) &&
				sameBits(x.beforeMax, y.beforeMax) && sameBits(x.afterMean, y.afterMean) &&
				sameBits(x.afterMedian, y.afterMedian) && sameBits(x.afterMax, y.afterMax) &&
				sameBits(x.leaveOneOutMean, y.leaveOneOutMean) && sameBits(x.leaveOneOutMax, y.leaveOneOutMax) &&
				sameBits(x.lightingSpreadWhite, y.lightingSpreadWhite) &&
				sameBits(x.lightingSpreadGrey, y.lightingSpreadGrey) &&
				x.excluded == y.excluded && a.sourceFileName == b.sourceFileName && a.created == b.created &&
				sameBits(a.sourceAperture, b.sourceAperture) && sameBits(a.sourceShutterSpeed, b.sourceShutterSpeed) &&
				sameBits(a.sourceIso, b.sourceIso);
		}

		ColorCorrection makeSolvedCorrection()
		{
			ColorChart reference, detected;
			makeSyntheticChart(reference, detected, TEST_MATRIX, TEST_GAINS, TEST_EXPOSURE);
			ColorCorrectionResult result = solveColorCorrection(reference, detected);
			ColorCorrection correction = result.correction;
			correction.sourceFileName = "DSC_0001.NEF";
			correction.created = "2026-12-10T14:03:00";
			correction.sourceAperture = 8.0;
			correction.sourceShutterSpeed = 0.008;
			correction.sourceIso = 100;
			correction.report.excluded = QStringList() << "A1" << "M9";
			return correction;
		}

		QByteArray readAll(const QString &path)
		{
			QFile file(path);
			return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
		}

		void writeAll(const QString &path, const QByteArray &data)
		{
			QFile file(path);
			if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
				file.write(data);
			}
		}
	}


	void TestColorCorrectionFile::roundTripAppliesIdentically()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath("color-correction.json");

		const ColorCorrection saved = makeSolvedCorrection();
		QVERIFY(saved.save(path));

		ColorCorrection loaded;
		QString error;
		QVERIFY2(loaded.load(path, error), qPrintable(error));
		QVERIFY(error.isEmpty());

		const double colors[5][3] = {
			{0.01, 0.02, 0.03}, {0.2, 0.4, 0.1}, {0.5, 0.5, 0.5}, {0.9, 0.3, 0.7}, {0.123456789, 0.987654321, 0.0001}
		};
		for (const auto &color : colors) {
			for (int useMatrix = 0; useMatrix < 2; useMatrix++) {
				for (int useToneCurve = 0; useToneCurve < 2; useToneCurve++) {
					double a[3], b[3];
					saved.apply(color, a, useMatrix, useToneCurve);
					loaded.apply(color, b, useMatrix, useToneCurve);
					for (int c = 0; c < 3; c++) {
						QVERIFY(sameBits(a[c], b[c]));
					}
				}
			}
		}

		QVERIFY(sameCorrection(saved, loaded));
		QCOMPARE(loaded.report.excluded, saved.report.excluded);
		QCOMPARE(loaded.sourceFileName, QString("DSC_0001.NEF"));
		QCOMPARE(loaded.created, QString("2026-12-10T14:03:00"));
	}


	void TestColorCorrectionFile::doublesSurviveTheFileExactly()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath("color-correction.json");

		// Values that need all 17 significant digits
		ColorCorrection awkward;
		awkward.exposure = 0.1 + 0.2;
		awkward.gains[0] = 1.0 / 3.0;
		awkward.gains[2] = 2.0 / 3.0;
		awkward.matrix[4] = 1.0e-300;
		awkward.matrix[5] = -123456789.12345678;
		awkward.toneCurve[181] = 0.7071067811865476; // between samples 180 and 182, so the curve stays non-decreasing
		awkward.report.afterMean = 4.9e-324;
		awkward.sourceShutterSpeed = 1.0 / 125.0;
		QVERIFY(awkward.save(path));

		ColorCorrection loaded;
		QString error;
		QVERIFY2(loaded.load(path, error), qPrintable(error));
		QVERIFY(sameCorrection(awkward, loaded));
	}


	void TestColorCorrectionFile::saveCreatesMissingFolder()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath("nested/folder/color-correction.json");
		QVERIFY(ColorCorrection().save(path));
		QVERIFY(QFile::exists(path));
	}


	void TestColorCorrectionFile::saveFailsOnUnwritablePath()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		// A folder exists where the file should go
		QVERIFY(QDir(dir.path()).mkdir("color-correction.json"));
		QVERIFY(!ColorCorrection().save(dir.filePath("color-correction.json")));
	}


	void TestColorCorrectionFile::defaultFilePathNamesTheFile()
	{
		QVERIFY(ColorCorrection::defaultFilePath().endsWith("/color-correction.json"));
	}


	void TestColorCorrectionFile::missingFileIsNotAnError()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		ColorCorrection correction;
		QString error;
		QVERIFY(!correction.load(dir.filePath("does-not-exist.json"), error));
		QVERIFY(error.isEmpty());
	}


	void TestColorCorrectionFile::damagedFilesAreRejected_data()
	{
		QTest::addColumn<QString>("kind");
		QTest::newRow("truncated JSON") << "truncated";
		QTest::newRow("version 2") << "version";
		QTest::newRow("gains with 2 entries") << "gains";
		QTest::newRow("matrix with 8 entries") << "matrix8";
		QTest::newRow("toneCurve with 255 entries") << "tone255";
		QTest::newRow("toneCurve with 257 entries") << "tone257";
		QTest::newRow("matrix containing a string") << "matrixString";
		QTest::newRow("matrix containing null") << "matrixNull";
		QTest::newRow("toneCurve containing null") << "toneNull";
		QTest::newRow("exposure missing") << "exposure";
		QTest::newRow("exposure a string") << "exposureString";
		QTest::newRow("exposure 0") << "exposureZero";
		QTest::newRow("exposure negative") << "exposureNegative";
		QTest::newRow("gain 0") << "gainZero";
		QTest::newRow("gain negative") << "gainNegative";
		QTest::newRow("toneCurve not starting at 0") << "toneStart";
		QTest::newRow("toneCurve decreasing") << "toneDecreasing";
		QTest::newRow("version missing") << "versionMissing";
		QTest::newRow("not an object") << "array";
		QTest::newRow("empty file") << "empty";
	}


	void TestColorCorrectionFile::damagedFilesAreRejected()
	{
		QFETCH(QString, kind);

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString goodPath = dir.filePath("good.json");
		QVERIFY(makeSolvedCorrection().save(goodPath));
		const QByteArray good = readAll(goodPath);
		QJsonObject root = QJsonDocument::fromJson(good).object();
		QVERIFY(!root.isEmpty());

		QByteArray data;
		if (kind == "truncated") {
			data = good.left(good.size() / 2);
		} else if (kind == "array") {
			data = "[1, 2, 3]";
		} else if (kind == "empty") {
			data = "";
		} else {
			if (kind == "version") {
				root["version"] = 2;
			} else if (kind == "versionMissing") {
				root.remove("version");
			} else if (kind == "gains") {
				root["gains"] = QJsonArray{1.0, 1.0};
			} else if (kind == "matrix8") {
				QJsonArray matrix = root["matrix"].toArray();
				matrix.removeLast();
				root["matrix"] = matrix;
			} else if (kind == "tone255" || kind == "tone257") {
				QJsonArray curve = root["toneCurve"].toArray();
				if (kind == "tone255") {
					curve.removeLast();
				} else {
					curve.append(1.0);
				}
				root["toneCurve"] = curve;
			} else if (kind == "matrixString") {
				QJsonArray matrix = root["matrix"].toArray();
				matrix[3] = "0.5";
				root["matrix"] = matrix;
			} else if (kind == "matrixNull") {
				QJsonArray matrix = root["matrix"].toArray();
				matrix[3] = QJsonValue::Null;
				root["matrix"] = matrix;
			} else if (kind == "toneNull") {
				QJsonArray curve = root["toneCurve"].toArray();
				curve[100] = QJsonValue::Null;
				root["toneCurve"] = curve;
			} else if (kind == "exposure") {
				root.remove("exposure");
			} else if (kind == "exposureString") {
				root["exposure"] = "1.0";
			} else if (kind == "exposureZero") {
				root["exposure"] = 0.0;
			} else if (kind == "exposureNegative") {
				root["exposure"] = -1.0;
			} else if (kind == "gainZero" || kind == "gainNegative") {
				QJsonArray gains = root["gains"].toArray();
				gains[2] = kind == "gainZero" ? 0.0 : -1.5;
				root["gains"] = gains;
			} else if (kind == "toneStart") {
				QJsonArray curve = root["toneCurve"].toArray();
				curve[0] = 0.001;
				root["toneCurve"] = curve;
			} else if (kind == "toneDecreasing") {
				QJsonArray curve = root["toneCurve"].toArray();
				curve[100] = curve[99].toDouble() - 0.01;
				root["toneCurve"] = curve;
			}
			data = QJsonDocument(root).toJson();
		}

		const QString path = dir.filePath("damaged.json");
		writeAll(path, data);

		// Start from a non-default object to prove it is left untouched
		ColorCorrection correction;
		correction.exposure = 3.5;
		correction.sourceFileName = "untouched.NEF";
		const ColorCorrection before = correction;

		QString error;
		QVERIFY(!correction.load(path, error));
		QVERIFY(!error.isEmpty());
		QVERIFY(sameCorrection(correction, before));

		// And equal to a default object when it started as one
		ColorCorrection fresh;
		QVERIFY(!fresh.load(path, error));
		QVERIFY(sameCorrection(fresh, ColorCorrection()));
	}
}

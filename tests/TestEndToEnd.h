#ifndef CAPTURE3_TEST_END_TO_END_H
#define CAPTURE3_TEST_END_TO_END_H

#include <QObject>
#include <QtTest>


namespace Capture3
{
	class TestEndToEnd final : public QObject
	{
		Q_OBJECT

		private slots:

			void testFileProducesAcceptedCorrection();
	};
}

#endif // CAPTURE3_TEST_END_TO_END_H

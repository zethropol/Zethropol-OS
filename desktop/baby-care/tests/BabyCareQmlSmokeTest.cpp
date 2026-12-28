#include "BabyCareEngine.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class BabyCareQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void testMainQmlLoadsWithoutErrors()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        BabyCareEngine babyCare(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("BabyCare"), &babyCare);

        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs) {
                warnings << e.toString();
            }
        });

        engine.load(QUrl::fromLocalFile(QStringLiteral(BABYCARE_QML_MAIN)));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
        QObject *rootObj = engine.rootObjects().first();
        QCOMPARE(rootObj->objectName(), QStringLiteral("babyCareMainWindow"));
        QObject *overviewCol = rootObj->findChild<QObject *>(QStringLiteral("overviewColumn"));
        QVERIFY(overviewCol != nullptr);
        QVERIFY2(overviewCol->property("width").toReal() > 600.0,
                 qPrintable(QStringLiteral("overviewColumn collapsed: width=%1").arg(overviewCol->property("width").toReal())));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(BabyCareQmlSmokeTest)
#include "BabyCareQmlSmokeTest.moc"

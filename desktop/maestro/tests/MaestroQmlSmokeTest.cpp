#include "MaestroEngine.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class MaestroQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void testMainQmlLoadsCleanlyWithValidWidth()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("ZethropolMaestro"));

        QTemporaryDir dir;
        QTemporaryDir eco;
        QVERIFY(dir.isValid() && eco.isValid());

        MaestroEngine maestro(dir.path(), eco.path());
        maestro.setDesktopNotificationsEnabled(false);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("Maestro"), &maestro);

        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs) {
                warnings << e.toString();
            }
        });

        engine.load(QUrl::fromLocalFile(QStringLiteral(MAESTRO_QML_MAIN)));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
        QObject *rootObj = engine.rootObjects().first();
        QCOMPARE(rootObj->objectName(), QStringLiteral("maestroMainWindow"));
        QObject *tabCol = rootObj->findChild<QObject *>(QStringLiteral("coachColumn"));
        QVERIFY(tabCol != nullptr);
        QVERIFY2(tabCol->property("width").toReal() > 600.0,
                 qPrintable(QStringLiteral("coachColumn collapsed: width=%1").arg(tabCol->property("width").toReal())));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(MaestroQmlSmokeTest)
#include "MaestroQmlSmokeTest.moc"

#include "ScentLabEngine.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class ScentLabQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void testMainQmlLoadsCleanlyWithValidWidth()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("ZethropolScentLab"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ScentLabEngine scentLab(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ScentLab"), &scentLab);

        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs) {
                warnings << e.toString();
            }
        });

        engine.load(QUrl::fromLocalFile(QStringLiteral(SCENTLAB_QML_MAIN)));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
        QObject *rootObj = engine.rootObjects().first();
        QCOMPARE(rootObj->objectName(), QStringLiteral("scentLabMainWindow"));
        QObject *tabCol = rootObj->findChild<QObject *>(QStringLiteral("stylistTabColumn"));
        QVERIFY(tabCol != nullptr);
        QVERIFY2(tabCol->property("width").toReal() > 600.0,
                 qPrintable(QStringLiteral("stylistTabColumn collapsed: width=%1").arg(tabCol->property("width").toReal())));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(ScentLabQmlSmokeTest)
#include "ScentLabQmlSmokeTest.moc"

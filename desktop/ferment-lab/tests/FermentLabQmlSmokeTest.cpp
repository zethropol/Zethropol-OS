#include "FermentLabEngine.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class FermentLabQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void testMainQmlLoadsCleanlyWithValidWidth()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol OS"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("Zethropol FermentLab"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FermentLabEngine fermentLab(dir.path());
        fermentLab.setDesktopNotificationsEnabled(false);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("FermentLab"), &fermentLab);

        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs) {
                warnings << e.toString();
            }
        });

        engine.load(QUrl::fromLocalFile(QStringLiteral(FERMENTLAB_QML_MAIN)));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
        QObject *rootObj = engine.rootObjects().first();
        QCOMPARE(rootObj->objectName(), QStringLiteral("fermentLabMainWindow"));
        QObject *tabCol = rootObj->findChild<QObject *>(QStringLiteral("activeTabColumn"));
        QVERIFY(tabCol != nullptr);
        QVERIFY2(tabCol->property("width").toReal() > 600.0,
                 qPrintable(QStringLiteral("activeTabColumn collapsed: width=%1").arg(tabCol->property("width").toReal())));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(FermentLabQmlSmokeTest)
#include "FermentLabQmlSmokeTest.moc"

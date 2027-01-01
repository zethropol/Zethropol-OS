#include "ReadSpaceEngine.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class ReadSpaceQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void testMainQmlLoadsCleanlyWithValidWidth()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("ZethropolReadSpace"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ReadSpaceEngine readSpace(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("ReadSpace"), &readSpace);

        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs) {
                warnings << e.toString();
            }
        });

        engine.load(QUrl::fromLocalFile(QStringLiteral(READSPACE_QML_MAIN)));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
        QObject *rootObj = engine.rootObjects().first();
        QCOMPARE(rootObj->objectName(), QStringLiteral("readSpaceMainWindow"));
        QObject *tabCol = rootObj->findChild<QObject *>(QStringLiteral("readingDeskColumn"));
        QVERIFY(tabCol != nullptr);
        QVERIFY2(tabCol->property("width").toReal() > 600.0,
                 qPrintable(QStringLiteral("readingDeskColumn collapsed: width=%1").arg(tabCol->property("width").toReal())));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(ReadSpaceQmlSmokeTest)
#include "ReadSpaceQmlSmokeTest.moc"

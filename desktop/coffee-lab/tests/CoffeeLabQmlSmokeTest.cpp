#include "CoffeeLabEngine.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

class CoffeeLabQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void testMainQmlLoadsCleanlyWithValidWidth()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol OS"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("Zethropol CoffeeLab Test"));
        QQuickStyle::setStyle(QStringLiteral("Basic"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        CoffeeLabEngine coffeeLab(dir.path());
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("CoffeeLab"), &coffeeLab);

        QStringList warnings;
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, this, [&](const QList<QQmlError> &errs) {
            for (const auto &e : errs) {
                warnings << e.toString();
            }
        });

        engine.load(QUrl::fromLocalFile(QStringLiteral(COFFEELAB_QML_MAIN)));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
        QObject *rootObj = engine.rootObjects().first();
        QCOMPARE(rootObj->objectName(), QStringLiteral("coffeeLabMainWindow"));
        QObject *studioCol = rootObj->findChild<QObject *>(QStringLiteral("brewStudioColumn"));
        QVERIFY(studioCol != nullptr);
        QVERIFY2(studioCol->property("width").toReal() > 600.0,
                 qPrintable(QStringLiteral("brewStudioColumn collapsed: width=%1").arg(studioCol->property("width").toReal())));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(CoffeeLabQmlSmokeTest)
#include "CoffeeLabQmlSmokeTest.moc"

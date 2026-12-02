#include "WidgetScalingController.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::scaling;

namespace {

QQuickItem *findVisualItemByObjectName(QQuickItem *root, const QString &name)
{
    if (!root) return nullptr;
    if (root->objectName() == name) return root;
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *found = findVisualItemByObjectName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

void clickItem(QQuickWindow *win, QQuickItem *item)
{
    QVERIFY(win != nullptr);
    QVERIFY(item != nullptr);
    const QPointF pt = item->mapToScene(QPointF(item->width() * 0.5, item->height() * 0.5));
    QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, pt.toPoint());
    QCoreApplication::processEvents();
}

} // namespace

class WidgetScalingQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void qmlLoadsSwitchesProfilesAndSimulates768p()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        WidgetScalingController ctrl(tempDir.path());
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("ScalingBridge"), &ctrl);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/WidgetScaling/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *sim1366 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("sim1366Button"));
        QQuickItem *sim1920 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("sim1920Button"));
        QQuickItem *btnCompact = findVisualItemByObjectName(win->contentItem(), QStringLiteral("profileCompactButton"));
        QQuickItem *btnStandard = findVisualItemByObjectName(win->contentItem(), QStringLiteral("profileStandardButton"));
        QQuickItem *btnAuto = findVisualItemByObjectName(win->contentItem(), QStringLiteral("profileAutoButton"));
        QVERIFY(sim1366 && sim1920 && btnCompact && btnStandard && btnAuto);

        clickItem(win, sim1366);
        QCOMPARE(ctrl.screenWidth(), 1366);
        QCOMPARE(ctrl.screenHeight(), 768);
        QVERIFY(ctrl.isCompact());

        clickItem(win, sim1920);
        QCOMPARE(ctrl.screenWidth(), 1920);
        QCOMPARE(ctrl.screenHeight(), 1080);
        QVERIFY(!ctrl.isCompact());

        clickItem(win, btnCompact);
        QCOMPARE(ctrl.profile(), QStringLiteral("compact"));
        QVERIFY(ctrl.isCompact());

        clickItem(win, btnStandard);
        QCOMPARE(ctrl.profile(), QStringLiteral("standard"));
        QVERIFY(!ctrl.isCompact());

        clickItem(win, btnAuto);
        QCOMPARE(ctrl.profile(), QStringLiteral("auto"));
    }
};

QTEST_MAIN(WidgetScalingQmlSmokeTest)
#include "WidgetScalingQmlSmokeTest.moc"

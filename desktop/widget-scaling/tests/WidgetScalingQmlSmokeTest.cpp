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

    void qmlLoadsAndScalesByContainerBoxes()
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

        QQuickItem *btnSmall = findVisualItemByObjectName(win->contentItem(), QStringLiteral("boxSmallButton"));
        QQuickItem *btnMedium = findVisualItemByObjectName(win->contentItem(), QStringLiteral("boxMediumButton"));
        QQuickItem *btnLarge = findVisualItemByObjectName(win->contentItem(), QStringLiteral("boxLargeButton"));
        QQuickItem *btnScale120 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("scale120Button"));
        QQuickItem *btnAutoFit = findVisualItemByObjectName(win->contentItem(), QStringLiteral("toggleAutoFitButton"));
        QVERIFY(btnSmall && btnMedium && btnLarge && btnScale120 && btnAutoFit);

        clickItem(win, btnSmall);
        const double smallScale = ctrl.effectiveScale();

        clickItem(win, btnMedium);
        const double mediumScale = ctrl.effectiveScale();

        clickItem(win, btnLarge);
        const double largeScale = ctrl.effectiveScale();

        QVERIFY(smallScale < mediumScale);
        QVERIFY(mediumScale < largeScale);

        clickItem(win, btnAutoFit);
        QVERIFY(!ctrl.autoFit());

        clickItem(win, btnScale120);
        QCOMPARE(ctrl.userScaleMultiplier(), 1.20);
        QCOMPARE(ctrl.effectiveScale(), 1.20);
    }
};

QTEST_MAIN(WidgetScalingQmlSmokeTest)
#include "WidgetScalingQmlSmokeTest.moc"

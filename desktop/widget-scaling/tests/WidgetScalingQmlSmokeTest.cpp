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
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol OS"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("Zethropol Widget Scaling"));
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void qmlLoadsAndApplies40PercentAndTextScale()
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

        QQuickItem *btnAutoFit = findVisualItemByObjectName(win->contentItem(), QStringLiteral("toggleAutoFitButton"));
        QQuickItem *btn40 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("scale040Button"));
        QQuickItem *btn50 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("scale050Button"));
        QQuickItem *btn100 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("scale100Button"));
        QQuickItem *btnText50 = findVisualItemByObjectName(win->contentItem(), QStringLiteral("textScale050Button"));
        QQuickItem *statusLabel = findVisualItemByObjectName(win->contentItem(), QStringLiteral("widgetScalingStatusLabel"));
        QVERIFY(btnAutoFit && btn40 && btn50 && btn100 && btnText50 && statusLabel);

        clickItem(win, btnAutoFit);
        QVERIFY(!ctrl.autoFit());

        clickItem(win, btn100);
        QCOMPARE(ctrl.effectiveScale(), 1.00);
        const qreal btn100ImplicitH = btn100->implicitHeight();
        const int font100Px = statusLabel->property("font").value<QFont>().pixelSize();

        clickItem(win, btn40);
        QCOMPARE(ctrl.userScaleMultiplier(), 0.40);
        QCOMPARE(ctrl.effectiveScale(), 0.40);
        const qreal btn40ImplicitH = btn100->implicitHeight();
        const int font40Px = statusLabel->property("font").value<QFont>().pixelSize();

        // Inner buttons and text elements must shrink proportionally at 40% vs 100%
        QVERIFY2(btn40ImplicitH < btn100ImplicitH,
                 qPrintable(QStringLiteral("Inner button did not shrink: 40%%=%1 vs 100%%=%2")
                                .arg(btn40ImplicitH).arg(btn100ImplicitH)));
        QVERIFY2(font40Px < font100Px,
                 qPrintable(QStringLiteral("Inner text did not shrink: 40%%=%1 vs 100%%=%2")
                                .arg(font40Px).arg(font100Px)));
        QVERIFY(btn100->width() <= win->width());
        QVERIFY(statusLabel->width() <= win->width());

        clickItem(win, btn50);
        QCOMPARE(ctrl.userScaleMultiplier(), 0.50);
        QCOMPARE(ctrl.effectiveScale(), 0.50);

        clickItem(win, btnText50);
        QCOMPARE(ctrl.textScale(), 0.50);
    }
};

QTEST_MAIN(WidgetScalingQmlSmokeTest)
#include "WidgetScalingQmlSmokeTest.moc"

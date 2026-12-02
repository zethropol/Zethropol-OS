#include "WindowGlowController.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::windowglow;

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

class WindowGlowQmlSmokeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    void qmlLoadsSwitchesModesAndPersists()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        WindowGlowController ctrl(tempDir.path());
        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("GlowBridge"), &ctrl);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/WindowGlow/qml/Main.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected QML warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        QQuickItem *toggleBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("glowToggleButton"));
        QQuickItem *staticBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("modeStaticButton"));
        QQuickItem *flowBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("modeFlowButton"));
        QQuickItem *fsDimBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("fsDimButton"));
        QQuickItem *emeraldBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("presetEmeraldButton"));
        QQuickItem *primaryInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("primaryColorInput"));
        QQuickItem *secondaryInput = findVisualItemByObjectName(win->contentItem(), QStringLiteral("secondaryColorInput"));
        QQuickItem *applyColorBtn = findVisualItemByObjectName(win->contentItem(), QStringLiteral("applyCustomColorButton"));
        QVERIFY(toggleBtn && staticBtn && flowBtn && fsDimBtn && emeraldBtn && primaryInput && secondaryInput && applyColorBtn);

        clickItem(win, emeraldBtn);
        QCOMPARE(ctrl.primaryColor(), QStringLiteral("#00E676"));

        primaryInput->setProperty("text", QStringLiteral("#FF1744"));
        secondaryInput->setProperty("text", QStringLiteral("#FFB300"));
        QCoreApplication::processEvents();
        clickItem(win, applyColorBtn);
        QCOMPARE(ctrl.primaryColor(), QStringLiteral("#FF1744"));
        QCOMPARE(ctrl.secondaryColor(), QStringLiteral("#FFB300"));

        clickItem(win, staticBtn);
        QCOMPARE(ctrl.mode(), QStringLiteral("static"));

        clickItem(win, flowBtn);
        QCOMPARE(ctrl.mode(), QStringLiteral("flow"));

        clickItem(win, fsDimBtn);
        QCOMPARE(ctrl.fullscreenPolicy(), QStringLiteral("dim"));

        clickItem(win, toggleBtn);
        QCOMPARE(ctrl.enabled(), false);

        clickItem(win, toggleBtn);
        QCOMPARE(ctrl.enabled(), true);
    }
};

QTEST_MAIN(WindowGlowQmlSmokeTest)
#include "WindowGlowQmlSmokeTest.moc"

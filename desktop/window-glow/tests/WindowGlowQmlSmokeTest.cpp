#include "OverlayStateModel.h"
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
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol OS"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("Zethropol Window Multi Effect"));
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

    void overlayQmlRendersActiveGeometryAndHidesOnFullscreen()
    {
        static QStringList capturedLogs;
        capturedLogs.clear();
        const QtMessageHandler prevHandler = qInstallMessageHandler(
            [](QtMsgType, const QMessageLogContext &, const QString &msg) {
                capturedLogs.append(msg);
            });

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        WindowGlowController ctrl(tempDir.path());
        QVERIFY(ctrl.setPrimaryColor(QStringLiteral("#00E5FF")));
        QVERIFY(ctrl.setThicknessPx(5));

        OverlayStateModel overlay(tempDir.path());
        overlay.setScreenSize(1920, 1080);

        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("OverlayState"), &overlay);
        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/WindowGlow/qml/Overlay.qml")));

        QVERIFY2(!engine.rootObjects().isEmpty(), "Overlay.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(),
                 qPrintable(QStringLiteral("Unexpected Overlay.qml warnings: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);

        // Must start hidden so daemon_main can attach LayerShellQt before the single show()
        QCOMPARE(win->isVisible(), false);
        win->setGeometry(0, 0, 1920, 1080);
        win->show();
        QCoreApplication::processEvents();
        QCOMPARE(win->isVisible(), true);

        QQuickItem *frame = findVisualItemByObjectName(win->contentItem(), QStringLiteral("windowGlowActiveFrame"));
        QVERIFY(frame != nullptr);
        QCOMPARE(frame->isVisible(), false);

        // Update active window geometry in-place (no close/re-show)
        overlay.updateActiveWindow(200, 140, 800, 500, false, false, false);
        QCoreApplication::processEvents();
        QCOMPARE(frame->isVisible(), true);
        QVERIFY(frame->width() > 800);
        QVERIFY(frame->height() > 500);

        // Live color change in-place
        QVERIFY(ctrl.setPrimaryColor(QStringLiteral("#00E676")));
        overlay.reloadConfig();
        QCoreApplication::processEvents();
        QCOMPARE(overlay.primaryColor(), QStringLiteral("#00E676"));

        // Fullscreen hides the visual frame while keeping overlay window alive
        overlay.updateActiveWindow(0, 0, 1920, 1080, true, false, false);
        QCoreApplication::processEvents();
        QCOMPARE(frame->isVisible(), false);
        QCOMPARE(win->isVisible(), true);

        qInstallMessageHandler(prevHandler);
        for (const QString &line : capturedLogs) {
            QVERIFY2(!line.contains(QStringLiteral("already has a shell integration"), Qt::CaseInsensitive),
                     qPrintable(QStringLiteral("Unexpected shell integration warning: %1").arg(line)));
        }
    }
};

QTEST_MAIN(WindowGlowQmlSmokeTest)
#include "WindowGlowQmlSmokeTest.moc"

#include "OverlayStateModel.h"

#include <LayerShellQt/Window>

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QRegion>
#include <QScreen>
#include <QSurfaceFormat>

int main(int argc, char *argv[])
{
    const bool isOffscreen = qEnvironmentVariable("QT_QPA_PLATFORM") == QStringLiteral("offscreen");
    const bool isWayland = !isOffscreen
        && (!qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
            || qEnvironmentVariable("XDG_SESSION_TYPE") == QStringLiteral("wayland"));

    QSurfaceFormat fmt = QSurfaceFormat::defaultFormat();
    fmt.setAlphaBufferSize(8);
    QSurfaceFormat::setDefaultFormat(fmt);

    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-window-glow-daemon"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Zethropol OS Transparent Click-Through Window Glow Overlay Daemon"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption configDirOpt(QStringLiteral("config-dir"), QStringLiteral("Yapılandırma dizini"), QStringLiteral("dir"));
    parser.addOption(configDirOpt);
    parser.process(app);

    zethropol::windowglow::OverlayStateModel overlayState(parser.value(configDirOpt));
    if (QScreen *scr = QGuiApplication::primaryScreen()) {
        overlayState.setScreenSize(scr->size().width(), scr->size().height());
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        bus.registerService(QStringLiteral("org.zethropol.WindowGlow"));
        bus.registerObject(QStringLiteral("/WindowGlow"),
                           &overlayState,
                           QDBusConnection::ExportScriptableSlots);
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("OverlayState"), &overlayState);
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Zethropol.WindowGlowOverlay"), QStringLiteral("Overlay"));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (win) {
        // Guard: if a platform surface/shell integration already exists, close first before attaching LayerShellQt
        if (win->isVisible() || win->handle() != nullptr) {
            win->close();
        }

        win->setColor(Qt::transparent);
        win->setFlags(Qt::FramelessWindowHint
                      | Qt::WindowTransparentForInput
                      | Qt::WindowStaysOnTopHint
                      | Qt::WindowDoesNotAcceptFocus
                      | Qt::Tool);
        // Empty input mask guarantees 100% click-through on X11 and Wayland
        win->setMask(QRegion(0, 0, 0, 0));

        if (isWayland) {
            if (auto *lsWin = LayerShellQt::Window::get(win)) {
                lsWin->setLayer(LayerShellQt::Window::LayerOverlay);
                lsWin->setAnchors(LayerShellQt::Window::Anchors(
                    LayerShellQt::Window::AnchorTop
                    | LayerShellQt::Window::AnchorBottom
                    | LayerShellQt::Window::AnchorLeft
                    | LayerShellQt::Window::AnchorRight));
                lsWin->setExclusiveZone(-1);
                lsWin->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
                lsWin->setScope(QStringLiteral("zethropol-window-glow"));
            }
        } else if (QScreen *scr = QGuiApplication::primaryScreen()) {
            win->setGeometry(scr->geometry());
        }

        // Single show() for the entire lifetime; all geometry/color/visibility updates happen in-place via OverlayState
        win->show();
    }

    return app.exec();
}

#include "SpeedTestController.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("zethropol-speedtest"));
    app.setApplicationDisplayName(QStringLiteral("Zethropol Hız Testi"));
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setDesktopFileName(QStringLiteral("zethropol-speedtest"));
    app.setWindowIcon(QIcon::fromTheme(
        QStringLiteral("zethropol-speedtest"),
        QIcon(QStringLiteral(":/speedtest/icons/zethropol-speedtest.png"))));

    zethropol::speedtest::SpeedTestController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("speedController"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/speedtest/qml/MainWindow.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    return app.exec();
}

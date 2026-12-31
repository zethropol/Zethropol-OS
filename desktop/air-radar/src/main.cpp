#include "AirRadarModel.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setOrganizationDomain(QStringLiteral("zethropol.org"));
    app.setApplicationName(QStringLiteral("zethropol-air-radar"));
    app.setApplicationDisplayName(QStringLiteral("Zethropol Air Radar"));
    app.setWindowIcon(QIcon(QStringLiteral(":/air-radar/data/zethropol-air-radar.png")));

    // Inherit active KDE Plasma 6 / system palette automatically (Neon Navy, Amber Night, etc.)
    zethropol::airradar::AirRadarModel model;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("AirRadar"), &model);
    engine.loadFromModule(QStringLiteral("Zethropol.AirRadar"), QStringLiteral("Main"));

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}

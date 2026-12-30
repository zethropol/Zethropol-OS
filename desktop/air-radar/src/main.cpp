#include "AirRadarModel.h"

#include <QColor>
#include <QGuiApplication>
#include <QIcon>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setApplicationName(QStringLiteral("zethropol-air-radar"));
    app.setApplicationDisplayName(QStringLiteral("Zethropol Air Radar"));
    app.setWindowIcon(QIcon(QStringLiteral(":/air-radar/data/zethropol-air-radar.png")));

    // Fixed Orbit Chrome – Neon Navy palette independent of KDE system theme
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(QStringLiteral("#050A18")));
    pal.setColor(QPalette::WindowText, QColor(QStringLiteral("#E8F1FF")));
    pal.setColor(QPalette::Base, QColor(QStringLiteral("#0B132B")));
    pal.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#111D3E")));
    pal.setColor(QPalette::Text, QColor(QStringLiteral("#E8F1FF")));
    pal.setColor(QPalette::Button, QColor(QStringLiteral("#111D3E")));
    pal.setColor(QPalette::ButtonText, QColor(QStringLiteral("#E8F1FF")));
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#00E5FF")));
    pal.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#050A18")));
    app.setPalette(pal);

    zethropol::airradar::AirRadarModel model;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("AirRadar"), &model);
    engine.loadFromModule(QStringLiteral("Zethropol.AirRadar"), QStringLiteral("Main"));

    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}

#include "HubModel.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[]) {
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setApplicationName(QStringLiteral("Zethropol Hub"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));

    zethropol::hub::HubModel hubModel;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("hubModel"), &hubModel);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Zethropol.Hub"), QStringLiteral("Main"));
    return app.exec();
}

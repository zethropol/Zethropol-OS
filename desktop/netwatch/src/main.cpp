#include "NetWatchClient.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol NetWatch"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));

    NetWatchClient client;
    client.refresh();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("NetWatch"), &client);
    engine.load(QUrl(QStringLiteral("qrc:/Zethropol/NetWatch/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

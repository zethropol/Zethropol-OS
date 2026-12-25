#include "GardenEngine.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol Garden"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));

    GardenEngine garden;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("Garden"), &garden);
    engine.load(QUrl(QStringLiteral("qrc:/Zethropol/Garden/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

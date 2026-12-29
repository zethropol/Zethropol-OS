#include "MaestroEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol Maestro"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-maestro.png")));

    MaestroEngine engineObj;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("Maestro"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/Maestro/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

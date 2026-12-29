#include "ReadSpaceEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol ReadSpace"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-read-space.png")));

    ReadSpaceEngine engineObj;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("ReadSpace"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/ReadSpace/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

#include "CraftBookEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol CraftBook"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-craft-book.png")));

    CraftBookEngine engineObj;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("CraftBook"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/CraftBook/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

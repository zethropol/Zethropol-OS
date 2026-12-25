#include "RecipeBookEngine.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol RecipeBook"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));

    RecipeBookEngine book;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("RecipeBook"), &book);
    engine.load(QUrl(QStringLiteral("qrc:/Zethropol/RecipeBook/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

#include "MediaForgeEngine.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol MediaForge"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));

    MediaForgeEngine engineObj;
    if (argc > 1) {
        engineObj.openMedia(QString::fromLocal8Bit(argv[1]));
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("MediaForge"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/Zethropol/MediaForge/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

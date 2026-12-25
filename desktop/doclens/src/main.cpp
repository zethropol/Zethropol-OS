#include "DocLensEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol DocLens"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-doclens.png")));

    DocLensEngine engineObj;
    if (argc > 1) {
        engineObj.openDocument(QString::fromLocal8Bit(argv[1]));
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("DocLens"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/Zethropol/DocLens/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

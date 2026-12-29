#include "FitLabEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol FitLab"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-fit-lab.png")));

    FitLabEngine engineObj;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("FitLab"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/FitLab/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

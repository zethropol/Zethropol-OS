#include "CoffeeLabEngine.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Zethropol CoffeeLab"));
    app.setOrganizationName(QStringLiteral("Zethropol OS"));
    app.setOrganizationDomain(QStringLiteral("zethropol.org"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-coffee-lab.png")));

    CoffeeLabEngine engineObj;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("CoffeeLab"), &engineObj);
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/CoffeeLab/qml/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}

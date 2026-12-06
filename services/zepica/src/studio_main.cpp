#include "ZepicaModel.h"
#include "ZepicaConfig.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("Zethropol ZEPICA"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.zethropol.zepica"));
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/zethropol-zepica-256.png")));

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
    }

    zethropol::zepica::ZepicaModel zepicaModel;
    const auto config = zethropol::zepica::loadZepicaConfig(
        zethropol::zepica::defaultZepicaConfigPath());
    if (config.ok && config.fileFound) {
        zepicaModel.applyConfig(config.config);
    } else {
        zepicaModel.refreshModelCatalog();
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("ZepicaBridge"), &zepicaModel);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Zethropol.Zepica"), QStringLiteral("Main"));
    return app.exec();
}

#include "NewsModel.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[]) {
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setApplicationName(QStringLiteral("zethropol-tekno-haber"));
    app.setApplicationDisplayName(QStringLiteral("Zethropol Tekno Haber"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));
    app.setDesktopFileName(QStringLiteral("zethropol-tekno-haber"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("zethropol-tekno-haber")));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption articleOpt(QStringLiteral("article"),
                                  QStringLiteral("Open a specific article by ID"),
                                  QStringLiteral("id"));
    parser.addOption(articleOpt);
    parser.process(app);

    zethropol::teknohaber::NewsModel newsModel;
    newsModel.setWidgetMode(false);
    if (parser.isSet(articleOpt)) {
        newsModel.selectArticleById(parser.value(articleOpt));
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("newsModel"), &newsModel);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("Zethropol.TeknoHaber"), QStringLiteral("Main"));
    return app.exec();
}

#include "HistoryStore.h"
#include "NetworkInspector.h"
#include "SpeedTestController.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <cstdio>

namespace {

int runLastJsonQuery(int &argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("zethropol-speedtest"));
    app.setOrganizationName(QStringLiteral("Zethropol"));

    zethropol::speedtest::NetworkInspector net;
    net.refresh();
    const auto snap = net.snapshot();

    QJsonObject obj;
    obj.insert(QStringLiteral("online"), snap.online);
    obj.insert(QStringLiteral("connectionType"), snap.connectionType);
    obj.insert(QStringLiteral("hasLast"), false);

    zethropol::speedtest::HistoryStore store;
    if (store.open()) {
        zethropol::speedtest::HistoryFilter filter;
        filter.onlyCompleted = true;
        filter.limit = 1;
        const auto records = store.queryRecords(filter);
        if (!records.isEmpty()) {
            const auto &r = records.first();
            obj.insert(QStringLiteral("hasLast"), true);
            obj.insert(QStringLiteral("downloadMbps"), r.downloadMbps);
            obj.insert(QStringLiteral("uploadMbps"), r.uploadMbps);
            obj.insert(QStringLiteral("pingMs"), r.pingMs);
            obj.insert(QStringLiteral("serverName"), r.serverName);
            obj.insert(QStringLiteral("timestamp"), r.timestampUtc.toLocalTime().toString(QStringLiteral("dd.MM HH:mm")));
        }
    }

    const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    std::fwrite(json.constData(), 1, static_cast<std::size_t>(json.size()), stdout);
    std::fputc('\n', stdout);
    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QLatin1String("--last-json")) {
            return runLastJsonQuery(argc, argv);
        }
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("zethropol-speedtest"));
    app.setApplicationDisplayName(QStringLiteral("Zethropol Hız Testi"));
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setDesktopFileName(QStringLiteral("zethropol-speedtest"));
    app.setWindowIcon(QIcon::fromTheme(
        QStringLiteral("zethropol-speedtest"),
        QIcon(QStringLiteral(":/speedtest/icons/zethropol-speedtest.png"))));

    zethropol::speedtest::SpeedTestController controller;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("speedController"), &controller);
    engine.load(QUrl(QStringLiteral("qrc:/speedtest/qml/MainWindow.qml")));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    return app.exec();
}

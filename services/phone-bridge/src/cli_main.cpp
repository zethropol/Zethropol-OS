#include "DesktopNotificationListener.h"
#include "PhoneRelayEngine.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QTimer>

using namespace zethropol::phonebridge;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-phone-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Zethropol OS Phone Bridge CLI — Samsung A04S (SM-A047F/DS) pasif bildirim ve Tailscale/LAN röle aracı"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption statusOpt(QStringLiteral("status"), QStringLiteral("Köprü durumunu, cihaz profilini ve kuyruk özetini göster"));
    QCommandLineOption pairOpt(QStringLiteral("pair"), QStringLiteral("Samsung A04S cihazını Tailscale/LAN uç noktasıyla eşleştir"));
    QCommandLineOption testRelayOpt(QStringLiteral("test-relay"), QStringLiteral("Tailscale ve yerel LAN röle uç noktalarını test et"));
    QCommandLineOption sendNotifOpt(QStringLiteral("send-notification"), QStringLiteral("Telefona pasif bildirim gönder veya çevrimdışı kuyruğa al"), QStringLiteral("message"));
    QCommandLineOption flushQueueOpt(QStringLiteral("flush-queue"), QStringLiteral("Çevrimdışı kuyruktaki bildirimleri iletmeyi dene"));
    QCommandLineOption daemonOpt(QStringLiteral("daemon"), QStringLiteral("Arka plan kuyruk boşaltma döngüsünü çalıştır (systemd user servisi için)"));

    QCommandLineOption titleOpt(QStringLiteral("title"), QStringLiteral("Bildirim başlığı"), QStringLiteral("text"), QStringLiteral("dev-pc Bildirimi"));
    QCommandLineOption categoryOpt(QStringLiteral("category"), QStringLiteral("Kategori: system_event | service_alert | task_complete | remote_handoff | desktop_control | noise"), QStringLiteral("cat"), QStringLiteral("system_event"));
    QCommandLineOption severityOpt(QStringLiteral("severity"), QStringLiteral("Önem: low | normal | high | critical"), QStringLiteral("sev"), QStringLiteral("normal"));
    QCommandLineOption sourceOpt(QStringLiteral("source"), QStringLiteral("Kaynak servis adı"), QStringLiteral("svc"), QStringLiteral("dev-pc"));
    QCommandLineOption endpointOpt(QStringLiteral("endpoint"), QStringLiteral("Tailscale uç noktası (100.64.0.0/10, fd7a:115c:a1e0::/48 veya *.ts.net)"), QStringLiteral("addr"));
    QCommandLineOption lanEndpointOpt(QStringLiteral("lan-endpoint"), QStringLiteral("Yerel LAN / KDE Connect uç noktası"), QStringLiteral("addr"));
    QCommandLineOption kdeIdOpt(QStringLiteral("kde-id"), QStringLiteral("KDE Connect cihaz kimliği"), QStringLiteral("id"));
    QCommandLineOption webhookUrlOpt(QStringLiteral("webhook-url"), QStringLiteral("İsteğe bağlı mobil veri HTTP/HTTPS webhook bildirim ucu"), QStringLiteral("url"));
    QCommandLineOption transportOpt(QStringLiteral("transport"), QStringLiteral("Taşıma tercihi: auto | kdeconnect-lan | webhook | tailscale"), QStringLiteral("mode"));
    QCommandLineOption isolatedOpt(QStringLiteral("isolated"), QStringLiteral("İzole/çevrimdışı test modu (dış kdeconnect-cli veya ağ çağrısı yapmaz)"));
    QCommandLineOption dataDirOpt(QStringLiteral("data-dir"), QStringLiteral("Durum/kuyruk veri dizini"), QStringLiteral("dir"));
    QCommandLineOption intervalOpt(QStringLiteral("interval-sec"), QStringLiteral("Daemon kuyruk kontrol aralığı (saniye)"), QStringLiteral("sec"), QStringLiteral("30"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("JSON formatında çıktı üret"));

    parser.addOptions({
        statusOpt, pairOpt, testRelayOpt, sendNotifOpt, flushQueueOpt, daemonOpt,
        titleOpt, categoryOpt, severityOpt, sourceOpt, endpointOpt, lanEndpointOpt,
        kdeIdOpt, webhookUrlOpt, transportOpt, isolatedOpt, dataDirOpt, intervalOpt, jsonOpt
    });
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    auto transport = std::make_shared<SystemRelayTransport>(!parser.isSet(isolatedOpt));
    PhoneRelayEngine engine(parser.value(dataDirOpt), transport);

    if (parser.isSet(transportOpt) || parser.isSet(lanEndpointOpt)) {
        QString cfgErr;
        const TransportKind mode = parser.isSet(transportOpt)
            ? transportFromString(parser.value(transportOpt))
            : engine.device().preferredTransport;
        if (!engine.updateEndpoints(parser.isSet(pairOpt) ? QString() : parser.value(endpointOpt),
                                    parser.value(lanEndpointOpt),
                                    mode,
                                    &cfgErr)) {
            err << "Hata: " << cfgErr << "\n";
            return 1;
        }
    }

    if (parser.isSet(webhookUrlOpt)) {
        QString whErr;
        if (!engine.updateWebhookEndpoint(parser.value(webhookUrlOpt), &whErr)) {
            err << "Webhook hatası: " << whErr << "\n";
            return 1;
        }
    }

    if (parser.isSet(pairOpt)) {
        QString code;
        QString pairErr;
        if (!engine.pairDevice(parser.value(endpointOpt), parser.value(kdeIdOpt), &code, &pairErr)) {
            err << "Eşleştirme hatası: " << pairErr << "\n";
            return 1;
        }
        if (parser.isSet(jsonOpt)) {
            out << QJsonDocument(QJsonObject{
                       {QStringLiteral("paired"), true},
                       {QStringLiteral("device"), engine.device().displayName},
                       {QStringLiteral("pairingCode"), code},
                       {QStringLiteral("tailscaleEndpoint"), engine.device().tailscaleEndpoint},
                       {QStringLiteral("passiveOnly"), engine.device().passiveOnly}
                   }).toJson(QJsonDocument::Indented);
        } else {
            out << "Eşleştirildi: " << engine.device().displayName
                << " | Kod: " << code
                << " | Tailscale: " << engine.device().tailscaleEndpoint
                << " | Mod: pasif bildirim köprüsü\n";
        }
        return 0;
    }

    if (parser.isSet(testRelayOpt)) {
        const RelayTestReport report = engine.testRelay();
        if (parser.isSet(jsonOpt)) {
            out << QJsonDocument(QJsonObject{
                       {QStringLiteral("ok"), report.ok},
                       {QStringLiteral("tailscaleEndpointValid"), report.tailscaleEndpointValid},
                       {QStringLiteral("localLanEndpointValid"), report.localLanEndpointValid},
                       {QStringLiteral("webhookEndpointValid"), report.webhookEndpointValid},
                       {QStringLiteral("reachable"), report.reachable},
                       {QStringLiteral("selectedTransport"), transportToString(report.selectedTransport)},
                       {QStringLiteral("resolvedKdeConnectId"), report.resolvedKdeConnectId},
                       {QStringLiteral("summary"), report.summary}
                   }).toJson(QJsonDocument::Indented);
        } else {
            out << "Röle Testi: " << report.summary << "\n";
        }
        return report.tailscaleEndpointValid ? 0 : 2;
    }

    if (parser.isSet(sendNotifOpt)) {
        QString sendErr;
        const RelayNotification n = engine.sendNotification(
            parser.value(titleOpt),
            parser.value(sendNotifOpt),
            categoryFromString(parser.value(categoryOpt)),
            severityFromString(parser.value(severityOpt)),
            parser.value(sourceOpt),
            &sendErr);

        if (parser.isSet(jsonOpt)) {
            out << QJsonDocument(n.toJson()).toJson(QJsonDocument::Indented);
        } else {
            out << "Bildirim [" << deliveryStatusToString(n.status) << "] "
                << n.id.left(8) << " | " << n.title << " -> " << n.statusDetail << "\n";
        }
        return 0;
    }

    if (parser.isSet(flushQueueOpt)) {
        QString flushErr;
        const int sent = engine.flushQueue(&flushErr);
        if (parser.isSet(jsonOpt)) {
            out << QJsonDocument(QJsonObject{
                       {QStringLiteral("deliveredNow"), sent},
                       {QStringLiteral("remainingQueued"), engine.queuedCount()}
                   }).toJson(QJsonDocument::Indented);
        } else {
            out << "İletilen: " << sent << " | Kuyrukta kalan: " << engine.queuedCount() << "\n";
        }
        return 0;
    }

    if (parser.isSet(daemonOpt)) {
        const int sec = qBound(5, parser.value(intervalOpt).toInt(), 3600);
        out << "zethropol-phone-bridge daemon başlatıldı (aralık=" << sec
            << "s, veri=" << engine.dataDir() << ")\n";
        out.flush();

        DesktopNotificationListener listener;
        QObject::connect(&listener, &DesktopNotificationListener::notificationCaptured, &app,
                         [&engine, &out](const DesktopNotificationEvent &ev) {
                             engine.reload(nullptr);
                             const RelayNotification result = engine.ingestDesktopNotification(ev, nullptr);
                             if (result.status == DeliveryStatus::Queued && engine.queuedCount() > 0) {
                                 engine.flushQueue(nullptr);
                             }
                             out << "[dbus-notify] " << ev.appName << " -> ["
                                 << deliveryStatusToString(result.status) << "] "
                                 << result.title << "\n";
                             out.flush();
                         });

        if (!parser.isSet(isolatedOpt)) {
            QString listenErr;
            if (listener.start(&listenErr)) {
                out << "org.freedesktop.Notifications D-Bus dinleyici aktif.\n";
            } else {
                err << "Uyarı: " << listenErr << "\n";
            }
            out.flush();
            err.flush();
        }

        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, &app, [&engine]() {
            engine.reload(nullptr);
            engine.flushQueue(nullptr);
        });
        timer.start(sec * 1000);
        return app.exec();
    }

    // Default or --status
    const DeviceProfile &dev = engine.device();
    if (parser.isSet(jsonOpt)) {
        out << QJsonDocument(QJsonObject{
                   {QStringLiteral("device"), dev.toJson()},
                   {QStringLiteral("filterPolicy"), engine.filterPolicy().toJson()},
                   {QStringLiteral("queuedCount"), engine.queuedCount()},
                   {QStringLiteral("deliveredCount"), engine.deliveredCount()},
                   {QStringLiteral("filteredCount"), engine.filteredCount()},
                   {QStringLiteral("stateFile"), engine.stateFilePath()}
               }).toJson(QJsonDocument::Indented);
    } else {
        out << "Zethropol Phone Bridge (" << dev.sourceHost << " <-> " << dev.displayName << ")\n"
            << "  Durum        : " << (dev.paired ? "Eşleştirildi" : "Eşleştirilmedi")
            << " | Mod: " << (dev.passiveOnly ? "Pasif Bildirim + Uzaktan Erişim Aracısı" : "Standart") << "\n"
            << "  Tailscale    : " << dev.tailscaleEndpoint << "\n"
            << "  Yerel LAN    : " << dev.localLanEndpoint << "\n"
            << "  KDE Connect  : " << (dev.kdeConnectDeviceId.isEmpty() ? QStringLiteral("otomatik (Samsung A04S)") : dev.kdeConnectDeviceId) << "\n"
            << "  Webhook Ucu  : " << (dev.webhookEndpoint.isEmpty() ? QStringLiteral("tanımlı değil") : dev.webhookEndpoint) << "\n"
            << "  Taşıma       : " << transportToString(dev.preferredTransport) << "\n"
            << "  Tam Kontrol  : " << dev.remoteControlHosts.join(QStringLiteral(", ")) << "\n"
            << "  Kuyruk/İletim: kuyruk=" << engine.queuedCount()
            << ", iletilen=" << engine.deliveredCount()
            << ", filtrelenen=" << engine.filteredCount() << "\n"
            << "  Durum Dosyası: " << engine.stateFilePath() << "\n";
    }
    return 0;
}

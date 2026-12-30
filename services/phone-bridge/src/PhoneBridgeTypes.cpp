#include "PhoneBridgeTypes.h"

#include <QHostAddress>
#include <QJsonArray>
#include <QRegularExpression>
#include <QUrl>

namespace zethropol::phonebridge {

namespace {

bool isTailscaleIpv4(const QHostAddress &addr)
{
    if (addr.protocol() != QAbstractSocket::IPv4Protocol) {
        return false;
    }
    const quint32 ip = addr.toIPv4Address();
    // Tailscale CGNAT range: 100.64.0.0/10 (100.64.0.0 - 100.127.255.255)
    return (ip & 0xFFC00000u) == 0x64400000u;
}

bool isTailscaleIpv6(const QHostAddress &addr)
{
    if (addr.protocol() != QAbstractSocket::IPv6Protocol) {
        return false;
    }
    const Q_IPV6ADDR bytes = addr.toIPv6Address();
    // Tailscale ULA prefix: fd7a:115c:a1e0::/48
    return bytes[0] == 0xfd && bytes[1] == 0x7a
        && bytes[2] == 0x11 && bytes[3] == 0x5c
        && bytes[4] == 0xa1 && bytes[5] == 0xe0;
}

bool isPrivateLanIpv4(const QHostAddress &addr)
{
    if (addr.protocol() != QAbstractSocket::IPv4Protocol) {
        return false;
    }
    const quint32 ip = addr.toIPv4Address();
    if ((ip & 0xFF000000u) == 0x0A000000u) {
        return true; // 10.0.0.0/8
    }
    if ((ip & 0xFFF00000u) == 0xAC100000u) {
        return true; // 172.16.0.0/12
    }
    if ((ip & 0xFFFF0000u) == 0xC0A80000u) {
        return true; // 192.168.0.0/16
    }
    return false;
}

bool isTailscaleMagicDns(const QString &host)
{
    static const QRegularExpression re(
        QStringLiteral("^[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?(?:\\.[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?)*\\.ts\\.net$"));
    return re.match(host).hasMatch();
}

} // namespace

QString transportToString(TransportKind kind)
{
    switch (kind) {
    case TransportKind::TailscaleRelay:
        return QStringLiteral("tailscale");
    case TransportKind::LocalKdeConnect:
        return QStringLiteral("kdeconnect-lan");
    case TransportKind::Webhook:
        return QStringLiteral("webhook");
    case TransportKind::ZethropolAgent:
        return QStringLiteral("zethropol-agent");
    case TransportKind::Auto:
        return QStringLiteral("auto");
    }
    return QStringLiteral("auto");
}

TransportKind transportFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("tailscale") || v == QStringLiteral("tailscale-relay") || v == QStringLiteral("mobile")) {
        return TransportKind::TailscaleRelay;
    }
    if (v == QStringLiteral("kdeconnect") || v == QStringLiteral("kdeconnect-lan") || v == QStringLiteral("lan")) {
        return TransportKind::LocalKdeConnect;
    }
    if (v == QStringLiteral("webhook") || v == QStringLiteral("http") || v == QStringLiteral("https")) {
        return TransportKind::Webhook;
    }
    if (v == QStringLiteral("zethropol-agent") || v == QStringLiteral("agent")) {
        return TransportKind::ZethropolAgent;
    }
    return TransportKind::Auto;
}

QString categoryToString(EventCategory category)
{
    switch (category) {
    case EventCategory::SystemEvent:
        return QStringLiteral("system_event");
    case EventCategory::ServiceAlert:
        return QStringLiteral("service_alert");
    case EventCategory::TaskComplete:
        return QStringLiteral("task_complete");
    case EventCategory::RemoteHandoff:
        return QStringLiteral("remote_handoff");
    case EventCategory::DesktopControl:
        return QStringLiteral("desktop_control");
    case EventCategory::Noise:
        return QStringLiteral("noise");
    }
    return QStringLiteral("system_event");
}

EventCategory categoryFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("service_alert") || v == QStringLiteral("alert") || v == QStringLiteral("service")) {
        return EventCategory::ServiceAlert;
    }
    if (v == QStringLiteral("task_complete") || v == QStringLiteral("task") || v == QStringLiteral("done")) {
        return EventCategory::TaskComplete;
    }
    if (v == QStringLiteral("remote_handoff") || v == QStringLiteral("handoff") || v == QStringLiteral("remote")) {
        return EventCategory::RemoteHandoff;
    }
    if (v == QStringLiteral("desktop_control") || v == QStringLiteral("control") || v == QStringLiteral("input")) {
        return EventCategory::DesktopControl;
    }
    if (v == QStringLiteral("noise") || v == QStringLiteral("debug") || v == QStringLiteral("telemetry")) {
        return EventCategory::Noise;
    }
    return EventCategory::SystemEvent;
}

QString severityToString(EventSeverity severity)
{
    switch (severity) {
    case EventSeverity::Low:
        return QStringLiteral("low");
    case EventSeverity::Normal:
        return QStringLiteral("normal");
    case EventSeverity::High:
        return QStringLiteral("high");
    case EventSeverity::Critical:
        return QStringLiteral("critical");
    }
    return QStringLiteral("normal");
}

EventSeverity severityFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("low") || v == QStringLiteral("info")) {
        return EventSeverity::Low;
    }
    if (v == QStringLiteral("high") || v == QStringLiteral("warn") || v == QStringLiteral("warning")) {
        return EventSeverity::High;
    }
    if (v == QStringLiteral("critical") || v == QStringLiteral("error")) {
        return EventSeverity::Critical;
    }
    return EventSeverity::Normal;
}

QString deliveryStatusToString(DeliveryStatus status)
{
    switch (status) {
    case DeliveryStatus::Queued:
        return QStringLiteral("queued");
    case DeliveryStatus::Delivered:
        return QStringLiteral("delivered");
    case DeliveryStatus::Filtered:
        return QStringLiteral("filtered");
    case DeliveryStatus::Failed:
        return QStringLiteral("failed");
    }
    return QStringLiteral("queued");
}

DeliveryStatus deliveryStatusFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("delivered")) {
        return DeliveryStatus::Delivered;
    }
    if (v == QStringLiteral("filtered")) {
        return DeliveryStatus::Filtered;
    }
    if (v == QStringLiteral("failed")) {
        return DeliveryStatus::Failed;
    }
    return DeliveryStatus::Queued;
}

EndpointValidationResult validateRelayEndpoint(const QString &endpoint)
{
    EndpointValidationResult res;
    const QString trimmed = endpoint.trimmed();
    if (trimmed.isEmpty()) {
        res.reason = QStringLiteral("Uç nokta boş olamaz.");
        return res;
    }

    QString candidate = trimmed;
    if (!candidate.contains(QStringLiteral("://"))) {
        candidate.prepend(QStringLiteral("http://"));
    }

    const QUrl url(candidate);
    if (!url.isValid() || url.host().isEmpty()) {
        res.reason = QStringLiteral("Geçersiz uç nokta biçimi.");
        return res;
    }

    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https") && scheme != QStringLiteral("zpb")) {
        res.reason = QStringLiteral("Desteklenmeyen protokol şeması: %1").arg(scheme);
        return res;
    }

    const int port = url.port(17160);
    if (port < 1024 || port > 65535) {
        res.reason = QStringLiteral("Port 1024-65535 aralığında olmalıdır.");
        return res;
    }

    const QString host = url.host().toLower();
    QHostAddress addr;
    if (addr.setAddress(host)) {
        if (isTailscaleIpv4(addr) || isTailscaleIpv6(addr)) {
            res.valid = true;
            res.isTailscale = true;
            res.normalizedEndpoint = addr.protocol() == QAbstractSocket::IPv6Protocol
                ? QStringLiteral("[%1]:%2").arg(addr.toString()).arg(port)
                : QStringLiteral("%1:%2").arg(addr.toString()).arg(port);
            res.reason = QStringLiteral("Tailscale özel ağı doğrulandı (mobil veri/NAT uyumlu).");
            return res;
        }
        if (isPrivateLanIpv4(addr)) {
            res.valid = true;
            res.isLocalLan = true;
            res.normalizedEndpoint = QStringLiteral("%1:%2").arg(addr.toString()).arg(port);
            res.reason = QStringLiteral("Yerel özel ağ (LAN / KDE Connect) doğrulandı.");
            return res;
        }
        res.reason = QStringLiteral("Genel internete açık veya loopback IP reddedildi; yalnızca Tailscale (100.64.0.0/10, fd7a:115c:a1e0::/48) veya yerel LAN izin verilir.");
        return res;
    }

    if (isTailscaleMagicDns(host)) {
        res.valid = true;
        res.isTailscale = true;
        res.normalizedEndpoint = QStringLiteral("%1:%2").arg(host).arg(port);
        res.reason = QStringLiteral("Tailscale MagicDNS (*.ts.net) doğrulandı.");
        return res;
    }

    res.reason = QStringLiteral("Bilinmeyen veya genel alan adı reddedildi; *.ts.net veya Tailscale/LAN IP kullanın.");
    return res;
}

EndpointValidationResult validateWebhookEndpoint(const QString &urlStr)
{
    EndpointValidationResult res;
    const QString trimmed = urlStr.trimmed();
    if (trimmed.isEmpty()) {
        res.reason = QStringLiteral("Webhook URL boş.");
        return res;
    }

    const QUrl url(trimmed);
    if (!url.isValid() || url.host().isEmpty()) {
        res.reason = QStringLiteral("Geçersiz webhook URL biçimi.");
        return res;
    }

    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https")) {
        res.reason = QStringLiteral("Webhook yalnızca http:// veya https:// şemasını destekler.");
        return res;
    }

    const QString host = url.host().toLower();
    QHostAddress addr;
    const bool isIp = addr.setAddress(host);
    const bool tailscaleHost = (isIp && (isTailscaleIpv4(addr) || isTailscaleIpv6(addr))) || isTailscaleMagicDns(host);
    const bool lanHost = isIp && isPrivateLanIpv4(addr);
    const bool loopbackHost = (isIp && addr.isLoopback()) || host == QStringLiteral("localhost");

    if (loopbackHost) {
        res.reason = QStringLiteral("Loopback webhook adresi reddedildi.");
        return res;
    }

    if (scheme == QStringLiteral("http") && !tailscaleHost && !lanHost) {
        res.reason = QStringLiteral("Genel internette şifresiz http:// webhook reddedildi; https:// veya Tailscale/LAN adresi kullanın.");
        return res;
    }

    res.valid = true;
    res.isTailscale = tailscaleHost;
    res.isLocalLan = lanHost;
    res.normalizedEndpoint = url.toString(QUrl::RemoveFragment);
    res.reason = scheme == QStringLiteral("https")
        ? QStringLiteral("Mobil veri HTTPS webhook uç noktası doğrulandı.")
        : QStringLiteral("Özel ağ (Tailscale/LAN) HTTP webhook uç noktası doğrulandı.");
    return res;
}

QJsonObject DeviceProfile::toJson() const
{
    QJsonArray hosts;
    for (const QString &h : remoteControlHosts) {
        hosts.append(h);
    }
    return QJsonObject{
        {QStringLiteral("deviceId"), deviceId},
        {QStringLiteral("displayName"), displayName},
        {QStringLiteral("sourceHost"), sourceHost},
        {QStringLiteral("tailscaleEndpoint"), tailscaleEndpoint},
        {QStringLiteral("kdeConnectDeviceId"), kdeConnectDeviceId},
        {QStringLiteral("agentDeviceId"), agentDeviceId},
        {QStringLiteral("localLanEndpoint"), localLanEndpoint},
        {QStringLiteral("webhookEndpoint"), webhookEndpoint},
        {QStringLiteral("remoteControlHosts"), hosts},
        {QStringLiteral("preferredTransport"), transportToString(preferredTransport)},
        {QStringLiteral("passiveOnly"), passiveOnly},
        {QStringLiteral("enabled"), enabled},
        {QStringLiteral("paired"), paired},
        {QStringLiteral("pairingCode"), pairingCode},
        {QStringLiteral("pairedAtUtc"), pairedAtUtc.isValid() ? pairedAtUtc.toUTC().toString(Qt::ISODateWithMs) : QString()},
        {QStringLiteral("lastSeenUtc"), lastSeenUtc.isValid() ? lastSeenUtc.toUTC().toString(Qt::ISODateWithMs) : QString()}
    };
}

DeviceProfile DeviceProfile::fromJson(const QJsonObject &obj)
{
    DeviceProfile p;
    if (obj.contains(QStringLiteral("deviceId"))) p.deviceId = obj.value(QStringLiteral("deviceId")).toString(p.deviceId);
    if (obj.contains(QStringLiteral("displayName"))) p.displayName = obj.value(QStringLiteral("displayName")).toString(p.displayName);
    if (obj.contains(QStringLiteral("sourceHost"))) p.sourceHost = obj.value(QStringLiteral("sourceHost")).toString(p.sourceHost);
    if (obj.contains(QStringLiteral("tailscaleEndpoint"))) p.tailscaleEndpoint = obj.value(QStringLiteral("tailscaleEndpoint")).toString(p.tailscaleEndpoint);
    if (obj.contains(QStringLiteral("kdeConnectDeviceId"))) p.kdeConnectDeviceId = obj.value(QStringLiteral("kdeConnectDeviceId")).toString();
    if (obj.contains(QStringLiteral("agentDeviceId"))) p.agentDeviceId = obj.value(QStringLiteral("agentDeviceId")).toString().trimmed();
    if (obj.contains(QStringLiteral("localLanEndpoint"))) p.localLanEndpoint = obj.value(QStringLiteral("localLanEndpoint")).toString(p.localLanEndpoint);
    if (obj.contains(QStringLiteral("webhookEndpoint"))) p.webhookEndpoint = obj.value(QStringLiteral("webhookEndpoint")).toString();
    if (obj.contains(QStringLiteral("remoteControlHosts")) && obj.value(QStringLiteral("remoteControlHosts")).isArray()) {
        QStringList hosts;
        for (const QJsonValue &v : obj.value(QStringLiteral("remoteControlHosts")).toArray()) {
            const QString s = v.toString().trimmed();
            if (!s.isEmpty()) {
                hosts.append(s);
            }
        }
        if (!hosts.isEmpty()) {
            p.remoteControlHosts = hosts;
        }
    }
    p.preferredTransport = transportFromString(obj.value(QStringLiteral("preferredTransport")).toString(QStringLiteral("auto")));
    p.passiveOnly = obj.value(QStringLiteral("passiveOnly")).toBool(true);
    p.enabled = obj.value(QStringLiteral("enabled")).toBool(true);
    p.paired = obj.value(QStringLiteral("paired")).toBool(false);
    p.pairingCode = obj.value(QStringLiteral("pairingCode")).toString();
    const QString pairedStr = obj.value(QStringLiteral("pairedAtUtc")).toString();
    if (!pairedStr.isEmpty()) {
        p.pairedAtUtc = QDateTime::fromString(pairedStr, Qt::ISODateWithMs);
    }
    const QString lastSeenStr = obj.value(QStringLiteral("lastSeenUtc")).toString();
    if (!lastSeenStr.isEmpty()) {
        p.lastSeenUtc = QDateTime::fromString(lastSeenStr, Qt::ISODateWithMs);
    }
    return p;
}

QJsonObject RelayFilterPolicy::toJson() const
{
    QJsonArray blockedArr;
    for (const QString &app : blockedSourceApps) {
        if (!app.trimmed().isEmpty()) {
            blockedArr.append(app.trimmed());
        }
    }
    return QJsonObject{
        {QStringLiteral("allowSystemEvents"), allowSystemEvents},
        {QStringLiteral("allowServiceAlerts"), allowServiceAlerts},
        {QStringLiteral("allowTaskComplete"), allowTaskComplete},
        {QStringLiteral("allowRemoteHandoff"), allowRemoteHandoff},
        {QStringLiteral("blockDesktopControl"), blockDesktopControl},
        {QStringLiteral("dropNoise"), dropNoise},
        {QStringLiteral("minimumSeverity"), severityToString(minimumSeverity)},
        {QStringLiteral("maxQueueSize"), maxQueueSize},
        {QStringLiteral("quietHoursEnabled"), quietHoursEnabled},
        {QStringLiteral("quietStartHour"), quietStartHour},
        {QStringLiteral("quietEndHour"), quietEndHour},
        {QStringLiteral("maskSensitiveContent"), maskSensitiveContent},
        {QStringLiteral("blockedSourceApps"), blockedArr}
    };
}

RelayFilterPolicy RelayFilterPolicy::fromJson(const QJsonObject &obj)
{
    RelayFilterPolicy f;
    f.allowSystemEvents = obj.value(QStringLiteral("allowSystemEvents")).toBool(true);
    f.allowServiceAlerts = obj.value(QStringLiteral("allowServiceAlerts")).toBool(true);
    f.allowTaskComplete = obj.value(QStringLiteral("allowTaskComplete")).toBool(true);
    f.allowRemoteHandoff = obj.value(QStringLiteral("allowRemoteHandoff")).toBool(true);
    f.blockDesktopControl = obj.value(QStringLiteral("blockDesktopControl")).toBool(true);
    f.dropNoise = obj.value(QStringLiteral("dropNoise")).toBool(true);
    f.minimumSeverity = severityFromString(obj.value(QStringLiteral("minimumSeverity")).toString(QStringLiteral("normal")));
    f.maxQueueSize = qBound(10, obj.value(QStringLiteral("maxQueueSize")).toInt(200), 2000);
    f.quietHoursEnabled = obj.value(QStringLiteral("quietHoursEnabled")).toBool(false);
    f.quietStartHour = qBound(0, obj.value(QStringLiteral("quietStartHour")).toInt(23), 23);
    f.quietEndHour = qBound(0, obj.value(QStringLiteral("quietEndHour")).toInt(7), 23);
    f.maskSensitiveContent = obj.value(QStringLiteral("maskSensitiveContent")).toBool(true);
    if (obj.value(QStringLiteral("blockedSourceApps")).isArray()) {
        for (const QJsonValue &v : obj.value(QStringLiteral("blockedSourceApps")).toArray()) {
            const QString s = v.toString().trimmed();
            if (!s.isEmpty()) {
                f.blockedSourceApps.append(s);
            }
        }
    }
    return f;
}

QJsonObject RelayNotification::toJson() const
{
    QJsonObject obj{
        {QStringLiteral("id"), id},
        {QStringLiteral("title"), title},
        {QStringLiteral("body"), body},
        {QStringLiteral("sourceService"), sourceService},
        {QStringLiteral("category"), categoryToString(category)},
        {QStringLiteral("severity"), severityToString(severity)},
        {QStringLiteral("status"), deliveryStatusToString(status)},
        {QStringLiteral("transportUsed"), transportToString(transportUsed)},
        {QStringLiteral("statusDetail"), statusDetail},
        {QStringLiteral("attempts"), attempts},
        {QStringLiteral("createdAtUtc"), createdAtUtc.toUTC().toString(Qt::ISODateWithMs)},
        {QStringLiteral("deliveredAtUtc"), deliveredAtUtc.isValid() ? deliveredAtUtc.toUTC().toString(Qt::ISODateWithMs) : QString()}
    };
    if (nextRetryAtUtc.isValid()) {
        obj.insert(QStringLiteral("nextRetryAtUtc"), nextRetryAtUtc.toUTC().toString(Qt::ISODateWithMs));
    }
    if (!targetDeviceId.trimmed().isEmpty()) {
        obj.insert(QStringLiteral("targetDeviceId"), targetDeviceId.trimmed());
    }
    return obj;
}

RelayNotification RelayNotification::fromJson(const QJsonObject &obj)
{
    RelayNotification n;
    n.id = obj.value(QStringLiteral("id")).toString();
    n.targetDeviceId = obj.value(QStringLiteral("targetDeviceId")).toString().trimmed();
    n.title = obj.value(QStringLiteral("title")).toString();
    n.body = obj.value(QStringLiteral("body")).toString();
    n.sourceService = obj.value(QStringLiteral("sourceService")).toString(QStringLiteral("dev-pc"));
    n.category = categoryFromString(obj.value(QStringLiteral("category")).toString());
    n.severity = severityFromString(obj.value(QStringLiteral("severity")).toString());
    n.status = deliveryStatusFromString(obj.value(QStringLiteral("status")).toString());
    n.transportUsed = transportFromString(obj.value(QStringLiteral("transportUsed")).toString());
    n.statusDetail = obj.value(QStringLiteral("statusDetail")).toString();
    n.attempts = obj.value(QStringLiteral("attempts")).toInt(0);
    n.createdAtUtc = QDateTime::fromString(obj.value(QStringLiteral("createdAtUtc")).toString(), Qt::ISODateWithMs);
    const QString del = obj.value(QStringLiteral("deliveredAtUtc")).toString();
    if (!del.isEmpty()) {
        n.deliveredAtUtc = QDateTime::fromString(del, Qt::ISODateWithMs);
    }
    const QString retry = obj.value(QStringLiteral("nextRetryAtUtc")).toString();
    if (!retry.isEmpty()) {
        n.nextRetryAtUtc = QDateTime::fromString(retry, Qt::ISODateWithMs);
    }
    return n;
}

} // namespace zethropol::phonebridge

#include "PhoneBridgeModel.h"

#include <QDBusConnection>
#include <QVariantMap>

namespace zethropol::phonebridge {

namespace {

QVariantMap notificationToMap(const RelayNotification &n)
{
    return QVariantMap{
        {QStringLiteral("id"), n.id},
        {QStringLiteral("title"), n.title},
        {QStringLiteral("body"), n.body},
        {QStringLiteral("sourceService"), n.sourceService},
        {QStringLiteral("category"), categoryToString(n.category)},
        {QStringLiteral("severity"), severityToString(n.severity)},
        {QStringLiteral("status"), deliveryStatusToString(n.status)},
        {QStringLiteral("transportUsed"), transportToString(n.transportUsed)},
        {QStringLiteral("statusDetail"), n.statusDetail},
        {QStringLiteral("attempts"), n.attempts},
        {QStringLiteral("createdAt"), n.createdAtUtc.isValid()
                                          ? n.createdAtUtc.toLocalTime().toString(QStringLiteral("HH:mm:ss"))
                                          : QStringLiteral("--:--:--")}
    };
}

} // namespace

PhoneBridgeModel::PhoneBridgeModel(const QString &dataDir,
                                   std::shared_ptr<IRelayTransport> transport,
                                   QObject *parent)
    : QObject(parent)
    , m_engine(dataDir, std::move(transport))
{
    m_statusBanner = m_engine.device().paired
        ? QStringLiteral("Eşleştirildi (Pasif Bildirim Köprüsü hazır).")
        : QStringLiteral("Eşleştirme bekleniyor — Samsung A04S (SM-A047F/DS) Tailscale uç noktasını doğrulayın.");

    // Subscribe to ZCI Daemon SecurityAlertRaised on system D-Bus
    QDBusConnection sysBus = QDBusConnection::systemBus();
    if (sysBus.isConnected()) {
        sysBus.connect(QStringLiteral("org.zethropol.ZciDaemon"),
                       QStringLiteral("/org/zethropol/ZciDaemon"),
                       QStringLiteral("org.zethropol.ZciDaemon.v1"),
                       QStringLiteral("SecurityAlertRaised"),
                       this,
                       SLOT(onZciSecurityAlertRaised(QString, QString, QString, QString)));
    }
}

void PhoneBridgeModel::onZciSecurityAlertRaised(const QString &severity,
                                                const QString &code,
                                                const QString &agentId,
                                                const QString &summary)
{
    QString err;
    const RelayNotification res = m_engine.ingestZciSecurityAlert(severity, code, agentId, summary, &err);
    m_statusBanner = QStringLiteral("ZCI Güvenlik Uyarısı (%1) -> %2")
                         .arg(code, deliveryStatusToString(res.status));
    emit stateChanged();
}

QString PhoneBridgeModel::lastSeenText() const
{
    if (!m_engine.device().lastSeenUtc.isValid()) {
        return QStringLiteral("Henüz yok");
    }
    return m_engine.device().lastSeenUtc.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QVariantList PhoneBridgeModel::recentEvents() const
{
    QVariantList list;
    for (const RelayNotification &n : m_engine.history()) {
        list.append(notificationToMap(n));
    }
    return list;
}

QVariantList PhoneBridgeModel::queuedEvents() const
{
    QVariantList list;
    for (const RelayNotification &n : m_engine.queue()) {
        list.append(notificationToMap(n));
    }
    return list;
}

bool PhoneBridgeModel::pairDevice(const QString &tailscaleEndpoint,
                                  const QString &localLanEndpoint,
                                  const QString &kdeConnectId)
{
    QString err;
    if (!localLanEndpoint.trimmed().isEmpty()) {
        if (!m_engine.updateEndpoints(QString(), localLanEndpoint, m_engine.device().preferredTransport, &err)) {
            m_statusBanner = QStringLiteral("LAN uç nokta hatası: %1").arg(err);
            emit stateChanged();
            return false;
        }
    }
    QString code;
    if (!m_engine.pairDevice(tailscaleEndpoint, kdeConnectId, &code, &err)) {
        m_statusBanner = QStringLiteral("Eşleştirme başarısız: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = QStringLiteral("Samsung A04S eşleştirildi (Kod: %1) — Pasif bildirim modu etkin.").arg(code);
    emit stateChanged();
    return true;
}

bool PhoneBridgeModel::unpairDevice()
{
    QString err;
    if (!m_engine.unpairDevice(&err)) {
        m_statusBanner = QStringLiteral("Eşleştirme kaldırma hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_relayReachable = false;
    m_statusBanner = QStringLiteral("Cihaz eşleştirmesi kaldırıldı.");
    emit stateChanged();
    return true;
}

bool PhoneBridgeModel::saveTransportConfig(const QString &tailscaleEndpoint,
                                           const QString &localLanEndpoint,
                                           const QString &transportMode,
                                           const QString &webhookEndpoint)
{
    QString err;
    bool ok = m_engine.updateEndpoints(tailscaleEndpoint,
                                       localLanEndpoint,
                                       transportFromString(transportMode),
                                       &err);
    if (ok) {
        ok = m_engine.updateWebhookEndpoint(webhookEndpoint, &err);
    }
    m_statusBanner = ok
        ? QStringLiteral("Taşıma ve webhook yapılandırması atomik olarak kaydedildi.")
        : QStringLiteral("Yapılandırma hatası: %1").arg(err);
    emit stateChanged();
    return ok;
}

bool PhoneBridgeModel::updateFilters(bool systemEvents,
                                     bool serviceAlerts,
                                     bool taskComplete,
                                     bool remoteHandoff,
                                     const QString &minSeverity)
{
    RelayFilterPolicy policy = m_engine.filterPolicy();
    policy.allowSystemEvents = systemEvents;
    policy.allowServiceAlerts = serviceAlerts;
    policy.allowTaskComplete = taskComplete;
    policy.allowRemoteHandoff = remoteHandoff;
    policy.blockDesktopControl = true;
    policy.dropNoise = true;
    policy.minimumSeverity = severityFromString(minSeverity);

    QString err;
    const bool ok = m_engine.updateFilterPolicy(policy, &err);
    m_statusBanner = ok
        ? QStringLiteral("Pasif bildirim filtresi güncellendi.")
        : QStringLiteral("Filtre kayıt hatası: %1").arg(err);
    emit stateChanged();
    return ok;
}

bool PhoneBridgeModel::sendTestNotification(const QString &title,
                                            const QString &body,
                                            const QString &category,
                                            const QString &severity)
{
    QString err;
    const RelayNotification n = m_engine.sendNotification(
        title.trimmed().isEmpty() ? QStringLiteral("dev-pc Test Bildirimi") : title,
        body.trimmed().isEmpty() ? QStringLiteral("Samsung A04S pasif bildirim köprüsü doğrulaması.") : body,
        categoryFromString(category),
        severityFromString(severity),
        QStringLiteral("zethropol-phone-bridge"),
        &err);

    if (n.status == DeliveryStatus::Delivered) {
        m_relayReachable = true;
        m_statusBanner = QStringLiteral("Bildirim iletildi: %1").arg(n.statusDetail);
    } else if (n.status == DeliveryStatus::Queued) {
        m_statusBanner = QStringLiteral("Çevrimdışı kuyruğa eklendi (kuyruk=%1): %2")
                             .arg(m_engine.queuedCount())
                             .arg(n.statusDetail);
    } else {
        m_statusBanner = QStringLiteral("Filtrelendi: %1").arg(n.statusDetail);
    }
    emit stateChanged();
    return n.status == DeliveryStatus::Delivered || n.status == DeliveryStatus::Queued;
}

bool PhoneBridgeModel::runRelayTest()
{
    const RelayTestReport report = m_engine.testRelay();
    m_relayReachable = report.reachable;
    m_statusBanner = report.summary;
    emit stateChanged();
    return report.ok;
}

int PhoneBridgeModel::flushQueue()
{
    QString err;
    const int sent = m_engine.flushQueue(&err);
    if (sent > 0) {
        m_relayReachable = true;
        m_statusBanner = QStringLiteral("Kuyruktan %1 bildirim başarıyla iletildi.").arg(sent);
    } else if (m_engine.queuedCount() == 0) {
        m_statusBanner = QStringLiteral("Kuyruk boş.");
    } else {
        m_statusBanner = QStringLiteral("Kuyruk bekletiliyor (%1 öğe); telefon çevrimdışı.").arg(m_engine.queuedCount());
    }
    emit stateChanged();
    return sent;
}

QVariantList PhoneBridgeModel::deviceProfiles() const
{
    QVariantList out;
    const QString activeId = m_engine.activeDeviceId();
    for (const DeviceProfile &dp : m_engine.devices()) {
        out.append(QVariantMap{
            {QStringLiteral("deviceId"), dp.deviceId},
            {QStringLiteral("displayName"), dp.displayName},
            {QStringLiteral("tailscaleEndpoint"), dp.tailscaleEndpoint},
            {QStringLiteral("localLanEndpoint"), dp.localLanEndpoint},
            {QStringLiteral("kdeConnectDeviceId"), dp.kdeConnectDeviceId},
            {QStringLiteral("preferredTransport"), transportToString(dp.preferredTransport)},
            {QStringLiteral("enabled"), dp.enabled},
            {QStringLiteral("paired"), dp.paired},
            {QStringLiteral("active"), dp.deviceId == activeId}
        });
    }
    return out;
}

bool PhoneBridgeModel::selectDevice(const QString &deviceId)
{
    QString err;
    const bool ok = m_engine.setActiveDevice(deviceId, &err);
    m_statusBanner = ok ? QStringLiteral("Aktif cihaz değiştirildi: %1").arg(m_engine.device().displayName) : err;
    emit stateChanged();
    return ok;
}

bool PhoneBridgeModel::addDeviceProfile(const QString &deviceId,
                                        const QString &displayName,
                                        const QString &tailscaleEndpoint,
                                        const QString &localLanEndpoint,
                                        const QString &kdeConnectId)
{
    DeviceProfile p;
    p.deviceId = deviceId;
    p.displayName = displayName;
    p.tailscaleEndpoint = tailscaleEndpoint;
    p.localLanEndpoint = localLanEndpoint;
    p.kdeConnectDeviceId = kdeConnectId;
    p.passiveOnly = true;
    p.enabled = true;
    QString err;
    const bool ok = m_engine.addOrUpdateDeviceProfile(p, &err);
    m_statusBanner = ok ? QStringLiteral("Cihaz profili kaydedildi: %1").arg(displayName) : err;
    emit stateChanged();
    return ok;
}

bool PhoneBridgeModel::setDeviceProfileEnabled(const QString &deviceId, bool enabled)
{
    QString err;
    const bool ok = m_engine.setDeviceEnabled(deviceId, enabled, &err);
    m_statusBanner = ok ? (enabled ? QStringLiteral("Cihaz profili etkinleştirildi.") : QStringLiteral("Cihaz profili devre dışı bırakıldı.")) : err;
    emit stateChanged();
    return ok;
}

bool PhoneBridgeModel::removeDeviceProfile(const QString &deviceId)
{
    QString err;
    const bool ok = m_engine.removeDeviceProfile(deviceId, &err);
    m_statusBanner = ok ? QStringLiteral("Cihaz profili kaldırıldı.") : err;
    emit stateChanged();
    return ok;
}

bool PhoneBridgeModel::updatePrivacyAndQuietHours(bool quietEnabled,
                                                  int startHour,
                                                  int endHour,
                                                  bool maskSensitive,
                                                  const QString &blockedAppsCsv)
{
    RelayFilterPolicy pol = m_engine.filterPolicy();
    pol.quietHoursEnabled = quietEnabled;
    pol.quietStartHour = qBound(0, startHour, 23);
    pol.quietEndHour = qBound(0, endHour, 23);
    pol.maskSensitiveContent = maskSensitive;
    pol.blockedSourceApps.clear();
    for (const QString &part : blockedAppsCsv.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty()) {
            pol.blockedSourceApps.append(trimmed);
        }
    }
    QString err;
    const bool ok = m_engine.updateFilterPolicy(pol, &err);
    m_statusBanner = ok ? QStringLiteral("Sessiz saatler ve gizlilik ayarları kaydedildi.") : err;
    emit stateChanged();
    return ok;
}

QVariantMap PhoneBridgeModel::healthMetrics() const
{
    return QVariantMap{
        {QStringLiteral("deviceCount"), deviceCount()},
        {QStringLiteral("activeDeviceId"), activeDeviceId()},
        {QStringLiteral("queuedCount"), queuedCount()},
        {QStringLiteral("deliveredCount"), deliveredCount()},
        {QStringLiteral("filteredCount"), filteredCount()},
        {QStringLiteral("dedupCacheSize"), dedupCacheSize()},
        {QStringLiteral("quietHoursEnabled"), quietHoursEnabled()},
        {QStringLiteral("quietHoursActiveNow"),
         PhoneRelayEngine::isWithinQuietHours(m_engine.filterPolicy(), QDateTime::currentDateTimeUtc().time())},
        {QStringLiteral("maskSensitiveContent"), maskSensitiveContent()},
        {QStringLiteral("passiveOnly"), passiveOnly()},
        {QStringLiteral("relayReachable"), relayReachable()}
    };
}

} // namespace zethropol::phonebridge

#include "coexistence/KdeConnectCoexistenceCoordinator.h"

#include "core/PermissionPolicy.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>

namespace zethropol::devicecenter {

KdeConnectCoexistenceCoordinator::KdeConnectCoexistenceCoordinator(qint64 dedupWindowMs,
                                                                   QObject *parent)
    : QObject(parent)
    , m_dedupWindowMs(dedupWindowMs > 0 ? dedupWindowMs : kDefaultDedupWindowMs)
{
}

bool KdeConnectCoexistenceCoordinator::isKdeConnectDaemonRegisteredOnSessionBus()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()) {
        return false;
    }
    // Read-only service name check; NEVER auto-starts or spawns a second kdeconnectd.
    return bus.interface()->isServiceRegistered(QStringLiteral("org.kde.kdeconnect"));
}

QString KdeConnectCoexistenceCoordinator::ownerToString(FeatureTransportOwner owner)
{
    switch (owner) {
    case FeatureTransportOwner::AndroidAgent: return QStringLiteral("android-agent");
    case FeatureTransportOwner::KdeConnect: return QStringLiteral("kde-connect");
    case FeatureTransportOwner::Adb: return QStringLiteral("adb");
    case FeatureTransportOwner::None: return QStringLiteral("none");
    }
    return QStringLiteral("none");
}

QString KdeConnectCoexistenceCoordinator::featureToString(CoexistenceFeature feature)
{
    switch (feature) {
    case CoexistenceFeature::Notifications: return QStringLiteral("notifications");
    case CoexistenceFeature::FileTransfer: return QStringLiteral("fileTransfer");
    case CoexistenceFeature::DeviceInfo: return QStringLiteral("deviceInfo");
    case CoexistenceFeature::AppManagement: return QStringLiteral("appManagement");
    case CoexistenceFeature::RemoteControls: return QStringLiteral("remoteControls");
    case CoexistenceFeature::ClipboardSync: return QStringLiteral("clipboardSync");
    }
    return QStringLiteral("unknown");
}

CoexistenceDecision KdeConnectCoexistenceCoordinator::resolveFeatureOwner(CoexistenceFeature feature,
                                                                          bool agentConnected,
                                                                          bool agentFeaturePermitted,
                                                                          bool kdeConnectConnected,
                                                                          bool adbConnected)
{
    const bool agentReady = agentConnected && agentFeaturePermitted;
    switch (feature) {
    case CoexistenceFeature::Notifications:
        if (agentReady) {
            return {feature, FeatureTransportOwner::AndroidAgent,
                    QStringLiteral("Android Agent aktif (OTP/SECRET gizlilik filtresi + tekilleştirme etkin).")};
        }
        if (kdeConnectConnected) {
            return {feature, FeatureTransportOwner::KdeConnect,
                    QStringLiteral("KDE Connect yedek bildirim kaynağı olarak etkin.")};
        }
        return {feature, FeatureTransportOwner::None, QStringLiteral("Aktif bildirim kaynağı yok.")};

    case CoexistenceFeature::FileTransfer:
        if (agentReady) {
            return {feature, FeatureTransportOwner::AndroidAgent,
                    QStringLiteral("Android Agent aktif (TLS 1.3 + SHA-256 + kesintiden devam).")};
        }
        if (kdeConnectConnected) {
            return {feature, FeatureTransportOwner::KdeConnect,
                    QStringLiteral("KDE Connect dosya aktarımı yedek yol olarak etkin.")};
        }
        if (adbConnected) {
            return {feature, FeatureTransportOwner::Adb,
                    QStringLiteral("ADB dosya aktarımı yedek yol olarak etkin.")};
        }
        return {feature, FeatureTransportOwner::None, QStringLiteral("Aktif dosya aktarım yolu yok.")};

    case CoexistenceFeature::DeviceInfo:
        if (agentReady) {
            return {feature, FeatureTransportOwner::AndroidAgent,
                    QStringLiteral("Android Agent telemetrisi etkin.")};
        }
        if (kdeConnectConnected) {
            return {feature, FeatureTransportOwner::KdeConnect,
                    QStringLiteral("KDE Connect pil/durum bilgisi yedek kaynak olarak etkin.")};
        }
        return {feature, FeatureTransportOwner::None, QStringLiteral("Aktif cihaz bilgisi kaynağı yok.")};

    case CoexistenceFeature::AppManagement:
        if (adbConnected) {
            return {feature, FeatureTransportOwner::Adb,
                    QStringLiteral("ADB bağlı — doğrudan ADB uygulama yönetimi etkin.")};
        }
        if (agentReady) {
            return {feature, FeatureTransportOwner::AndroidAgent,
                    QStringLiteral("Android Agent uygulama yönetimi etkin (cihaz onaylı kurulum/kaldırma).")};
        }
        return {feature, FeatureTransportOwner::None, QStringLiteral("Uygulama yönetimi için ADB veya izinli Android Agent gerekli.")};

    case CoexistenceFeature::RemoteControls:
        if (agentReady) {
            return {feature, FeatureTransportOwner::AndroidAgent,
                    QStringLiteral("Android Agent uzaktan kontrolleri etkin.")};
        }
        if (kdeConnectConnected) {
            return {feature, FeatureTransportOwner::KdeConnect,
                    QStringLiteral("KDE Connect temel zil/cihaz bulma yedek yolu etkin.")};
        }
        return {feature, FeatureTransportOwner::None, QStringLiteral("Aktif uzaktan kontrol yolu yok.")};

    case CoexistenceFeature::ClipboardSync:
        if (kdeConnectConnected) {
            return {feature, FeatureTransportOwner::KdeConnect,
                    QStringLiteral("KDE Connect pano eşitlemesi birincil kaynak olarak korunuyor.")};
        }
        return {feature, FeatureTransportOwner::None, QStringLiteral("Pano eşitlemesi için KDE Connect gerekli.")};
    }
    return {feature, FeatureTransportOwner::None, {}};
}

QVariantMap KdeConnectCoexistenceCoordinator::buildDeviceCoexistenceSummary(const DeviceRecord &record,
                                                                            bool agentConnected,
                                                                            bool kdeConnectConnected,
                                                                            bool adbConnected,
                                                                            bool kdeConnectDaemonAvailable)
{
    QVariantMap owners;
    const auto addFeature = [&](CoexistenceFeature f, bool permitted) {
        const CoexistenceDecision d = resolveFeatureOwner(f, agentConnected, permitted, kdeConnectConnected, adbConnected);
        owners.insert(featureToString(f), QVariantMap{
            {QStringLiteral("owner"), ownerToString(d.owner)},
            {QStringLiteral("reason"), d.reason}
        });
    };

    addFeature(CoexistenceFeature::Notifications, PermissionPolicy::isGranted(record.permissions, Capability::Notifications));
    addFeature(CoexistenceFeature::FileTransfer, PermissionPolicy::isGranted(record.permissions, Capability::FileTransfer));
    addFeature(CoexistenceFeature::DeviceInfo, PermissionPolicy::isGranted(record.permissions, Capability::DeviceInfo));
    addFeature(CoexistenceFeature::AppManagement, PermissionPolicy::isGranted(record.permissions, Capability::AppManagement));
    addFeature(CoexistenceFeature::RemoteControls, PermissionPolicy::isGranted(record.permissions, Capability::RemoteControl));
    addFeature(CoexistenceFeature::ClipboardSync, PermissionPolicy::isGranted(record.permissions, Capability::ClipboardSync));

    return QVariantMap{
        {QStringLiteral("deviceId"), record.deviceId},
        {QStringLiteral("agentConnected"), agentConnected},
        {QStringLiteral("kdeConnectConnected"), kdeConnectConnected},
        {QStringLiteral("adbConnected"), adbConnected},
        {QStringLiteral("kdeConnectDaemonAvailable"), kdeConnectDaemonAvailable},
        {QStringLiteral("features"), owners}
    };
}

QString KdeConnectCoexistenceCoordinator::buildEventFingerprint(const QString &category,
                                                                const QString &packageOrApp,
                                                                const QString &title,
                                                                const QString &preview)
{
    auto norm = [](const QString &s) {
        return s.trimmed().simplified().toLower();
    };
    return norm(category) + QLatin1Char('|')
         + norm(packageOrApp) + QLatin1Char('|')
         + norm(title) + QLatin1Char('|')
         + norm(preview).left(128);
}

bool KdeConnectCoexistenceCoordinator::shouldSuppressDuplicate(const QString &deviceId,
                                                               EventSource source,
                                                               const QString &fingerprint,
                                                               qint64 nowEpochMs)
{
    if (deviceId.trimmed().isEmpty() || fingerprint.trimmed().isEmpty()) {
        return false;
    }

    auto &entries = m_seenByDevice[deviceId];
    // Prune expired entries
    for (auto it = entries.begin(); it != entries.end();) {
        if ((nowEpochMs - it->timestampMs) > m_dedupWindowMs || nowEpochMs < it->timestampMs) {
            it = entries.erase(it);
        } else {
            ++it;
        }
    }

    for (auto &e : entries) {
        if (e.fingerprint == fingerprint) {
            if (source == EventSource::KdeConnect) {
                // Suppress duplicate from KDE Connect if already seen from Agent or KDE Connect
                m_suppressedCounts[deviceId] = m_suppressedCounts.value(deviceId, 0ULL) + 1ULL;
                return true;
            }
            if (source == EventSource::AndroidAgent && e.source == EventSource::AndroidAgent) {
                // Exact duplicate from Agent within dedup window
                m_suppressedCounts[deviceId] = m_suppressedCounts.value(deviceId, 0ULL) + 1ULL;
                return true;
            }
            // KDE Connect arrived first, now authoritative Android Agent arrived -> upgrade entry, do not suppress!
            e.source = EventSource::AndroidAgent;
            e.timestampMs = nowEpochMs;
            return false;
        }
    }

    while (entries.size() >= kMaxTrackedEventsPerDevice) {
        entries.removeFirst();
    }
    entries.append(SeenEventEntry{fingerprint, source, nowEpochMs});
    return false;
}

quint64 KdeConnectCoexistenceCoordinator::suppressedDuplicateCount(const QString &deviceId) const
{
    return m_suppressedCounts.value(deviceId, 0ULL);
}

void KdeConnectCoexistenceCoordinator::clearDeviceHistory(const QString &deviceId)
{
    m_seenByDevice.remove(deviceId);
    m_suppressedCounts.remove(deviceId);
}

} // namespace zethropol::devicecenter

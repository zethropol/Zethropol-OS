#pragma once

#include "core/DeviceRegistry.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

namespace zethropol::devicecenter {

enum class CoexistenceFeature {
    Notifications,
    FileTransfer,
    DeviceInfo,
    AppManagement,
    RemoteControls,
    ClipboardSync
};

enum class FeatureTransportOwner {
    None,
    AndroidAgent,
    KdeConnect,
    Adb
};

enum class EventSource {
    AndroidAgent,
    KdeConnect
};

struct CoexistenceDecision {
    CoexistenceFeature feature = CoexistenceFeature::Notifications;
    FeatureTransportOwner owner = FeatureTransportOwner::None;
    QString reason;
};

/**
 * Stage 10 — KDE Connect & Android Agent Coexistence Coordinator.
 *
 * Guarantees:
 * - Never spawns a second KDE Connect daemon; only inspects the existing session DBus service.
 * - Preserves all existing KDE Connect pairings in DeviceRegistry.
 * - Arbitrates feature ownership cleanly between Android Agent, KDE Connect, and ADB.
 * - Deduplicates overlapping events (e.g. notifications) across Agent and KDE Connect
 *   on a per-device basis with a bounded sliding window.
 */
class KdeConnectCoexistenceCoordinator : public QObject {
    Q_OBJECT

public:
    static constexpr qint64 kDefaultDedupWindowMs = 5000;
    static constexpr int kMaxTrackedEventsPerDevice = 256;

    explicit KdeConnectCoexistenceCoordinator(qint64 dedupWindowMs = kDefaultDedupWindowMs,
                                              QObject *parent = nullptr);

    /// Non-invasive read-only check for an existing org.kde.kdeconnect session DBus service.
    static bool isKdeConnectDaemonRegisteredOnSessionBus();

    /// Resolves which transport owns a given feature for a physical device.
    static CoexistenceDecision resolveFeatureOwner(CoexistenceFeature feature,
                                                   bool agentConnected,
                                                   bool agentFeaturePermitted,
                                                   bool kdeConnectConnected,
                                                   bool adbConnected = false);

    /// Builds a complete feature-ownership map for QML/diagnostics.
    static QVariantMap buildDeviceCoexistenceSummary(const DeviceRecord &record,
                                                     bool agentConnected,
                                                     bool kdeConnectConnected,
                                                     bool adbConnected,
                                                     bool kdeConnectDaemonAvailable);

    /// Builds a normalized cross-source fingerprint for notification/event deduplication.
    static QString buildEventFingerprint(const QString &category,
                                         const QString &packageOrApp,
                                         const QString &title,
                                         const QString &preview);

    /**
     * Records an incoming event and decides whether it should be suppressed as a duplicate.
     * - If an identical fingerprint from AndroidAgent was seen within dedupWindowMs, a KDE Connect
     *   copy is suppressed (returns true).
     * - If an identical fingerprint from the SAME source was seen within dedupWindowMs, it is suppressed.
     * - If KDE Connect arrived first and AndroidAgent arrives within dedupWindowMs, AndroidAgent is
     *   allowed through as the authoritative privacy-filtered upgrade (returns false).
     */
    bool shouldSuppressDuplicate(const QString &deviceId,
                                 EventSource source,
                                 const QString &fingerprint,
                                 qint64 nowEpochMs);

    quint64 suppressedDuplicateCount(const QString &deviceId) const;
    void clearDeviceHistory(const QString &deviceId);

    static QString ownerToString(FeatureTransportOwner owner);
    static QString featureToString(CoexistenceFeature feature);

private:
    struct SeenEventEntry {
        QString fingerprint;
        EventSource source = EventSource::AndroidAgent;
        qint64 timestampMs = 0;
    };

    qint64 m_dedupWindowMs = kDefaultDedupWindowMs;
    QHash<QString, QList<SeenEventEntry>> m_seenByDevice;
    QHash<QString, quint64> m_suppressedCounts;
};

} // namespace zethropol::devicecenter

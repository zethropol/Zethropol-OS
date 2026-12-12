#pragma once

#include "clipboard/ClipboardTypes.h"
#include "clipboard/IClipboardAdapter.h"
#include "core/DeviceRegistry.h"
#include "transports/ConnectionManager.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <functional>

class QClipboard;
class QMimeData;

namespace zethropol::devicecenter {

class ClipboardSyncManager : public QObject {
    Q_OBJECT
public:
    using ClockFn = std::function<QDateTime()>;

    explicit ClipboardSyncManager(DeviceRegistry *registry,
                                  ConnectionManager *connectionManager,
                                  QObject *parent = nullptr);
    ~ClipboardSyncManager() override;

    void setClock(ClockFn clockFn);
    [[nodiscard]] QDateTime currentUtcTime() const;

    void registerAdapter(IClipboardAdapter *adapter);
    [[nodiscard]] IClipboardAdapter *adapter(TransportType transport) const;

    void setEnabled(bool enabled);
    [[nodiscard]] bool isEnabled() const noexcept { return m_enabled; }

    void setTargetDeviceEnabled(const QString &deviceId, bool enabled);
    [[nodiscard]] bool isTargetDeviceEnabled(const QString &deviceId) const;
    [[nodiscard]] QStringList enabledTargetDeviceIds() const;

    [[nodiscard]] bool isListeningClipboard() const noexcept { return m_clipboardConnected; }
    [[nodiscard]] QDateTime lastSyncTimestampUtc() const { return m_lastSyncTimestampUtc; }
    [[nodiscard]] QString lastStatusMessage() const { return m_lastStatusMessage; }
    [[nodiscard]] int suppressedLoopCount() const noexcept { return m_suppressedLoopCount; }

    [[nodiscard]] bool hasConflict() const noexcept { return m_conflict.hasConflict; }
    [[nodiscard]] const ClipboardConflictState &conflictState() const noexcept { return m_conflict; }

    // Explicit user resolution for ambiguous conflicts (never overwrites without user consent)
    bool resolveConflictKeepLocal();
    bool resolveConflictApplyRemote();

    // Testable entry points for local MIME data and incoming remote payloads
    QList<ClipboardSendResult> handleLocalMimeData(const QMimeData *mimeData);
    bool handleRemotePayload(const QString &sourceDeviceId, const ClipboardPayload &payload);

    // Eligibility check for UI and enforcement
    [[nodiscard]] bool isDeviceEligible(const QString &deviceId, QString *reasonOut = nullptr) const;
    [[nodiscard]] QVariantList targetDeviceStatuses() const;

    void cancelAll();

signals:
    void stateChanged();
    void conflictChanged();
    void syncCompleted(const QString &deviceId, const QDateTime &timestampUtc);
    void syncRejected(const QString &reason);

private:
    void updateClipboardConnection();
    void onSystemClipboardChanged();
    void applyTextToSystemClipboard(const QString &text, const ClipboardChangeMetadata &meta);
    bool isDeviceOnline(const QString &deviceId) const;

    DeviceRegistry *m_registry = nullptr;
    ConnectionManager *m_connectionManager = nullptr;
    ClipboardSyncConfig m_config;
    ClockFn m_clock;
    QHash<TransportType, QPointer<IClipboardAdapter>> m_adapters;

    bool m_enabled = false; // Strictly OFF by default
    bool m_clipboardConnected = false;
    bool m_suppressNextLocalEcho = false;

    QSet<QString> m_selectedTargetDevices;
    QSet<QString> m_seenChangeIds;
    ClipboardChangeMetadata m_lastLocalMeta;
    ClipboardChangeMetadata m_lastAppliedRemoteMeta;
    ClipboardConflictState m_conflict;

    QDateTime m_lastSyncTimestampUtc;
    QString m_lastStatusMessage = QStringLiteral("Pano eşitleme kapalı.");
    int m_suppressedLoopCount = 0;
};

} // namespace zethropol::devicecenter

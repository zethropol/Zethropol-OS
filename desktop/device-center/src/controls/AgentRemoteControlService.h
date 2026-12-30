#pragma once

#include "core/DeviceRegistry.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVariantMap>
#include <functional>

namespace zethropol::devicecenter::agent {
class AgentWireDispatcher;
}

namespace zethropol::devicecenter {

struct RemoteControlResult {
    QString deviceId;
    QString action;
    bool accepted = false;
    bool requiresUserConfirmationOnDevice = false;
    QString statusCode;
    QString message;
    QVariantMap state;
};

/**
 * Stage 8 Linux Device Center service for Android Agent Remote Device Controls.
 * Enforces:
 * - Trusted device state + Capability::RemoteControl (fail-closed)
 * - Active authenticated TLS 1.3 + P-256 Agent session
 * - Per-request correlation IDs and timeout cleanup
 * - Honest reporting of Android system permission & hardware limitations
 */
class AgentRemoteControlService : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(const RemoteControlResult &)>;

    explicit AgentRemoteControlService(DeviceRegistry *registry,
                                       agent::AgentWireDispatcher *dispatcher = nullptr,
                                       QObject *parent = nullptr);

    void setDispatcher(agent::AgentWireDispatcher *dispatcher);

    DeviceError sendAction(const QString &deviceId,
                           const QString &actionName,
                           const QVariantMap &params = {},
                           Callback callback = {});

    QVariantMap lastStateForDevice(const QString &deviceId) const;
    void cancelAll();

    static int protoActionFromName(const QString &actionName);
    static QString actionNameFromProto(int protoAction);
    static QString statusCodeNameFromProto(int protoStatus);

signals:
    void controlCompleted(const QString &deviceId, const zethropol::devicecenter::RemoteControlResult &result);
    void controlStateUpdated(const QString &deviceId, const QVariantMap &state);

private slots:
    void onRemoteControlEnvelopeReceived(const QString &clientDeviceId,
                                         const QByteArray &serializedCtrlEnv);

private:
    struct PendingRequest {
        QString deviceId;
        QString clientDeviceId;
        QString action;
        Callback callback;
        QTimer *timer = nullptr;
    };

    QString nextRequestId();

    DeviceRegistry *m_registry = nullptr;
    QPointer<agent::AgentWireDispatcher> m_dispatcher;
    quint64 m_requestCounter = 0;
    quint64 m_outboundSeq = 0;
    QHash<QString, PendingRequest> m_pending;
    QHash<QString, QVariantMap> m_lastStateByDevice;
};

} // namespace zethropol::devicecenter

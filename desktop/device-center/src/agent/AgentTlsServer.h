#pragma once

#include "agent/AgentCrypto.h"

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QSslCertificate>
#include <QTimer>
#include <QWebSocket>
#include <QWebSocketServer>

namespace zethropol::devicecenter::agent {

/**
 * Qt6 WebSockets TLS 1.3-only server for Zethropol Android Agent v1.
 * Supports LAN and Tailscale interfaces without weakening TLS verification.
 */
class AgentTlsServer : public QObject {
    Q_OBJECT

public:
    static constexpr quint16 kDefaultAgentPort = 48921;
    static constexpr int kDefaultHeartbeatIntervalMs = 25000;
    static constexpr int kMaxMissedPongs = 2;

    explicit AgentTlsServer(QObject *parent = nullptr);
    ~AgentTlsServer() override;

    bool startListening(const QHostAddress &address = QHostAddress::AnyIPv4,
                        quint16 port = kDefaultAgentPort,
                        const QString &commonName = QStringLiteral("zethropol-device-center"),
                        const QString &persistDir = QString());
    void stop();

    void setHeartbeatIntervalMs(int intervalMs);
    int heartbeatIntervalMs() const { return m_heartbeatIntervalMs; }
    int activeHeartbeatTimerCount() const { return m_heartbeatTimers.size(); }

    bool isListening() const;
    quint16 serverPort() const;
    QHostAddress serverAddress() const;
    QByteArray certSha256Pin() const { return m_tlsMaterial.certSha256Pin; }
    QByteArray certDer() const { return m_tlsMaterial.certDer; }
    int connectedClientCount() const { return m_clients.size(); }

signals:
    void clientConnected(QWebSocket *socket);
    void clientDisconnected(QWebSocket *socket);
    void binaryFrameReceived(QWebSocket *socket, const QByteArray &payload);
    void serverError(const QString &message);
    void diagnosticStageChanged(const QString &stage, const QString &detail);
    void clientPongReceived(QWebSocket *socket, quint64 elapsedTimeMs);
    void heartbeatTimedOut(QWebSocket *socket);

private:
    void onNewConnection();
    void cleanupClientHeartbeat(QWebSocket *ws);

    QWebSocketServer *m_server = nullptr;
    SelfSignedTlsMaterial m_tlsMaterial;
    QSet<QWebSocket *> m_clients;
    QHash<QWebSocket *, QTimer *> m_heartbeatTimers;
    QHash<QWebSocket *, int> m_missedPongs;
    int m_heartbeatIntervalMs = kDefaultHeartbeatIntervalMs;
};

} // namespace zethropol::devicecenter::agent

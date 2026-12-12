#pragma once

#include "core/DeviceTypes.h"

#include <QDateTime>
#include <QString>

namespace zethropol::devicecenter {

enum class ConnectionState {
    Disconnected,
    Discovering,
    Connecting,
    Connected,
    Degraded,
    Reconnecting,
    AuthenticationRequired,
    Unauthorized,
    Unavailable,
    Error
};

enum class ConnectionQuality {
    Unknown,
    Poor,
    Fair,
    Good,
    Excellent
};

enum class ConnectionErrorCategory {
    None,
    ToolMissing,
    DeviceOffline,
    NoNetwork,
    AuthRequired,
    Unauthorized,
    Timeout,
    MalformedResponse,
    TransportDisconnected,
    Cancelled,
    SystemError
};

struct ConnectionError {
    ConnectionErrorCategory category = ConnectionErrorCategory::None;
    QString code;
    QString userMessage;
    QString suggestedAction;
    bool retryable = false;
    TransportType transport = TransportType::KdeConnect;
    QString deviceId;
    QDateTime occurredAtUtc;

    bool isOk() const noexcept { return category == ConnectionErrorCategory::None; }

    static ConnectionError ok() { return {}; }
    static ConnectionError make(ConnectionErrorCategory cat,
                                const QString &machineCode,
                                const QString &userMsg,
                                const QString &remediation,
                                bool isRetryable,
                                TransportType tr,
                                const QString &devId = QString())
    {
        return {cat, machineCode, userMsg, remediation, isRetryable, tr, devId, QDateTime::currentDateTimeUtc()};
    }
};

struct TransportConnectionStatus {
    TransportType transport = TransportType::KdeConnect;
    QString transportDeviceId;
    ConnectionState state = ConnectionState::Disconnected;
    ConnectionQuality quality = ConnectionQuality::Unknown;
    int latencyMs = -1; // -1 = not measured (never faked)
    QDateTime lastSuccessfulCommsUtc;
    QDateTime lastDiscoveredUtc;
    ConnectionError lastError;
    int reconnectAttempt = 0;
    int maxReconnectAttempts = 5;
    bool reconnectPaused = false;
};

inline QString connectionStateToString(ConnectionState st)
{
    switch (st) {
    case ConnectionState::Disconnected: return QStringLiteral("disconnected");
    case ConnectionState::Discovering: return QStringLiteral("discovering");
    case ConnectionState::Connecting: return QStringLiteral("connecting");
    case ConnectionState::Connected: return QStringLiteral("connected");
    case ConnectionState::Degraded: return QStringLiteral("degraded");
    case ConnectionState::Reconnecting: return QStringLiteral("reconnecting");
    case ConnectionState::AuthenticationRequired: return QStringLiteral("authentication_required");
    case ConnectionState::Unauthorized: return QStringLiteral("unauthorized");
    case ConnectionState::Unavailable: return QStringLiteral("unavailable");
    case ConnectionState::Error: return QStringLiteral("error");
    }
    return QStringLiteral("disconnected");
}

inline QString connectionStateToUserLabel(ConnectionState st)
{
    switch (st) {
    case ConnectionState::Disconnected: return QStringLiteral("Bağlı Değil");
    case ConnectionState::Discovering: return QStringLiteral("Keşfediliyor");
    case ConnectionState::Connecting: return QStringLiteral("Bağlanıyor");
    case ConnectionState::Connected: return QStringLiteral("Bağlı");
    case ConnectionState::Degraded: return QStringLiteral("Zayıf Bağlantı");
    case ConnectionState::Reconnecting: return QStringLiteral("Yeniden Bağlanıyor");
    case ConnectionState::AuthenticationRequired: return QStringLiteral("Kimlik Doğrulama Gerekli");
    case ConnectionState::Unauthorized: return QStringLiteral("Yetkisiz Erişim");
    case ConnectionState::Unavailable: return QStringLiteral("Kullanılamıyor");
    case ConnectionState::Error: return QStringLiteral("Hata");
    }
    return QStringLiteral("Bağlı Değil");
}

inline QString connectionQualityToUserLabel(ConnectionQuality q)
{
    switch (q) {
    case ConnectionQuality::Unknown: return QStringLiteral("Bilinmiyor");
    case ConnectionQuality::Poor: return QStringLiteral("Zayıf");
    case ConnectionQuality::Fair: return QStringLiteral("Orta");
    case ConnectionQuality::Good: return QStringLiteral("İyi");
    case ConnectionQuality::Excellent: return QStringLiteral("Mükemmel");
    }
    return QStringLiteral("Bilinmiyor");
}

} // namespace zethropol::devicecenter

#pragma once

#include "FlightTypes.h"

#include <QDateTime>
#include <QHash>
#include <QString>
#include <QVector>
#include <functional>

namespace zethropol::airradar {

struct FlightAlertEvent {
    QString id;
    QString kind;        // "squawk-emergency" | "geofence"
    QString severity;    // "critical" | "normal"
    QString icao24;
    QString callsign;
    QString squawk;
    QString title;
    QString body;
    QDateTime triggeredAtUtc;
};

class FlightAlertEngine {
public:
    static constexpr int kMaxHistory = 25;
    static constexpr int kEmergencyCooldownSec = 600;
    static constexpr int kGeofenceCooldownSec = 900;

    using NotifyCallback = std::function<void(const FlightAlertEvent &)>;

    explicit FlightAlertEngine(bool dispatchDesktopNotifications = true);

    static bool isEmergencySquawk(const QString &squawk);
    static QString emergencySquawkLabel(const QString &squawk);

    void setDesktopNotificationsEnabled(bool enabled) { m_dispatchDesktop = enabled; }
    void setNotifyCallbackForTest(NotifyCallback cb) { m_notifyOverride = std::move(cb); }

    /// Evaluates a flight batch and returns newly fired alerts (after cooldown deduplication).
    QVector<FlightAlertEvent> evaluate(const QVector<FlightRecord> &flights,
                                       double centerLat,
                                       double centerLon,
                                       double geofenceRadiusKm,
                                       bool alertsEnabled,
                                       const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

    const QVector<FlightAlertEvent> &history() const { return m_history; }
    void clearHistory();

private:
    void dispatchNotification(const FlightAlertEvent &event) const;

    bool m_dispatchDesktop = true;
    NotifyCallback m_notifyOverride;
    QHash<QString, QDateTime> m_cooldownByKey;
    QVector<FlightAlertEvent> m_history;
};

} // namespace zethropol::airradar

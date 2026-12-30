#include "FlightAlertEngine.h"
#include "Dump1090Provider.h"

#include <QProcess>
#include <QStandardPaths>

namespace zethropol::airradar {

FlightAlertEngine::FlightAlertEngine(bool dispatchDesktopNotifications)
    : m_dispatchDesktop(dispatchDesktopNotifications)
{
}

bool FlightAlertEngine::isEmergencySquawk(const QString &squawk)
{
    const QString s = squawk.trimmed();
    return s == QLatin1String("7500")
           || s == QLatin1String("7600")
           || s == QLatin1String("7700");
}

QString FlightAlertEngine::emergencySquawkLabel(const QString &squawk)
{
    const QString s = squawk.trimmed();
    if (s == QLatin1String("7500")) {
        return QStringLiteral("ACİL 7500 (Kaçırılma)");
    }
    if (s == QLatin1String("7600")) {
        return QStringLiteral("ACİL 7600 (Telsiz Arızası)");
    }
    if (s == QLatin1String("7700")) {
        return QStringLiteral("ACİL 7700 (Genel Acil Durum)");
    }
    return {};
}

QVector<FlightAlertEvent> FlightAlertEngine::evaluate(const QVector<FlightRecord> &flights,
                                                      double centerLat,
                                                      double centerLon,
                                                      double geofenceRadiusKm,
                                                      bool alertsEnabled,
                                                      const QDateTime &nowUtc)
{
    QVector<FlightAlertEvent> newlyTriggered;
    if (!alertsEnabled) {
        return newlyTriggered;
    }

    const QDateTime ts = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();

    for (const FlightRecord &rec : flights) {
        const QString displayCallsign = rec.callsign.isEmpty() ? rec.icao24.toUpper() : rec.callsign;

        // 1. Emergency Squawk detection (7500 / 7600 / 7700)
        if (isEmergencySquawk(rec.squawk)) {
            const QString key = QStringLiteral("squawk:%1:%2").arg(rec.icao24, rec.squawk.trimmed());
            const auto lastIt = m_cooldownByKey.constFind(key);
            if (lastIt == m_cooldownByKey.constEnd() || lastIt.value().secsTo(ts) >= kEmergencyCooldownSec) {
                m_cooldownByKey.insert(key, ts);

                FlightAlertEvent ev;
                ev.id = key;
                ev.kind = QStringLiteral("squawk-emergency");
                ev.severity = QStringLiteral("critical");
                ev.icao24 = rec.icao24;
                ev.callsign = displayCallsign;
                ev.squawk = rec.squawk.trimmed();
                ev.title = QStringLiteral("Air Radar — %1").arg(emergencySquawkLabel(rec.squawk));
                ev.body = QStringLiteral("%1 (%2) | İrtifa: %3 | Konum: %4, %5")
                              .arg(displayCallsign,
                                   rec.icao24.toUpper(),
                                   rec.hasAltitude ? QStringLiteral("%1 ft").arg(rec.altitudeFeet)
                                                   : QStringLiteral("Bilinmiyor"),
                                   QString::number(rec.latitude, 'f', 3),
                                   QString::number(rec.longitude, 'f', 3));
                ev.triggeredAtUtc = ts;

                newlyTriggered.append(ev);
                m_history.prepend(ev);
                dispatchNotification(ev);
            }
        }

        // 2. Geofence proximity alert (when geofenceRadiusKm > 0)
        if (geofenceRadiusKm > 0.0) {
            const double distKm = Dump1090Provider::haversineKm(centerLat, centerLon, rec.latitude, rec.longitude);
            if (distKm <= geofenceRadiusKm) {
                const QString key = QStringLiteral("geofence:%1").arg(rec.icao24);
                const auto lastIt = m_cooldownByKey.constFind(key);
                if (lastIt == m_cooldownByKey.constEnd() || lastIt.value().secsTo(ts) >= kGeofenceCooldownSec) {
                    m_cooldownByKey.insert(key, ts);

                    FlightAlertEvent ev;
                    ev.id = key;
                    ev.kind = QStringLiteral("geofence");
                    ev.severity = QStringLiteral("normal");
                    ev.icao24 = rec.icao24;
                    ev.callsign = displayCallsign;
                    ev.squawk = rec.squawk.trimmed();
                    ev.title = QStringLiteral("Air Radar — Coğrafi Çit Uyarısı (%1 km)")
                                   .arg(QString::number(geofenceRadiusKm, 'f', 0));
                    ev.body = QStringLiteral("%1 (%2) merkeze %3 km mesafede | İrtifa: %4")
                                  .arg(displayCallsign,
                                       rec.icao24.toUpper(),
                                       QString::number(distKm, 'f', 1),
                                       rec.hasAltitude ? QStringLiteral("%1 ft").arg(rec.altitudeFeet)
                                                       : QStringLiteral("Bilinmiyor"));
                    ev.triggeredAtUtc = ts;

                    newlyTriggered.append(ev);
                    m_history.prepend(ev);
                    dispatchNotification(ev);
                }
            }
        }
    }

    if (m_history.size() > kMaxHistory) {
        m_history.resize(kMaxHistory);
    }

    return newlyTriggered;
}

void FlightAlertEngine::clearHistory()
{
    m_history.clear();
    m_cooldownByKey.clear();
}

void FlightAlertEngine::dispatchNotification(const FlightAlertEvent &event) const
{
    if (m_notifyOverride) {
        m_notifyOverride(event);
        return;
    }
    if (!m_dispatchDesktop) {
        return;
    }
    const QString notifyBin = QStandardPaths::findExecutable(QStringLiteral("notify-send"));
    if (notifyBin.isEmpty()) {
        return;
    }
    // notify-send is captured by Zethropol Phone Bridge for Samsung A04S forwarding
    QProcess::startDetached(notifyBin, {
        QStringLiteral("-a"), QStringLiteral("Zethropol Air Radar"),
        QStringLiteral("-u"), event.severity == QLatin1String("critical")
            ? QStringLiteral("critical")
            : QStringLiteral("normal"),
        event.title,
        event.body,
    });
}

} // namespace zethropol::airradar

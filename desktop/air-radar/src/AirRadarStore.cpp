#include "AirRadarStore.h"
#include "Dump1090Provider.h"

#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>

#include <algorithm>

namespace zethropol::airradar {

AirRadarStore::AirRadarStore(const QString &configDirOverride)
{
    if (!configDirOverride.trimmed().isEmpty()) {
        m_configDir = configDirOverride.trimmed();
    } else {
        m_configDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
        if (m_configDir.isEmpty()) {
            m_configDir = QDir::homePath() + QStringLiteral("/.config/zethropol/air-radar");
        }
    }
    m_dbPath = m_configDir + QStringLiteral("/air_radar.sqlite");
}

bool AirRadarStore::ensureSchema(const QString &connectionName) const
{
    QSqlDatabase db = QSqlDatabase::database(connectionName);
    if (!db.isOpen()) {
        return false;
    }
    QSqlQuery q(db);
    return q.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS settings ("
        "  key TEXT PRIMARY KEY,"
        "  value TEXT NOT NULL"
        ")"));
}

AirRadarConfig AirRadarStore::loadConfig() const
{
    AirRadarConfig cfg;
    QDir dir(m_configDir);
    if (!dir.exists()) {
        return cfg;
    }

    const QString connName = QStringLiteral("airradar-load-") + QUuid::createUuid().toString(QUuid::Id128);
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(m_dbPath);
        if (db.open() && ensureSchema(connName)) {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT key, value FROM settings"))) {
                while (q.next()) {
                    const QString k = q.value(0).toString();
                    const QString v = q.value(1).toString();
                    if (k == QLatin1String("centerName") && !v.isEmpty()) {
                        cfg.centerName = v;
                    } else if (k == QLatin1String("centerLat")) {
                        bool ok = false;
                        const double d = v.toDouble(&ok);
                        if (ok && d >= -90.0 && d <= 90.0) cfg.centerLat = d;
                    } else if (k == QLatin1String("centerLon")) {
                        bool ok = false;
                        const double d = v.toDouble(&ok);
                        if (ok && d >= -180.0 && d <= 180.0) cfg.centerLon = d;
                    } else if (k == QLatin1String("radiusKm")) {
                        bool ok = false;
                        const double d = v.toDouble(&ok);
                        if (ok && d >= 10.0 && d <= 450.0) cfg.radiusKm = d;
                    } else if (k == QLatin1String("refreshIntervalSec")) {
                        bool ok = false;
                        const int s = v.toInt(&ok);
                        if (ok) cfg.refreshIntervalSec = std::clamp(s, 10, 300);
                    } else if (k == QLatin1String("mapProviderId") && !v.isEmpty()) {
                        cfg.mapProviderId = v;
                    } else if (k == QLatin1String("customTileHostUrl")) {
                        cfg.customTileHostUrl = v.trimmed();
                    } else if (k == QLatin1String("tileCacheMaxMb")) {
                        bool ok = false;
                        const int mb = v.toInt(&ok);
                        if (ok) cfg.tileCacheMaxMb = std::clamp(mb, 0, 512);
                    } else if (k == QLatin1String("flightProviderMode")) {
                        if (v == QLatin1String("auto")
                            || v == QLatin1String("adsb-lol")
                            || v == QLatin1String("opensky")
                            || v == QLatin1String("dump1090-local")) {
                            cfg.flightProviderMode = v;
                        }
                    } else if (k == QLatin1String("localReceiverUrl")) {
                        if (Dump1090Provider::isValidEndpointUrl(v)) {
                            cfg.localReceiverUrl = v.trimmed();
                        }
                    } else if (k == QLatin1String("alertsEnabled")) {
                        cfg.alertsEnabled = (v != QLatin1String("0") && v.compare(QLatin1String("false"), Qt::CaseInsensitive) != 0);
                    } else if (k == QLatin1String("geofenceRadiusKm")) {
                        bool ok = false;
                        const double d = v.toDouble(&ok);
                        if (ok && d >= 0.0 && d <= 250.0) {
                            cfg.geofenceRadiusKm = d;
                        }
                    } else if (k == QLatin1String("watchlist")) {
                        cfg.watchlist.clear();
                        const QStringList parts = v.split(QLatin1Char(','), Qt::SkipEmptyParts);
                        for (const QString &p : parts) {
                            const QString clean = p.trimmed().toUpper();
                            if (!clean.isEmpty() && !cfg.watchlist.contains(clean)) {
                                cfg.watchlist.append(clean);
                            }
                        }
                    }
                }
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(connName);
    return cfg;
}

bool AirRadarStore::saveConfig(const AirRadarConfig &config) const
{
    QDir dir(m_configDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    bool saved = false;
    const QString connName = QStringLiteral("airradar-save-") + QUuid::createUuid().toString(QUuid::Id128);
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(m_dbPath);
        if (db.open() && ensureSchema(connName)) {
            db.transaction();
            QSqlQuery q(db);
            q.prepare(QStringLiteral("INSERT OR REPLACE INTO settings (key, value) VALUES (?, ?)"));

            const QVector<QPair<QString, QString>> rows = {
                {QStringLiteral("centerName"), config.centerName},
                {QStringLiteral("centerLat"), QString::number(config.centerLat, 'f', 6)},
                {QStringLiteral("centerLon"), QString::number(config.centerLon, 'f', 6)},
                {QStringLiteral("radiusKm"), QString::number(config.radiusKm, 'f', 1)},
                {QStringLiteral("refreshIntervalSec"), QString::number(std::clamp(config.refreshIntervalSec, 10, 300))},
                {QStringLiteral("mapProviderId"), config.mapProviderId},
                {QStringLiteral("customTileHostUrl"), config.customTileHostUrl.isEmpty() ? QStringLiteral("") : config.customTileHostUrl},
                {QStringLiteral("tileCacheMaxMb"), QString::number(std::clamp(config.tileCacheMaxMb, 0, 512))},
                {QStringLiteral("flightProviderMode"), config.flightProviderMode},
                {QStringLiteral("localReceiverUrl"), config.localReceiverUrl},
                {QStringLiteral("alertsEnabled"), config.alertsEnabled ? QStringLiteral("1") : QStringLiteral("0")},
                {QStringLiteral("geofenceRadiusKm"), QString::number(std::clamp(config.geofenceRadiusKm, 0.0, 250.0), 'f', 1)},
                {QStringLiteral("watchlist"), config.watchlist.isEmpty() ? QStringLiteral("") : config.watchlist.join(QLatin1Char(','))},
            };

            saved = true;
            for (const auto &row : rows) {
                q.bindValue(0, row.first);
                q.bindValue(1, row.second);
                if (!q.exec()) {
                    saved = false;
                    break;
                }
            }
            if (saved) {
                saved = db.commit();
            } else {
                db.rollback();
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(connName);
    return saved;
}

} // namespace zethropol::airradar

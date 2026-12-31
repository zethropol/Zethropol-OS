#include "AirRadarModel.h"
#include "AirlineEnrichment.h"
#include "Dump1090Provider.h"
#include "FailoverFlightProvider.h"
#include "TurkeyAirspaceData.h"
#include "TurkeyRegionsData.h"

#include <QDir>
#include <QPointF>
#include <QStandardPaths>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace zethropol::airradar {

namespace {

QString unknownLabel()
{
    return QStringLiteral("Bilinmiyor");
}

QString formatAltitude(const FlightRecord &rec)
{
    if (!rec.hasAltitude) {
        return unknownLabel();
    }
    return QStringLiteral("%1 ft").arg(rec.altitudeFeet);
}

QString formatGroundSpeed(const FlightRecord &rec)
{
    if (!rec.hasGroundSpeed) {
        return unknownLabel();
    }
    return QStringLiteral("%1 kt").arg(QString::number(rec.groundSpeedKnots, 'f', 0));
}

QString formatHeading(const FlightRecord &rec)
{
    if (!rec.hasHeading) {
        return unknownLabel();
    }
    return QStringLiteral("%1°").arg(QString::number(rec.headingDeg, 'f', 0));
}

QString formatVerticalRate(const FlightRecord &rec)
{
    if (!rec.hasVerticalRate) {
        return unknownLabel();
    }
    const QString sign = rec.verticalRateFpm > 0 ? QStringLiteral("+") : QString();
    return QStringLiteral("%1%2 fpm").arg(sign).arg(rec.verticalRateFpm);
}

QString formatLastSeen(const QDateTime &dtUtc)
{
    if (!dtUtc.isValid()) {
        return unknownLabel();
    }
    return dtUtc.toLocalTime().toString(QStringLiteral("HH:mm:ss"));
}

} // namespace

AirRadarModel::AirRadarModel(std::unique_ptr<IFlightProvider> provider,
                             const QString &configDirOverride,
                             bool autoStartPolling,
                             QObject *parent)
    : QAbstractListModel(parent)
    , m_store(configDirOverride)
    , m_config(m_store.loadConfig())
    , m_provider(provider ? std::move(provider) : std::make_unique<FailoverFlightProvider>())
    , m_alertEngine(autoStartPolling)
    , m_autoPolling(autoStartPolling)
{
    if (auto *failover = qobject_cast<FailoverFlightProvider *>(m_provider.get())) {
        failover->setLocalReceiverUrl(m_config.localReceiverUrl);
        failover->setMode(m_config.flightProviderMode);
    }
    if (m_provider) {
        m_activeProviderId = m_provider->providerId();
        m_activeProviderName = m_provider->displayName();
    }
    if (!configDirOverride.trimmed().isEmpty()) {
        m_tileCacheDir = configDirOverride.trimmed() + QStringLiteral("/tiles");
    } else {
        const QString cacheBase = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        m_tileCacheDir = (!cacheBase.isEmpty() ? cacheBase : (QDir::homePath() + QStringLiteral("/.cache/zethropol-air-radar")))
                         + QStringLiteral("/tiles");
    }
    m_config.customTileHostUrl = normalizeTileHostUrl(m_config.customTileHostUrl);
    m_airports = {
        {QStringLiteral("LTFM"), QStringLiteral("IST"), QStringLiteral("İstanbul Havalimanı"), 41.2753, 28.7519},
        {QStringLiteral("LTFJ"), QStringLiteral("SAW"), QStringLiteral("Sabiha Gökçen"), 40.8986, 29.3092},
        {QStringLiteral("LTBA"), QStringLiteral("ISL"), QStringLiteral("Atatürk Havalimanı"), 40.9769, 28.8146},
        {QStringLiteral("LTBR"), QStringLiteral("YEI"), QStringLiteral("Bursa Yenişehir"), 40.2552, 29.5626},
        {QStringLiteral("LTBQ"), QStringLiteral("KCO"), QStringLiteral("Kocaeli Cengiz Topel"), 40.7350, 30.0833},
        {QStringLiteral("LTBU"), QStringLiteral("TEQ"), QStringLiteral("Tekirdağ Çorlu"), 41.1383, 27.9191},
        {QStringLiteral("LTBH"), QStringLiteral("CKZ"), QStringLiteral("Çanakkale Havalimanı"), 40.1377, 26.4268},
        {QStringLiteral("LTFD"), QStringLiteral("EDO"), QStringLiteral("Balıkesir Koca Seyit"), 39.5546, 27.0138},
        {QStringLiteral("LTBF"), QStringLiteral("BZI"), QStringLiteral("Balıkesir Merkez"), 39.6193, 27.9260},
        {QStringLiteral("LTAC"), QStringLiteral("ESB"), QStringLiteral("Ankara Esenboğa"), 40.1281, 32.9951},
        {QStringLiteral("LTBJ"), QStringLiteral("ADB"), QStringLiteral("İzmir Adnan Menderes"), 38.2924, 27.1570},
        {QStringLiteral("LTAI"), QStringLiteral("AYT"), QStringLiteral("Antalya Havalimanı"), 36.8987, 30.8005},
        {QStringLiteral("LTFE"), QStringLiteral("BJV"), QStringLiteral("Milas-Bodrum"), 37.2506, 27.6643},
        {QStringLiteral("LTBS"), QStringLiteral("DLM"), QStringLiteral("Dalaman Havalimanı"), 36.7131, 28.7925},
        {QStringLiteral("LTAF"), QStringLiteral("ADA"), QStringLiteral("Adana / Çukurova"), 36.9822, 35.2804},
        {QStringLiteral("LTCG"), QStringLiteral("TZX"), QStringLiteral("Trabzon Havalimanı"), 40.9951, 39.7897},
        {QStringLiteral("LTFH"), QStringLiteral("SZF"), QStringLiteral("Samsun Çarşamba"), 41.2545, 36.5671},
        {QStringLiteral("LTAJ"), QStringLiteral("GZT"), QStringLiteral("Gaziantep Havalimanı"), 36.9472, 37.4787},
        {QStringLiteral("LTAU"), QStringLiteral("ASR"), QStringLiteral("Kayseri Erkilet"), 38.7704, 35.4954},
        {QStringLiteral("LTAN"), QStringLiteral("KYA"), QStringLiteral("Konya Havalimanı"), 37.9790, 32.5619},
        {QStringLiteral("LTCE"), QStringLiteral("ERZ"), QStringLiteral("Erzurum Havalimanı"), 39.9565, 41.1702},
        {QStringLiteral("LTCI"), QStringLiteral("VAN"), QStringLiteral("Van Ferit Melen"), 38.4682, 43.3323},
        {QStringLiteral("LTCC"), QStringLiteral("DIY"), QStringLiteral("Diyarbakır Havalimanı"), 37.8939, 40.2010},
        {QStringLiteral("LTCA"), QStringLiteral("EZS"), QStringLiteral("Elazığ Havalimanı"), 38.6069, 39.2914},
        {QStringLiteral("LTCS"), QStringLiteral("GNY"), QStringLiteral("Şanlıurfa GAP"), 37.4456, 38.8475},
    };

    for (const TurkeyCityPreset &c : kTurkeyCityPresets) {
        if (QString::fromUtf8(c.name).compare(m_config.centerName, Qt::CaseInsensitive) == 0) {
            m_selectedRegion = QString::fromUtf8(c.region);
            break;
        }
    }

    connect(m_provider.get(), &IFlightProvider::fetchCompleted,
            this, &AirRadarModel::applyProviderResult);

    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &AirRadarModel::refreshNow);

    m_staleTimer.setInterval(5000);
    connect(&m_staleTimer, &QTimer::timeout, this, [this]() {
        evaluateStaleState(QDateTime::currentDateTimeUtc());
    });
    m_staleTimer.start();

    if (m_autoPolling) {
        QTimer::singleShot(0, this, &AirRadarModel::refreshNow);
    }
}

AirRadarModel::~AirRadarModel()
{
    m_pollTimer.stop();
    m_staleTimer.stop();
    if (m_provider) {
        m_provider->cancel();
    }
}

int AirRadarModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_filteredIndices.size();
}

QVariant AirRadarModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filteredIndices.size()) {
        return {};
    }
    const FlightRecord &rec = m_flights[m_filteredIndices[index.row()]];
    switch (role) {
    case Icao24Role:
        return rec.icao24;
    case CallsignRole:
        return rec.callsign.isEmpty() ? unknownLabel() : rec.callsign;
    case ModelRole:
        return rec.aircraftModel.isEmpty() ? unknownLabel() : rec.aircraftModel;
    case OperatorRole:
        return rec.operatorName.isEmpty() ? unknownLabel() : rec.operatorName;
    case AltitudeTextRole:
        return formatAltitude(rec);
    case GroundSpeedTextRole:
        return formatGroundSpeed(rec);
    case HeadingDegRole:
        return rec.hasHeading ? rec.headingDeg : 0.0;
    case HasHeadingRole:
        return rec.hasHeading;
    case VerticalRateTextRole:
        return formatVerticalRate(rec);
    case LatitudeRole:
        return rec.latitude;
    case LongitudeRole:
        return rec.longitude;
    case LastSeenTextRole:
        return formatLastSeen(rec.lastSeenUtc);
    case TrailRole: {
        QVariantList pts;
        for (const TrackPoint &pt : rec.trail) {
            pts.append(QVariantMap{
                {QStringLiteral("lat"), pt.latitude},
                {QStringLiteral("lon"), pt.longitude},
            });
        }
        return pts;
    }
    case SelectedRole:
        return rec.icao24 == m_selectedIcao24;
    case SquawkRole:
        return rec.squawk.isEmpty() ? unknownLabel() : rec.squawk;
    case IsEmergencyRole:
        return FlightAlertEngine::isEmergencySquawk(rec.squawk);
    case WatchedRole:
        return isWatched(rec.icao24, rec.callsign);
    default:
        return {};
    }
}

QHash<int, QByteArray> AirRadarModel::roleNames() const
{
    return {
        {Icao24Role, "icao24"},
        {CallsignRole, "callsign"},
        {ModelRole, "aircraftModel"},
        {OperatorRole, "operatorName"},
        {AltitudeTextRole, "altitudeText"},
        {GroundSpeedTextRole, "groundSpeedText"},
        {HeadingDegRole, "headingDeg"},
        {HasHeadingRole, "hasHeading"},
        {VerticalRateTextRole, "verticalRateText"},
        {LatitudeRole, "latitude"},
        {LongitudeRole, "longitude"},
        {LastSeenTextRole, "lastSeenText"},
        {TrailRole, "trail"},
        {SelectedRole, "selected"},
        {SquawkRole, "squawk"},
        {IsEmergencyRole, "isEmergency"},
        {WatchedRole, "isWatched"},
    };
}

void AirRadarModel::setViewMode(const QString &mode)
{
    const QString normalized = (mode == QLatin1String("radar")) ? QStringLiteral("radar") : QStringLiteral("map");
    if (m_viewMode == normalized) {
        return;
    }
    // Switching between Map and Retro Radar reuses normalized flights without triggering a new API call.
    m_viewMode = normalized;
    emit viewModeChanged();
}

void AirRadarModel::setRadiusKm(double km)
{
    const double clamped = std::clamp(km, 20.0, 450.0);
    if (std::abs(m_config.radiusKm - clamped) < 0.1) {
        return;
    }
    m_config.radiusKm = clamped;
    m_store.saveConfig(m_config);
    emit configChanged();
}

void AirRadarModel::setRefreshIntervalSec(int sec)
{
    const int clamped = std::clamp(sec, 10, 300);
    if (m_config.refreshIntervalSec == clamped) {
        return;
    }
    m_config.refreshIntervalSec = clamped;
    m_store.saveConfig(m_config);
    emit configChanged();
    if (m_autoPolling && !m_loading) {
        scheduleNextPoll(m_config.refreshIntervalSec);
    }
}

void AirRadarModel::setMapProviderId(const QString &id)
{
    const QString trimmed = id.trimmed();
    if (trimmed.isEmpty() || m_config.mapProviderId == trimmed) {
        return;
    }
    m_config.mapProviderId = trimmed;
    m_store.saveConfig(m_config);
    emit configChanged();
}

QString AirRadarModel::normalizeTileHostUrl(const QString &rawUrl)
{
    const QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    const QUrl parsed(trimmed);
    if (!parsed.isValid()) {
        return {};
    }
    const QString scheme = parsed.scheme().toLower();
    if ((scheme != QLatin1String("http") && scheme != QLatin1String("https"))
        || parsed.host().isEmpty()) {
        return {};
    }
    QString out = parsed.toString(QUrl::RemoveFragment | QUrl::RemoveQuery);
    if (!out.endsWith(QLatin1Char('/'))) {
        out.append(QLatin1Char('/'));
    }
    return out;
}

void AirRadarModel::setCustomTileHostUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    const QString normalized = trimmed.isEmpty() ? QString() : normalizeTileHostUrl(trimmed);
    if (!trimmed.isEmpty() && normalized.isEmpty()) {
        return;
    }
    if (m_config.customTileHostUrl == normalized) {
        return;
    }
    m_config.customTileHostUrl = normalized;
    m_store.saveConfig(m_config);
    emit configChanged();
}

QString AirRadarModel::effectiveTileHostUrl() const
{
    if (m_config.mapProviderId == QLatin1String("offline-vector")) {
        return {};
    }
    if (m_config.mapProviderId == QLatin1String("custom-tile") && !m_config.customTileHostUrl.isEmpty()) {
        return m_config.customTileHostUrl;
    }
    return QStringLiteral("https://tile.openstreetmap.org/");
}

void AirRadarModel::setTileCacheMaxMb(int mb)
{
    const int clamped = std::clamp(mb, 0, 512);
    if (m_config.tileCacheMaxMb == clamped) {
        return;
    }
    m_config.tileCacheMaxMb = clamped;
    m_store.saveConfig(m_config);
    emit configChanged();
}

QVariantList AirRadarModel::turkeyCoastline() const
{
    QVariantList out;
    out.reserve(static_cast<qsizetype>(kTurkeyCoastlinePolygon.size()));
    for (const GeoVertex &v : kTurkeyCoastlinePolygon) {
        out.append(QVariantMap{
            {QStringLiteral("lat"), v.lat},
            {QStringLiteral("lon"), v.lon},
        });
    }
    return out;
}

QVariantList AirRadarModel::turkeyAirCorridors() const
{
    QVariantList out;
    out.reserve(static_cast<qsizetype>(kTurkeyAirCorridors.size()));
    for (const AirCorridorDef &c : kTurkeyAirCorridors) {
        out.append(QVariantMap{
            {QStringLiteral("id"), QString::fromUtf8(c.id)},
            {QStringLiteral("label"), QString::fromUtf8(c.label)},
            {QStringLiteral("fromLat"), c.fromLat},
            {QStringLiteral("fromLon"), c.fromLon},
            {QStringLiteral("toLat"), c.toLat},
            {QStringLiteral("toLon"), c.toLon},
        });
    }
    return out;
}

bool AirRadarModel::clearTileCache()
{
    QDir dir(m_tileCacheDir);
    if (!dir.exists()) {
        return true;
    }
    return dir.removeRecursively();
}

void AirRadarModel::setFlightProviderMode(const QString &mode)
{
    QString normalized = mode.trimmed().toLower();
    if (normalized != QLatin1String("auto")
        && normalized != QLatin1String("adsb-lol")
        && normalized != QLatin1String("opensky")
        && normalized != QLatin1String("dump1090-local")) {
        normalized = QStringLiteral("auto");
    }
    if (m_config.flightProviderMode == normalized) {
        return;
    }
    m_config.flightProviderMode = normalized;
    m_store.saveConfig(m_config);
    if (auto *failover = qobject_cast<FailoverFlightProvider *>(m_provider.get())) {
        failover->setMode(normalized);
        m_activeProviderId = failover->activeProviderId();
        m_activeProviderName = failover->activeProviderName();
        m_failoverActive = failover->failoverActive();
    }
    emit configChanged();
    emit statusChanged();
    if (!m_paused && m_autoPolling) {
        m_loading = false;
        refreshNow();
    }
}

void AirRadarModel::setLocalReceiverUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    if (!Dump1090Provider::isValidEndpointUrl(trimmed) || m_config.localReceiverUrl == trimmed) {
        return;
    }
    m_config.localReceiverUrl = trimmed;
    m_store.saveConfig(m_config);
    if (auto *failover = qobject_cast<FailoverFlightProvider *>(m_provider.get())) {
        failover->setLocalReceiverUrl(trimmed);
    }
    emit configChanged();
}

void AirRadarModel::setAlertsEnabled(bool enabled)
{
    if (m_config.alertsEnabled == enabled) {
        return;
    }
    m_config.alertsEnabled = enabled;
    m_store.saveConfig(m_config);
    emit configChanged();
}

void AirRadarModel::setGeofenceRadiusKm(double km)
{
    const double clamped = std::clamp(km, 0.0, 250.0);
    if (std::abs(m_config.geofenceRadiusKm - clamped) < 0.1) {
        return;
    }
    m_config.geofenceRadiusKm = clamped;
    m_store.saveConfig(m_config);
    emit configChanged();
}

QVariantList AirRadarModel::activeAlerts() const
{
    QVariantList out;
    const auto &hist = m_alertEngine.history();
    out.reserve(hist.size());
    for (const FlightAlertEvent &ev : hist) {
        out.append(QVariantMap{
            {QStringLiteral("id"), ev.id},
            {QStringLiteral("kind"), ev.kind},
            {QStringLiteral("severity"), ev.severity},
            {QStringLiteral("icao24"), ev.icao24},
            {QStringLiteral("callsign"), ev.callsign},
            {QStringLiteral("squawk"), ev.squawk},
            {QStringLiteral("title"), ev.title},
            {QStringLiteral("body"), ev.body},
            {QStringLiteral("timeText"), formatLastSeen(ev.triggeredAtUtc)},
        });
    }
    return out;
}

void AirRadarModel::selectFirstEmergency()
{
    for (const FlightRecord &rec : m_flights) {
        if (FlightAlertEngine::isEmergencySquawk(rec.squawk)) {
            selectAircraft(rec.icao24);
            return;
        }
    }
}

void AirRadarModel::clearAlerts()
{
    m_alertEngine.clearHistory();
    emit alertsChanged();
}

void AirRadarModel::setWatchlistOnly(bool only)
{
    if (m_watchlistOnly == only) {
        return;
    }
    m_watchlistOnly = only;
    rebuildFilteredIndices();
    emit filterChanged();
}

bool AirRadarModel::addToWatchlist(const QString &token)
{
    const QString norm = token.trimmed().toUpper();
    if (norm.isEmpty() || m_config.watchlist.contains(norm)) {
        return false;
    }
    m_config.watchlist.append(norm);
    m_store.saveConfig(m_config);
    m_watchedActiveCount = 0;
    for (const FlightRecord &rec : m_flights) {
        if (isWatched(rec.icao24, rec.callsign)) {
            ++m_watchedActiveCount;
        }
    }
    emit watchlistChanged();
    emit selectionChanged();
    rebuildFilteredIndices();
    return true;
}

bool AirRadarModel::removeFromWatchlist(const QString &token)
{
    const QString norm = token.trimmed().toUpper();
    if (norm.isEmpty() || !m_config.watchlist.removeOne(norm)) {
        return false;
    }
    m_store.saveConfig(m_config);
    m_watchedActiveCount = 0;
    for (const FlightRecord &rec : m_flights) {
        if (isWatched(rec.icao24, rec.callsign)) {
            ++m_watchedActiveCount;
        }
    }
    emit watchlistChanged();
    emit selectionChanged();
    rebuildFilteredIndices();
    return true;
}

bool AirRadarModel::toggleWatchlist(const QString &token)
{
    const QString norm = token.trimmed().toUpper();
    if (norm.isEmpty()) {
        return false;
    }
    if (m_config.watchlist.contains(norm)) {
        removeFromWatchlist(norm);
        return false;
    }
    addToWatchlist(norm);
    return true;
}

bool AirRadarModel::isWatched(const QString &icao24, const QString &callsign) const
{
    if (m_config.watchlist.isEmpty()) {
        return false;
    }
    const QString icaoUp = icao24.trimmed().toUpper();
    const QString csUp = callsign.trimmed().toUpper();
    for (const QString &entry : m_config.watchlist) {
        if (!icaoUp.isEmpty() && entry == icaoUp) {
            return true;
        }
        if (!csUp.isEmpty() && (csUp == entry || csUp.startsWith(entry))) {
            return true;
        }
    }
    return false;
}

QStringList AirRadarModel::availableFlightProviders() const
{
    return {
        QStringLiteral("auto"),
        QStringLiteral("adsb-lol"),
        QStringLiteral("opensky"),
        QStringLiteral("dump1090-local"),
    };
}

QString AirRadarModel::providerName() const
{
    if (!m_activeProviderName.isEmpty()) {
        return m_activeProviderName;
    }
    return m_provider ? m_provider->displayName() : QStringLiteral("Yok");
}

QString AirRadarModel::lastUpdatedText() const
{
    return m_lastSuccessfulFetchUtc.isValid()
        ? m_lastSuccessfulFetchUtc.toLocalTime().toString(QStringLiteral("HH:mm:ss"))
        : unknownLabel();
}

QVariantMap AirRadarModel::flightToVariantMap(const FlightRecord &rec) const
{
    QVariantList trailList;
    QVariantList telemetryProfile;
    for (const TrackPoint &pt : rec.trail) {
        trailList.append(QVariantMap{
            {QStringLiteral("lat"), pt.latitude},
            {QStringLiteral("lon"), pt.longitude},
        });
        telemetryProfile.append(QVariantMap{
            {QStringLiteral("alt"), pt.altitudeFeet},
            {QStringLiteral("gs"), pt.groundSpeedKnots},
            {QStringLiteral("ts"), pt.timestampMs},
        });
    }
    const bool isEmerg = FlightAlertEngine::isEmergencySquawk(rec.squawk);
    const bool watched = isWatched(rec.icao24, rec.callsign);
    return {
        {QStringLiteral("icao24"), rec.icao24.toUpper()},
        {QStringLiteral("rawIcao24"), rec.icao24},
        {QStringLiteral("callsign"), rec.callsign.isEmpty() ? unknownLabel() : rec.callsign},
        {QStringLiteral("squawk"), rec.squawk.isEmpty() ? unknownLabel() : rec.squawk},
        {QStringLiteral("isEmergency"), isEmerg},
        {QStringLiteral("isWatched"), watched},
        {QStringLiteral("emergencyLabel"), FlightAlertEngine::emergencySquawkLabel(rec.squawk)},
        {QStringLiteral("aircraftModel"), rec.aircraftModel.isEmpty() ? unknownLabel() : rec.aircraftModel},
        {QStringLiteral("operatorName"), rec.operatorName.isEmpty() ? unknownLabel() : rec.operatorName},
        {QStringLiteral("altitudeText"), formatAltitude(rec)},
        {QStringLiteral("groundSpeedText"), formatGroundSpeed(rec)},
        {QStringLiteral("headingText"), formatHeading(rec)},
        {QStringLiteral("headingDeg"), rec.hasHeading ? rec.headingDeg : 0.0},
        {QStringLiteral("hasHeading"), rec.hasHeading},
        {QStringLiteral("verticalRateText"), formatVerticalRate(rec)},
        {QStringLiteral("latitude"), rec.latitude},
        {QStringLiteral("longitude"), rec.longitude},
        {QStringLiteral("coordsText"), QStringLiteral("%1, %2")
            .arg(QString::number(rec.latitude, 'f', 4), QString::number(rec.longitude, 'f', 4))},
        {QStringLiteral("lastSeenText"), formatLastSeen(rec.lastSeenUtc)},
        {QStringLiteral("trailCount"), rec.trail.size()},
        {QStringLiteral("trail"), trailList},
        {QStringLiteral("telemetryProfile"), telemetryProfile},
    };
}

QVariantMap AirRadarModel::selectedFlight() const
{
    if (m_selectedIcao24.isEmpty()) {
        return {};
    }
    for (const FlightRecord &rec : m_flights) {
        if (rec.icao24 == m_selectedIcao24) {
            return flightToVariantMap(rec);
        }
    }
    return {};
}

QVariantList AirRadarModel::airports() const
{
    QVariantList list;
    for (const AirportMarker &ap : m_airports) {
        list.append(QVariantMap{
            {QStringLiteral("icao"), ap.icao},
            {QStringLiteral("iata"), ap.iata},
            {QStringLiteral("name"), ap.name},
            {QStringLiteral("latitude"), ap.latitude},
            {QStringLiteral("longitude"), ap.longitude},
        });
    }
    return list;
}

void AirRadarModel::setSearchQuery(const QString &q)
{
    const QString trimmed = q.trimmed();
    if (m_searchQuery == trimmed) {
        return;
    }
    m_searchQuery = trimmed;
    rebuildFilteredIndices();
    emit filterChanged();
}

void AirRadarModel::setModelFilter(const QString &m)
{
    const QString trimmed = m.trimmed();
    if (m_modelFilter == trimmed) {
        return;
    }
    m_modelFilter = trimmed;
    rebuildFilteredIndices();
    emit filterChanged();
}

void AirRadarModel::setMinAltitudeFt(int ft)
{
    const int clamped = std::clamp(ft, 0, 50000);
    if (m_minAltitudeFt == clamped) {
        return;
    }
    m_minAltitudeFt = clamped;
    rebuildFilteredIndices();
    emit filterChanged();
}

void AirRadarModel::setMaxAltitudeFt(int ft)
{
    const int clamped = std::clamp(ft, 0, 50000);
    if (m_maxAltitudeFt == clamped) {
        return;
    }
    m_maxAltitudeFt = clamped;
    rebuildFilteredIndices();
    emit filterChanged();
}

QStringList AirRadarModel::regions() const
{
    QStringList out;
    out.reserve(static_cast<qsizetype>(kTurkeyRegions.size()));
    for (const char *r : kTurkeyRegions) {
        out.append(QString::fromUtf8(r));
    }
    return out;
}

void AirRadarModel::setSelectedRegion(const QString &regionName)
{
    const QString target = regionName.trimmed();
    if (target.isEmpty()) {
        return;
    }
    for (const char *r : kTurkeyRegions) {
        const QString reg = QString::fromUtf8(r);
        if (reg.compare(target, Qt::CaseInsensitive) == 0) {
            if (m_selectedRegion == reg) {
                return;
            }
            m_selectedRegion = reg;
            const QString defaultCity = (reg == QStringLiteral("Tüm Türkiye"))
                ? QStringLiteral("Tüm Türkiye")
                : (reg + QStringLiteral(" (Tümü)"));
            if (!selectCity(defaultCity)) {
                emit configChanged();
            }
            return;
        }
    }
}

QVariantList AirRadarModel::allCities() const
{
    QVariantList out;
    out.reserve(static_cast<qsizetype>(std::size(kTurkeyCityPresets)));
    for (const TurkeyCityPreset &c : kTurkeyCityPresets) {
        out.append(QVariantMap{
            {QStringLiteral("region"), QString::fromUtf8(c.region)},
            {QStringLiteral("name"), QString::fromUtf8(c.name)},
            {QStringLiteral("lat"), c.lat},
            {QStringLiteral("lon"), c.lon},
            {QStringLiteral("radiusKm"), c.radiusKm},
        });
    }
    return out;
}

QVariantList AirRadarModel::regionCities() const
{
    QVariantList out;
    const bool showAll = (m_selectedRegion == QStringLiteral("Tüm Türkiye"));
    for (const TurkeyCityPreset &c : kTurkeyCityPresets) {
        const QString reg = QString::fromUtf8(c.region);
        const QString name = QString::fromUtf8(c.name);
        if (showAll) {
            if (name.endsWith(QStringLiteral("(Tümü)"))) {
                continue;
            }
        } else if (reg != m_selectedRegion) {
            continue;
        }
        out.append(QVariantMap{
            {QStringLiteral("region"), reg},
            {QStringLiteral("name"), name},
            {QStringLiteral("lat"), c.lat},
            {QStringLiteral("lon"), c.lon},
            {QStringLiteral("radiusKm"), c.radiusKm},
        });
    }
    return out;
}

QVariantList AirRadarModel::marmaraCities() const
{
    QVariantList out;
    for (const TurkeyCityPreset &c : kTurkeyCityPresets) {
        if (QString::fromUtf8(c.region) == QLatin1String("Marmara")) {
            out.append(QVariantMap{
                {QStringLiteral("region"), QStringLiteral("Marmara")},
                {QStringLiteral("name"), QString::fromUtf8(c.name)},
                {QStringLiteral("lat"), c.lat},
                {QStringLiteral("lon"), c.lon},
                {QStringLiteral("radiusKm"), c.radiusKm},
            });
        }
    }
    return out;
}

bool AirRadarModel::selectCity(const QString &cityName)
{
    const QString target = cityName.trimmed();
    if (target.isEmpty()) {
        return false;
    }
    for (const TurkeyCityPreset &c : kTurkeyCityPresets) {
        const QString name = QString::fromUtf8(c.name);
        if (name.compare(target, Qt::CaseInsensitive) == 0) {
            const QString reg = QString::fromUtf8(c.region);
            const bool unchanged = (m_config.centerName == name)
                                   && (m_selectedRegion == reg)
                                   && (std::abs(m_config.centerLat - c.lat) < 1e-6)
                                   && (std::abs(m_config.centerLon - c.lon) < 1e-6)
                                   && (std::abs(m_config.radiusKm - c.radiusKm) < 1e-3);
            if (unchanged) {
                return true;
            }
            m_selectedRegion = reg;
            m_config.centerName = name;
            m_config.centerLat = c.lat;
            m_config.centerLon = c.lon;
            m_config.radiusKm = c.radiusKm;
            m_store.saveConfig(m_config);
            if (m_followSelected) {
                m_followSelected = false;
                emit selectionChanged();
            }
            emit configChanged();
            if (!m_paused && m_autoPolling) {
                refreshNow();
            }
            return true;
        }
    }
    return false;
}

void AirRadarModel::clearFilters()
{
    const bool changed = !m_searchQuery.isEmpty() || !m_modelFilter.isEmpty()
                         || m_minAltitudeFt != 0 || m_maxAltitudeFt != 50000
                         || m_watchlistOnly;
    if (!changed) {
        return;
    }
    m_searchQuery.clear();
    m_modelFilter.clear();
    m_minAltitudeFt = 0;
    m_maxAltitudeFt = 50000;
    m_watchlistOnly = false;
    rebuildFilteredIndices();
    emit filterChanged();
}

bool AirRadarModel::matchesFilters(const FlightRecord &rec) const
{
    if (m_watchlistOnly && !isWatched(rec.icao24, rec.callsign)) {
        return false;
    }
    if (!m_searchQuery.isEmpty()) {
        const bool matchCallsign = rec.callsign.contains(m_searchQuery, Qt::CaseInsensitive);
        const bool matchIcao = rec.icao24.contains(m_searchQuery, Qt::CaseInsensitive);
        if (!matchCallsign && !matchIcao) {
            return false;
        }
    }
    if (!m_modelFilter.isEmpty()) {
        if (!rec.aircraftModel.contains(m_modelFilter, Qt::CaseInsensitive)) {
            return false;
        }
    }
    if (m_minAltitudeFt > 0 || m_maxAltitudeFt < 50000) {
        if (!rec.hasAltitude) {
            return false;
        }
        if (rec.altitudeFeet < m_minAltitudeFt || rec.altitudeFeet > m_maxAltitudeFt) {
            return false;
        }
    }
    return true;
}

void AirRadarModel::rebuildFilteredIndices()
{
    beginResetModel();
    m_filteredIndices.clear();
    m_filteredIndices.reserve(m_flights.size());
    for (int i = 0; i < m_flights.size(); ++i) {
        if (matchesFilters(m_flights[i])) {
            m_filteredIndices.append(i);
        }
    }
    endResetModel();
    emit flightsChanged();
}

QVariantList AirRadarModel::flightsSnapshot() const
{
    QVariantList list;
    list.reserve(m_filteredIndices.size());
    for (int idx : m_filteredIndices) {
        list.append(flightToVariantMap(m_flights[idx]));
    }
    return list;
}

void AirRadarModel::setPaused(bool p)
{
    if (m_paused == p) {
        return;
    }
    m_paused = p;
    if (m_paused) {
        m_pollTimer.stop();
        if (m_provider) {
            m_provider->cancel();
        }
        m_loading = false;
        m_connectionState = QStringLiteral("paused");
        m_freshnessState = QStringLiteral("paused");
        m_statusMessage = QStringLiteral("Canlı akış duraklatıldı — son güncelleme: %1").arg(lastUpdatedText());
        emit statusChanged();
    } else {
        m_connectionState = QStringLiteral("connecting");
        emit statusChanged();
        refreshNow();
    }
}

void AirRadarModel::togglePaused()
{
    setPaused(!m_paused);
}

void AirRadarModel::refreshNow()
{
    if (!m_provider || m_loading || m_paused) {
        return;
    }
    m_pollTimer.stop();
    m_loading = true;
    m_connectionState = QStringLiteral("connecting");
    m_statusMessage = QStringLiteral("%1 verisi alınıyor (%2, %3 km)...")
                          .arg(m_provider->displayName(),
                               m_config.centerName,
                               QString::number(m_config.radiusKm, 'f', 0));
    emit statusChanged();
    m_provider->fetchPoint(m_config.centerLat, m_config.centerLon, m_config.radiusNauticalMiles());
}

void AirRadarModel::setFollowSelected(bool follow)
{
    const bool effective = follow && !m_selectedIcao24.isEmpty();
    if (m_followSelected == effective) {
        return;
    }
    m_followSelected = effective;
    emit selectionChanged();
}

double AirRadarModel::interpolateHeadingDeg(double fromDeg, double toDeg, double alpha)
{
    const double t = std::clamp(alpha, 0.0, 1.0);
    double diff = std::fmod(toDeg - fromDeg + 540.0, 360.0) - 180.0;
    return std::fmod(fromDeg + diff * t + 360.0, 360.0);
}

QPointF AirRadarModel::interpolateVisualCoord(double fromLat, double fromLon,
                                              double toLat, double toLon,
                                              double alpha)
{
    const double t = std::clamp(alpha, 0.0, 1.0);
    // Reject sudden teleport jumps (> 1.5 deg) — snap directly to real telemetry
    if (std::abs(toLat - fromLat) > 1.5 || std::abs(toLon - fromLon) > 1.5) {
        return QPointF(toLat, toLon);
    }
    return QPointF(fromLat + (toLat - fromLat) * t,
                   fromLon + (toLon - fromLon) * t);
}

QPointF AirRadarModel::geoToNormalizedRadar(double centerLat, double centerLon,
                                            double radiusKm,
                                            double lat, double lon)
{
    const double rKm = std::max(1.0, radiusKm);
    const double kmPerDegLat = 111.32;
    const double kmPerDegLon = 111.32 * std::cos(centerLat * M_PI / 180.0);
    const double dxKm = (lon - centerLon) * kmPerDegLon;
    const double dyKm = (centerLat - lat) * kmPerDegLat;
    return QPointF(dxKm / rKm, dyKm / rKm);
}

void AirRadarModel::selectAircraft(const QString &icao24)
{
    const QString norm = icao24.trimmed().toLower();
    if (m_selectedIcao24 == norm) {
        return;
    }
    m_selectedIcao24 = norm;
    if (m_selectedIcao24.isEmpty()) {
        m_followSelected = false;
    }
    if (!m_filteredIndices.isEmpty()) {
        emit dataChanged(index(0, 0), index(m_filteredIndices.size() - 1, 0), {SelectedRole});
    }
    emit selectionChanged();
    fetchSelectedAircraftPhoto();
}

void AirRadarModel::fetchSelectedAircraftPhoto()
{
    m_selectedPhotoUrl.clear();
    m_selectedPhotoCredit.clear();
    if (m_selectedIcao24.isEmpty()) {
        emit selectedPhotoChanged();
        return;
    }
    if (m_photoCache.contains(m_selectedIcao24)) {
        const auto cached = m_photoCache.value(m_selectedIcao24);
        m_selectedPhotoUrl = cached.first;
        m_selectedPhotoCredit = cached.second;
        emit selectedPhotoChanged();
        return;
    }
    emit selectedPhotoChanged();

    const QString targetIcao = m_selectedIcao24;
    const QUrl url(QStringLiteral("https://api.planespotters.net/pub/photos/hex/%1").arg(targetIcao));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolAirRadar/0.2 (+https://zethropol.org)"));
    QNetworkReply *reply = m_photoNam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, targetIcao]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) return;
        const QJsonDocument doc = QJsonDocument::fromJson(reply->read(512 * 1024));
        const QJsonArray photos = doc.object().value(QStringLiteral("photos")).toArray();
        QString photoUrl;
        QString credit;
        if (!photos.isEmpty()) {
            const QJsonObject p0 = photos.first().toObject();
            photoUrl = p0.value(QStringLiteral("thumbnail_large")).toObject().value(QStringLiteral("src")).toString();
            if (photoUrl.isEmpty()) {
                photoUrl = p0.value(QStringLiteral("thumbnail")).toObject().value(QStringLiteral("src")).toString();
            }
            credit = p0.value(QStringLiteral("photographer")).toString();
        }
        m_photoCache.insert(targetIcao, qMakePair(photoUrl, credit));
        if (m_selectedIcao24 == targetIcao) {
            m_selectedPhotoUrl = photoUrl;
            m_selectedPhotoCredit = credit;
            emit selectedPhotoChanged();
        }
    });
}

bool AirRadarModel::exportFlightsCsv(const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive)) path += QStringLiteral(".csv");

    QStringList lines;
    lines << QStringLiteral("icao24,callsign,operator,model,altitude_ft,speed_kt,heading_deg,lat,lon,squawk");
    for (int idx : m_filteredIndices) {
        if (idx < 0 || idx >= m_flights.size()) continue;
        const FlightRecord &f = m_flights.at(idx);
        lines << QStringLiteral("%1,\"%2\",\"%3\",\"%4\",%5,%6,%7,%8,%9,%10")
                     .arg(f.icao24,
                          QString(f.callsign).replace(QLatin1Char('"'), QStringLiteral("\"\"")),
                          QString(f.operatorName).replace(QLatin1Char('"'), QStringLiteral("\"\"")),
                          QString(f.aircraftModel).replace(QLatin1Char('"'), QStringLiteral("\"\"")))
                     .arg(f.hasAltitude ? f.altitudeFeet : 0)
                     .arg(f.hasGroundSpeed ? f.groundSpeedKnots : 0.0, 0, 'f', 1)
                     .arg(f.hasHeading ? f.headingDeg : 0.0, 0, 'f', 1)
                     .arg(f.latitude, 0, 'f', 5)
                     .arg(f.longitude, 0, 'f', 5)
                     .arg(f.squawk);
    }

    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) return false;
    out.write(lines.join(QLatin1Char('\n')).toUtf8());
    return true;
}

bool AirRadarModel::exportFlightsGeoJson(const QString &filePathOrUrl) const
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) path = QUrl(path).toLocalFile();
    if (path.isEmpty()) return false;
    if (!path.endsWith(QStringLiteral(".geojson"), Qt::CaseInsensitive) && !path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".geojson");
    }

    QJsonArray features;
    for (int idx : m_filteredIndices) {
        if (idx < 0 || idx >= m_flights.size()) continue;
        const FlightRecord &f = m_flights.at(idx);
        features.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("Feature")},
            {QStringLiteral("geometry"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("Point")},
                {QStringLiteral("coordinates"), QJsonArray{f.longitude, f.latitude}}
            }},
            {QStringLiteral("properties"), QJsonObject{
                {QStringLiteral("icao24"), f.icao24},
                {QStringLiteral("callsign"), f.callsign},
                {QStringLiteral("operator"), f.operatorName},
                {QStringLiteral("model"), f.aircraftModel},
                {QStringLiteral("altitude_ft"), f.hasAltitude ? f.altitudeFeet : 0},
                {QStringLiteral("speed_kt"), f.hasGroundSpeed ? f.groundSpeedKnots : 0.0},
                {QStringLiteral("heading_deg"), f.hasHeading ? f.headingDeg : 0.0},
                {QStringLiteral("squawk"), f.squawk}
            }}
        });
    }

    if (!m_selectedIcao24.isEmpty() && m_trailsByIcao.contains(m_selectedIcao24)) {
        const auto &trail = m_trailsByIcao.value(m_selectedIcao24);
        if (trail.size() >= 2) {
            QJsonArray coords;
            for (const TrackPoint &pt : trail) {
                coords.append(QJsonArray{pt.longitude, pt.latitude});
            }
            features.append(QJsonObject{
                {QStringLiteral("type"), QStringLiteral("Feature")},
                {QStringLiteral("geometry"), QJsonObject{
                    {QStringLiteral("type"), QStringLiteral("LineString")},
                    {QStringLiteral("coordinates"), coords}
                }},
                {QStringLiteral("properties"), QJsonObject{
                    {QStringLiteral("icao24"), m_selectedIcao24},
                    {QStringLiteral("type"), QStringLiteral("trail")}
                }}
            });
        }
    }

    const QJsonObject fc{
        {QStringLiteral("type"), QStringLiteral("FeatureCollection")},
        {QStringLiteral("features"), features}
    };
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    out.write(QJsonDocument(fc).toJson(QJsonDocument::Indented));
    return true;
}

void AirRadarModel::clearSelection()
{
    selectAircraft(QString());
}

void AirRadarModel::applyProviderResult(const ProviderFetchResult &result)
{
    m_loading = false;

    if (m_paused) {
        return;
    }

    if (!result.ok) {
        ++m_consecutiveFailures;
        m_lastError = result.errorMessage;
        m_connectionState = result.rateLimited ? QStringLiteral("rate-limited") : QStringLiteral("error");
        m_statusMessage = result.rateLimited
            ? result.errorMessage
            : QStringLiteral("Bağlantı hatası (%1. deneme) — son veri korunuyor.").arg(m_consecutiveFailures);
        evaluateStaleState(result.fetchedAtUtc.isValid() ? result.fetchedAtUtc : QDateTime::currentDateTimeUtc());
        emit statusChanged();
        if (m_autoPolling) {
            const int expFactor = 1 << std::min(m_consecutiveFailures, 3);
            const int nextDelay = result.rateLimited
                ? std::max(m_config.refreshIntervalSec, result.retryAfterSec)
                : std::min(300, m_config.refreshIntervalSec * expFactor);
            scheduleNextPoll(nextDelay);
        }
        return;
    }

    const QDateTime incomingTs = result.fetchedAtUtc.isValid()
        ? result.fetchedAtUtc.toUTC()
        : QDateTime::currentDateTimeUtc();

    // Guard against out-of-order / delayed responses overwriting newer telemetry
    if (m_lastSuccessfulFetchUtc.isValid() && incomingTs < m_lastSuccessfulFetchUtc) {
        return;
    }

    if (!result.providerId.isEmpty()) {
        m_activeProviderId = result.providerId;
    } else if (m_provider) {
        m_activeProviderId = m_provider->providerId();
    }
    if (!result.providerDisplayName.isEmpty()) {
        m_activeProviderName = result.providerDisplayName;
    } else if (m_provider) {
        m_activeProviderName = m_provider->displayName();
    }
    m_failoverActive = result.failoverUsed;

    m_consecutiveFailures = 0;
    m_lastError.clear();
    m_lastSuccessfulFetchUtc = incomingTs;
    m_dataStale = false;
    m_freshnessState = QStringLiteral("live");
    m_connectionState = QStringLiteral("connected");

    const qint64 tsMs = m_lastSuccessfulFetchUtc.toMSecsSinceEpoch();
    QVector<FlightRecord> updated = result.flights;
    QSet<QString> activeIcaos;
    for (FlightRecord &rec : updated) {
        // Local airline & aircraft type enrichment (zero network)
        if (!rec.callsign.isEmpty()) {
            const QString enrichedAirline = lookupAirlineByCallsign(rec.callsign);
            if (!enrichedAirline.isEmpty()
                && (rec.operatorName.isEmpty() || rec.operatorName == QLatin1String("Turkey"))) {
                rec.operatorName = enrichedAirline;
            }
        }
        if (!rec.aircraftModel.isEmpty()) {
            const QString enrichedModel = lookupAircraftTypeName(rec.aircraftModel);
            if (!enrichedModel.isEmpty()) {
                rec.aircraftModel = enrichedModel;
            }
        }

        activeIcaos.insert(rec.icao24);
        auto &trail = m_trailsByIcao[rec.icao24];
        const int altSample = rec.hasAltitude ? rec.altitudeFeet : -1;
        const double gsSample = rec.hasGroundSpeed ? rec.groundSpeedKnots : -1.0;
        if (trail.isEmpty()
            || std::abs(trail.last().latitude - rec.latitude) > 0.0002
            || std::abs(trail.last().longitude - rec.longitude) > 0.0002
            || trail.last().altitudeFeet != altSample) {
            trail.append(TrackPoint{rec.latitude, rec.longitude, tsMs, altSample, gsSample});
            if (trail.size() > kMaxTrailPointsPerAircraft) {
                trail.remove(0, trail.size() - kMaxTrailPointsPerAircraft);
            }
        }
        rec.trail = trail;
    }

    // Prune trails for aircraft no longer in range
    for (auto it = m_trailsByIcao.begin(); it != m_trailsByIcao.end();) {
        if (!activeIcaos.contains(it.key())) {
            it = m_trailsByIcao.erase(it);
        } else {
            ++it;
        }
    }

    m_flights = std::move(updated);
    m_emergencyAircraftCount = 0;
    m_watchedActiveCount = 0;
    for (const FlightRecord &rec : m_flights) {
        if (FlightAlertEngine::isEmergencySquawk(rec.squawk)) {
            ++m_emergencyAircraftCount;
        }
        if (isWatched(rec.icao24, rec.callsign)) {
            ++m_watchedActiveCount;
        }
    }

    const auto firedAlerts = m_alertEngine.evaluate(
        m_flights,
        m_config.centerLat,
        m_config.centerLon,
        m_config.geofenceRadiusKm,
        m_config.alertsEnabled,
        incomingTs);
    if (!firedAlerts.isEmpty()) {
        emit alertsChanged();
    }

    rebuildFilteredIndices();

    const QString modePrefix = m_failoverActive
        ? QStringLiteral("Yedek [%1]").arg(providerName())
        : QStringLiteral("Canlı [%1]").arg(providerName());
    m_statusMessage = QStringLiteral("%1 — %2 uçak (%3, %4 km / %5 NM)")
                          .arg(modePrefix)
                          .arg(m_flights.size())
                          .arg(m_config.centerName)
                          .arg(QString::number(m_config.radiusKm, 'f', 0))
                          .arg(m_config.radiusNauticalMiles());

    emit selectionChanged();
    emit statusChanged();

    if (m_autoPolling) {
        scheduleNextPoll(m_config.refreshIntervalSec);
    }
}

void AirRadarModel::evaluateStaleState(const QDateTime &nowUtc)
{
    if (m_paused) {
        return;
    }
    if (!m_lastSuccessfulFetchUtc.isValid()) {
        if (m_freshnessState != QLatin1String("offline")) {
            m_freshnessState = QStringLiteral("offline");
            emit statusChanged();
        }
        return;
    }
    const qint64 ageSec = m_lastSuccessfulFetchUtc.secsTo(nowUtc.toUTC());
    const int staleThreshold = std::max(45, m_config.refreshIntervalSec * 2);
    const bool stale = ageSec > staleThreshold;
    const QString nextFreshness = stale
        ? QStringLiteral("stale")
        : (ageSec > m_config.refreshIntervalSec ? QStringLiteral("delayed") : QStringLiteral("live"));
    if (stale != m_dataStale || nextFreshness != m_freshnessState) {
        m_dataStale = stale;
        m_freshnessState = nextFreshness;
        emit statusChanged();
    }
}

void AirRadarModel::scheduleNextPoll(int delaySec)
{
    m_pollTimer.start(std::clamp(delaySec, 5, 600) * 1000);
}

} // namespace zethropol::airradar

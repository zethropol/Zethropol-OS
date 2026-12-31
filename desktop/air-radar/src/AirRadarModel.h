#pragma once

#include "AirRadarStore.h"
#include "FlightAlertEngine.h"
#include "FlightTypes.h"
#include "IFlightProvider.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QHash>
#include <QNetworkAccessManager>
#include <QPair>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <memory>

namespace zethropol::airradar {

class AirRadarModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(QString viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(QString centerName READ centerName NOTIFY configChanged)
    Q_PROPERTY(double centerLat READ centerLat NOTIFY configChanged)
    Q_PROPERTY(double centerLon READ centerLon NOTIFY configChanged)
    Q_PROPERTY(double radiusKm READ radiusKm WRITE setRadiusKm NOTIFY configChanged)
    Q_PROPERTY(int radiusNm READ radiusNm NOTIFY configChanged)
    Q_PROPERTY(int refreshIntervalSec READ refreshIntervalSec WRITE setRefreshIntervalSec NOTIFY configChanged)
    Q_PROPERTY(QString mapProviderId READ mapProviderId WRITE setMapProviderId NOTIFY configChanged)
    Q_PROPERTY(QString customTileHostUrl READ customTileHostUrl WRITE setCustomTileHostUrl NOTIFY configChanged)
    Q_PROPERTY(QString effectiveTileHostUrl READ effectiveTileHostUrl NOTIFY configChanged)
    Q_PROPERTY(int tileCacheMaxMb READ tileCacheMaxMb WRITE setTileCacheMaxMb NOTIFY configChanged)
    Q_PROPERTY(QString tileCacheDir READ tileCacheDir CONSTANT)
    Q_PROPERTY(QVariantList turkeyCoastline READ turkeyCoastline CONSTANT)
    Q_PROPERTY(QVariantList turkeyAirCorridors READ turkeyAirCorridors CONSTANT)
    Q_PROPERTY(QString flightProviderMode READ flightProviderMode WRITE setFlightProviderMode NOTIFY configChanged)
    Q_PROPERTY(QString localReceiverUrl READ localReceiverUrl WRITE setLocalReceiverUrl NOTIFY configChanged)
    Q_PROPERTY(bool alertsEnabled READ alertsEnabled WRITE setAlertsEnabled NOTIFY configChanged)
    Q_PROPERTY(double geofenceRadiusKm READ geofenceRadiusKm WRITE setGeofenceRadiusKm NOTIFY configChanged)
    Q_PROPERTY(int emergencyAircraftCount READ emergencyAircraftCount NOTIFY flightsChanged)
    Q_PROPERTY(int watchedActiveCount READ watchedActiveCount NOTIFY flightsChanged)
    Q_PROPERTY(QStringList watchlist READ watchlist NOTIFY watchlistChanged)
    Q_PROPERTY(bool watchlistOnly READ watchlistOnly WRITE setWatchlistOnly NOTIFY filterChanged)
    Q_PROPERTY(QVariantList activeAlerts READ activeAlerts NOTIFY alertsChanged)
    Q_PROPERTY(QStringList availableFlightProviders READ availableFlightProviders CONSTANT)
    Q_PROPERTY(QString providerName READ providerName NOTIFY statusChanged)
    Q_PROPERTY(QString activeProviderId READ activeProviderId NOTIFY statusChanged)
    Q_PROPERTY(bool failoverActive READ failoverActive NOTIFY statusChanged)
    Q_PROPERTY(int aircraftCount READ aircraftCount NOTIFY flightsChanged)
    Q_PROPERTY(int filteredAircraftCount READ filteredAircraftCount NOTIFY flightsChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString modelFilter READ modelFilter WRITE setModelFilter NOTIFY filterChanged)
    Q_PROPERTY(int minAltitudeFt READ minAltitudeFt WRITE setMinAltitudeFt NOTIFY filterChanged)
    Q_PROPERTY(int maxAltitudeFt READ maxAltitudeFt WRITE setMaxAltitudeFt NOTIFY filterChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY statusChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY statusChanged)
    Q_PROPERTY(bool dataStale READ dataStale NOTIFY statusChanged)
    Q_PROPERTY(QString freshnessState READ freshnessState NOTIFY statusChanged)
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY statusChanged)
    Q_PROPERTY(int consecutiveFailures READ consecutiveFailures NOTIFY statusChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)
    Q_PROPERTY(QString lastUpdatedText READ lastUpdatedText NOTIFY statusChanged)
    Q_PROPERTY(QString selectedIcao24 READ selectedIcao24 NOTIFY selectionChanged)
    Q_PROPERTY(bool followSelected READ followSelected WRITE setFollowSelected NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedFlight READ selectedFlight NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedPhotoUrl READ selectedPhotoUrl NOTIFY selectedPhotoChanged)
    Q_PROPERTY(QString selectedPhotoCredit READ selectedPhotoCredit NOTIFY selectedPhotoChanged)
    Q_PROPERTY(QVariantList airports READ airports CONSTANT)
    Q_PROPERTY(QStringList regions READ regions CONSTANT)
    Q_PROPERTY(QString selectedRegion READ selectedRegion WRITE setSelectedRegion NOTIFY configChanged)
    Q_PROPERTY(QVariantList regionCities READ regionCities NOTIFY configChanged)
    Q_PROPERTY(QVariantList allCities READ allCities CONSTANT)
    Q_PROPERTY(QVariantList marmaraCities READ marmaraCities CONSTANT)
    Q_PROPERTY(QVariantList flightsSnapshot READ flightsSnapshot NOTIFY flightsChanged)

public:
    static constexpr int kMaxTrailPointsPerAircraft = 32;

    enum Roles {
        Icao24Role = Qt::UserRole + 1,
        CallsignRole,
        ModelRole,
        OperatorRole,
        AltitudeTextRole,
        GroundSpeedTextRole,
        HeadingDegRole,
        HasHeadingRole,
        VerticalRateTextRole,
        LatitudeRole,
        LongitudeRole,
        LastSeenTextRole,
        TrailRole,
        SelectedRole,
        SquawkRole,
        IsEmergencyRole,
        WatchedRole
    };

    explicit AirRadarModel(std::unique_ptr<IFlightProvider> provider = nullptr,
                           const QString &configDirOverride = QString(),
                           bool autoStartPolling = true,
                           QObject *parent = nullptr);
    ~AirRadarModel() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString viewMode() const { return m_viewMode; }
    void setViewMode(const QString &mode);

    QString centerName() const { return m_config.centerName; }
    double centerLat() const { return m_config.centerLat; }
    double centerLon() const { return m_config.centerLon; }
    double radiusKm() const { return m_config.radiusKm; }
    void setRadiusKm(double km);
    int radiusNm() const { return m_config.radiusNauticalMiles(); }
    int refreshIntervalSec() const { return m_config.refreshIntervalSec; }
    void setRefreshIntervalSec(int sec);
    QString mapProviderId() const { return m_config.mapProviderId; }
    void setMapProviderId(const QString &id);
    QString customTileHostUrl() const { return m_config.customTileHostUrl; }
    void setCustomTileHostUrl(const QString &url);
    QString effectiveTileHostUrl() const;
    int tileCacheMaxMb() const { return m_config.tileCacheMaxMb; }
    void setTileCacheMaxMb(int mb);
    QString tileCacheDir() const { return m_tileCacheDir; }
    QVariantList turkeyCoastline() const;
    QVariantList turkeyAirCorridors() const;
    QString flightProviderMode() const { return m_config.flightProviderMode; }
    void setFlightProviderMode(const QString &mode);
    QString localReceiverUrl() const { return m_config.localReceiverUrl; }
    void setLocalReceiverUrl(const QString &url);
    bool alertsEnabled() const { return m_config.alertsEnabled; }
    void setAlertsEnabled(bool enabled);
    double geofenceRadiusKm() const { return m_config.geofenceRadiusKm; }
    void setGeofenceRadiusKm(double km);
    int emergencyAircraftCount() const { return m_emergencyAircraftCount; }
    int watchedActiveCount() const { return m_watchedActiveCount; }
    QStringList watchlist() const { return m_config.watchlist; }
    bool watchlistOnly() const { return m_watchlistOnly; }
    void setWatchlistOnly(bool only);
    QVariantList activeAlerts() const;
    QStringList availableFlightProviders() const;

    QString providerName() const;
    QString activeProviderId() const { return m_activeProviderId; }
    bool failoverActive() const { return m_failoverActive; }
    int aircraftCount() const { return m_flights.size(); }
    int filteredAircraftCount() const { return m_filteredIndices.size(); }
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &q);
    QString modelFilter() const { return m_modelFilter; }
    void setModelFilter(const QString &m);
    int minAltitudeFt() const { return m_minAltitudeFt; }
    void setMinAltitudeFt(int ft);
    int maxAltitudeFt() const { return m_maxAltitudeFt; }
    void setMaxAltitudeFt(int ft);
    bool loading() const { return m_loading; }
    bool paused() const { return m_paused; }
    void setPaused(bool p);
    bool dataStale() const { return m_dataStale; }
    QString freshnessState() const { return m_freshnessState; }
    QString connectionState() const { return m_connectionState; }
    int consecutiveFailures() const { return m_consecutiveFailures; }
    QString statusMessage() const { return m_statusMessage; }
    QString lastError() const { return m_lastError; }
    QString lastUpdatedText() const;
    QString selectedIcao24() const { return m_selectedIcao24; }
    bool followSelected() const { return m_followSelected; }
    void setFollowSelected(bool follow);
    QVariantMap selectedFlight() const;
    QString selectedPhotoUrl() const { return m_selectedPhotoUrl; }
    QString selectedPhotoCredit() const { return m_selectedPhotoCredit; }
    QVariantList airports() const;
    QStringList regions() const;
    QString selectedRegion() const { return m_selectedRegion; }
    void setSelectedRegion(const QString &regionName);
    QVariantList regionCities() const;
    QVariantList allCities() const;
    QVariantList marmaraCities() const;
    QVariantList flightsSnapshot() const;

    Q_INVOKABLE bool selectCity(const QString &cityName);
    Q_INVOKABLE void refreshNow();
    Q_INVOKABLE void togglePaused();
    Q_INVOKABLE void selectAircraft(const QString &icao24);
    Q_INVOKABLE void selectFirstEmergency();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void clearFilters();
    Q_INVOKABLE void clearAlerts();
    Q_INVOKABLE bool clearTileCache();
    Q_INVOKABLE bool addToWatchlist(const QString &token);
    Q_INVOKABLE void fetchSelectedAircraftPhoto();
    Q_INVOKABLE bool exportFlightsCsv(const QString &filePathOrUrl) const;
    Q_INVOKABLE bool exportFlightsGeoJson(const QString &filePathOrUrl) const;
    Q_INVOKABLE bool removeFromWatchlist(const QString &token);
    Q_INVOKABLE bool toggleWatchlist(const QString &token);
    Q_INVOKABLE bool isWatched(const QString &icao24, const QString &callsign = QString()) const;

    static QString normalizeTileHostUrl(const QString &rawUrl);

    FlightAlertEngine &alertEngine() { return m_alertEngine; }

    /// Pure deterministic helpers for smooth visual interpolation (separated from raw telemetry)
    /// and radar range scaling (unit-testable offline).
    static double interpolateHeadingDeg(double fromDeg, double toDeg, double alpha);
    static QPointF interpolateVisualCoord(double fromLat, double fromLon,
                                          double toLat, double toLon,
                                          double alpha);
    static QPointF geoToNormalizedRadar(double centerLat, double centerLon,
                                        double radiusKm,
                                        double lat, double lon);

    /// Test / deterministic injection hook
    void applyProviderResult(const ProviderFetchResult &result);
    void evaluateStaleState(const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

signals:
    void viewModeChanged();
    void configChanged();
    void flightsChanged();
    void filterChanged();
    void statusChanged();
    void selectionChanged();
    void selectedPhotoChanged();
    void alertsChanged();
    void watchlistChanged();

private:
    void rebuildFilteredIndices();
    bool matchesFilters(const FlightRecord &rec) const;
    QVariantMap flightToVariantMap(const FlightRecord &rec) const;
    void scheduleNextPoll(int delaySec);

    AirRadarStore m_store;
    AirRadarConfig m_config;
    std::unique_ptr<IFlightProvider> m_provider;
    QVector<FlightRecord> m_flights;
    QVector<int> m_filteredIndices;
    QString m_searchQuery;
    QString m_modelFilter;
    int m_minAltitudeFt = 0;
    int m_maxAltitudeFt = 50000;
    QHash<QString, QVector<TrackPoint>> m_trailsByIcao;
    QVector<AirportMarker> m_airports;

    QString m_viewMode = QStringLiteral("map"); // "map" | "radar"
    QString m_selectedRegion = QStringLiteral("Marmara");
    QString m_selectedIcao24;
    bool m_followSelected = false;
    bool m_loading = false;
    bool m_paused = false;
    bool m_dataStale = false;
    QString m_freshnessState = QStringLiteral("offline"); // "live" | "delayed" | "stale" | "paused" | "offline"
    QString m_connectionState = QStringLiteral("connecting"); // "connected" | "connecting" | "rate-limited" | "error" | "paused"
    int m_consecutiveFailures = 0;
    QString m_statusMessage = QStringLiteral("Bağlantı bekleniyor...");
    QString m_lastError;
    QString m_activeProviderId;
    QString m_activeProviderName;
    QString m_tileCacheDir;
    bool m_failoverActive = false;
    bool m_watchlistOnly = false;
    int m_emergencyAircraftCount = 0;
    int m_watchedActiveCount = 0;
    FlightAlertEngine m_alertEngine;
    QDateTime m_lastSuccessfulFetchUtc;

    QTimer m_pollTimer;
    QTimer m_staleTimer;
    bool m_autoPolling = true;
    QNetworkAccessManager m_photoNam;
    QHash<QString, QPair<QString, QString>> m_photoCache;
    QString m_selectedPhotoUrl;
    QString m_selectedPhotoCredit;
};

} // namespace zethropol::airradar

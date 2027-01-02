#pragma once

#include "AfadProvider.h"
#include "EarthquakeStore.h"
#include "EarthquakeTypes.h"

#include <QAbstractListModel>
#include <QHash>
#include <QNetworkInformation>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace zethropol::earthquake {

/// Main QAbstractListModel exposing the newest 10 Turkey earthquakes,
/// 24-hour statistics, truncation indicator, and stale-cache status.
class EarthquakeModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int count READ rowCount NOTIFY dataUpdated)
    Q_PROPERTY(QVariantList allEvents READ allEvents NOTIFY dataUpdated)
    Q_PROPERTY(int total24h READ total24h NOTIFY dataUpdated)
    Q_PROPERTY(double maxMagnitude24h READ maxMagnitude24h NOTIFY dataUpdated)
    Q_PROPERTY(int m4PlusCount24h READ m4PlusCount24h NOTIFY dataUpdated)
    Q_PROPERTY(bool truncated24h READ truncated24h NOTIFY dataUpdated)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool staleData READ staleData NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY statusChanged)
    Q_PROPERTY(QString lastUpdatedTurkeyText READ lastUpdatedTurkeyText NOTIFY dataUpdated)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY notificationSettingsChanged)
    Q_PROPERTY(double notifyMinMagnitude READ notifyMinMagnitude WRITE setNotifyMinMagnitude NOTIFY notificationSettingsChanged)
    Q_PROPERTY(double displayMinMagnitude READ displayMinMagnitude WRITE setDisplayMinMagnitude NOTIFY displayFilterChanged)
    Q_PROPERTY(bool systemOffline READ systemOffline NOTIFY networkStateChanged)
    Q_PROPERTY(bool networkBackendAvailable READ networkBackendAvailable CONSTANT)

public:
    static constexpr int kDisplayLimit = 10;
    static constexpr double kDisplayMinMagnitude = 4.0;
    static constexpr int kMaxNotifiedHistory = 200;
    static constexpr int kNotifiedRetentionDays = 7;

    enum Roles {
        EventIdRole = Qt::UserRole + 1,
        TimestampUtcRole,
        TimestampTurkeyRole,
        TimestampTurkeyTextRole,
        RelativeTimeTextRole,
        LatitudeRole,
        LongitudeRole,
        DepthKmRole,
        MagnitudeRole,
        MagnitudeTypeRole,
        CountryRole,
        ProvinceRole,
        DistrictRole,
        NeighborhoodRole,
        LocationRole,
        IsEventUpdateRole,
        LastUpdateUtcRole,
        SourceRole,
    };
    Q_ENUM(Roles)

    explicit EarthquakeModel(const QString &storageDirOverride,
                             QObject *parent = nullptr);
    explicit EarthquakeModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int total24h() const noexcept { return m_stats.total24h; }
    double maxMagnitude24h() const noexcept { return m_stats.maxMagnitude24h; }
    int m4PlusCount24h() const noexcept { return m_stats.m4PlusCount24h; }
    bool truncated24h() const noexcept { return m_stats.truncated24h; }
    bool loading() const noexcept { return m_loading; }
    bool staleData() const noexcept { return m_staleData; }
    QString lastError() const { return m_lastError; }
    QString lastUpdatedTurkeyText() const;
    QuakeStats stats() const { return m_stats; }
    const QVector<QuakeEvent> &displayEvents() const noexcept { return m_displayEvents; }
    const QVector<QuakeEvent> &allSortedEvents() const noexcept { return m_allSortedEvents; }
    QVariantList allEvents() const;

    static bool isReachabilityOffline(QNetworkInformation::Reachability reachability) noexcept;

    bool systemOffline() const noexcept { return m_systemOffline; }
    bool networkBackendAvailable() const noexcept { return m_networkBackendAvailable; }
    bool notificationsEnabled() const noexcept { return m_notificationsEnabled; }
    void setNotificationsEnabled(bool enabled);
    double notifyMinMagnitude() const noexcept { return m_notifyMinMagnitude; }
    void setNotifyMinMagnitude(double minMag);
    double displayMinMagnitude() const noexcept { return m_displayMinMagnitude; }
    void setDisplayMinMagnitude(double minMag);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantMap getEventAt(int row) const;
    Q_INVOKABLE QVariantMap getAllEventAt(int index) const;
    Q_INVOKABLE QVariantMap getEventById(const QString &eventId) const;

    /// Deterministic ingestion entry point (used by live fetch & offline unit tests).
    void ingestEvents(const QVector<QuakeEvent> &incoming,
                      int rawBatchCount,
                      const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(),
                      bool persistToCache = true,
                      bool preserveTruncated = false);

    /// Handles a network/provider error while preserving the last valid dataset.
    void handleFetchError(const QString &errorMessage);

signals:
    void dataUpdated();
    void loadingChanged();
    void statusChanged();
    void notificationSettingsChanged();
    void displayFilterChanged();
    void networkStateChanged();
    void significantEarthquakeDetected(const QString &eventId,
                                       double magnitude,
                                       const QString &magnitudeType,
                                       const QString &location,
                                       const QString &turkeyTimeText);

private:
    void rebuildViewsAndStats(const QDateTime &nowUtc, bool truncated);
    void setLoading(bool loading);
    void pruneNotifiedHistory(const QDateTime &nowUtc);

    EarthquakeStore m_store;
    AfadProvider m_provider;
    QHash<QString, QuakeEvent> m_byEventId;
    QVector<QuakeEvent> m_displayEvents;
    QVector<QuakeEvent> m_allSortedEvents;
    QHash<QString, QDateTime> m_notifiedEventIds;
    QuakeStats m_stats;
    bool m_loading = false;
    bool m_staleData = false;
    bool m_systemOffline = false;
    bool m_networkBackendAvailable = false;
    bool m_notificationsEnabled = true;
    double m_notifyMinMagnitude = 5.0;
    double m_displayMinMagnitude = kDisplayMinMagnitude;
    QString m_lastError;
};

} // namespace zethropol::earthquake

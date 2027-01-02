#include "EarthquakeModel.h"
#include "TurkeyGeoFilter.h"

#include <QDebug>
#include <algorithm>

namespace zethropol::earthquake {

bool EarthquakeModel::isReachabilityOffline(QNetworkInformation::Reachability reachability) noexcept
{
    return reachability == QNetworkInformation::Reachability::Disconnected
           || reachability == QNetworkInformation::Reachability::Local
           || reachability == QNetworkInformation::Reachability::Site;
}

EarthquakeModel::EarthquakeModel(QObject *parent)
    : EarthquakeModel(QString(), parent)
{}

EarthquakeModel::EarthquakeModel(const QString &storageDirOverride, QObject *parent)
    : QAbstractListModel(parent)
    , m_store(storageDirOverride)
    , m_provider(this)
{
    connect(&m_provider, &AfadProvider::fetchSucceeded, this,
            [this](const QVector<QuakeEvent> &events, int rawCount) {
                setLoading(false);
                ingestEvents(events, rawCount, QDateTime::currentDateTimeUtc(), true);
                if (m_displayEvents.size() < kDisplayLimit) {
                    m_provider.fetchRecentSignificant(kDisplayMinMagnitude);
                }
            });
    connect(&m_provider, &AfadProvider::significantFetchSucceeded, this,
            [this](const QVector<QuakeEvent> &events) {
                if (events.isEmpty()) {
                    return;
                }
                ingestEvents(events, 0, QDateTime::currentDateTimeUtc(), true, true);
            });
    connect(&m_provider, &AfadProvider::fetchFailed, this,
            [this](const QString &err) {
                setLoading(false);
                handleFetchError(err);
            });

    if (QNetworkInformation::loadDefaultBackend()) {
        if (auto *netInfo = QNetworkInformation::instance()) {
            m_networkBackendAvailable = true;
            m_systemOffline = isReachabilityOffline(netInfo->reachability());
            connect(netInfo, &QNetworkInformation::reachabilityChanged, this,
                    [this](QNetworkInformation::Reachability reachability) {
                        const bool offline = isReachabilityOffline(reachability);
                        if (m_systemOffline != offline) {
                            m_systemOffline = offline;
                            emit networkStateChanged();
                        }
                    });
        }
    }

    const EarthquakeCacheSnapshot cached = m_store.load();
    if (cached.valid) {
        for (const NotifiedEventRecord &rec : cached.notifiedEvents) {
            m_notifiedEventIds.insert(rec.eventId, rec.notifiedAtUtc);
        }
        pruneNotifiedHistory(QDateTime::currentDateTimeUtc());
    }
    if (cached.valid && !cached.events.isEmpty()) {
        for (const QuakeEvent &ev : cached.events) {
            if (ev.isValid() && TurkeyGeoFilter::isTurkeyEvent(ev.latitude, ev.longitude, ev.country)) {
                m_byEventId.insert(ev.eventId, ev);
            }
        }
        m_stats.lastUpdatedUtc = cached.savedAtUtc;
        rebuildViewsAndStats(cached.savedAtUtc.isValid() ? cached.savedAtUtc : QDateTime::currentDateTimeUtc(),
                             cached.truncated24h);
        m_staleData = true;
    }
}

int EarthquakeModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_displayEvents.size();
}

QVariant EarthquakeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_displayEvents.size()) {
        return {};
    }
    const QuakeEvent &ev = m_displayEvents.at(index.row());
    switch (role) {
    case EventIdRole: return ev.eventId;
    case TimestampUtcRole: return ev.timestampUtc;
    case TimestampTurkeyRole: return ev.timestampTurkey;
    case TimestampTurkeyTextRole: return formatTurkeyDateTime(ev.timestampUtc);
    case RelativeTimeTextRole: return formatRelativeTimeTr(ev.timestampUtc);
    case LatitudeRole: return ev.latitude;
    case LongitudeRole: return ev.longitude;
    case DepthKmRole: return ev.depthKm;
    case MagnitudeRole: return ev.magnitude;
    case MagnitudeTypeRole: return ev.magnitudeType;
    case CountryRole: return ev.country;
    case ProvinceRole: return ev.province;
    case DistrictRole: return ev.district;
    case NeighborhoodRole: return ev.neighborhood;
    case LocationRole: return ev.location;
    case IsEventUpdateRole: return ev.isEventUpdate;
    case LastUpdateUtcRole: return ev.lastUpdateUtc;
    case SourceRole: return ev.source;
    default: return {};
    }
}

QHash<int, QByteArray> EarthquakeModel::roleNames() const
{
    return {
        {EventIdRole, "eventId"},
        {TimestampUtcRole, "timestampUtc"},
        {TimestampTurkeyRole, "timestampTurkey"},
        {TimestampTurkeyTextRole, "timestampTurkeyText"},
        {RelativeTimeTextRole, "relativeTimeText"},
        {LatitudeRole, "latitude"},
        {LongitudeRole, "longitude"},
        {DepthKmRole, "depthKm"},
        {MagnitudeRole, "magnitude"},
        {MagnitudeTypeRole, "magnitudeType"},
        {CountryRole, "country"},
        {ProvinceRole, "province"},
        {DistrictRole, "district"},
        {NeighborhoodRole, "neighborhood"},
        {LocationRole, "location"},
        {IsEventUpdateRole, "isEventUpdate"},
        {LastUpdateUtcRole, "lastUpdateUtc"},
        {SourceRole, "source"},
    };
}

QString EarthquakeModel::lastUpdatedTurkeyText() const
{
    return formatTurkeyDateTime(m_stats.lastUpdatedUtc);
}

void EarthquakeModel::setNotificationsEnabled(bool enabled)
{
    if (m_notificationsEnabled == enabled) {
        return;
    }
    m_notificationsEnabled = enabled;
    emit notificationSettingsChanged();
}

void EarthquakeModel::setNotifyMinMagnitude(double minMag)
{
    const double clamped = std::clamp(minMag, 1.0, 9.0);
    if (qFuzzyCompare(m_notifyMinMagnitude, clamped)) {
        return;
    }
    m_notifyMinMagnitude = clamped;
    emit notificationSettingsChanged();
}

void EarthquakeModel::setDisplayMinMagnitude(double minMag)
{
    const double clamped = std::clamp(minMag, 0.0, 9.0);
    if (qFuzzyCompare(m_displayMinMagnitude, clamped)) {
        return;
    }
    m_displayMinMagnitude = clamped;
    const QDateTime refUtc = m_stats.lastUpdatedUtc.isValid()
                                 ? m_stats.lastUpdatedUtc
                                 : QDateTime::currentDateTimeUtc();
    rebuildViewsAndStats(refUtc, m_stats.truncated24h);
    emit displayFilterChanged();
}

namespace {

QVariantMap quakeEventToVariantMap(const QuakeEvent &ev)
{
    return {
        {QStringLiteral("eventId"), ev.eventId},
        {QStringLiteral("timestampTurkeyText"), formatTurkeyDateTime(ev.timestampUtc)},
        {QStringLiteral("relativeTimeText"), formatRelativeTimeTr(ev.timestampUtc)},
        {QStringLiteral("latitude"), ev.latitude},
        {QStringLiteral("longitude"), ev.longitude},
        {QStringLiteral("depthKm"), ev.depthKm},
        {QStringLiteral("magnitude"), ev.magnitude},
        {QStringLiteral("magnitudeType"), ev.magnitudeType},
        {QStringLiteral("country"), ev.country},
        {QStringLiteral("province"), ev.province},
        {QStringLiteral("district"), ev.district},
        {QStringLiteral("neighborhood"), ev.neighborhood},
        {QStringLiteral("location"), ev.location},
        {QStringLiteral("source"), ev.source},
    };
}

} // namespace

QVariantList EarthquakeModel::allEvents() const
{
    QVariantList list;
    list.reserve(m_allSortedEvents.size());
    for (const QuakeEvent &ev : m_allSortedEvents) {
        list.append(quakeEventToVariantMap(ev));
    }
    return list;
}

QVariantMap EarthquakeModel::getEventAt(int row) const
{
    if (row < 0 || row >= m_displayEvents.size()) {
        return {};
    }
    return quakeEventToVariantMap(m_displayEvents.at(row));
}

QVariantMap EarthquakeModel::getAllEventAt(int index) const
{
    if (index < 0 || index >= m_allSortedEvents.size()) {
        return {};
    }
    return quakeEventToVariantMap(m_allSortedEvents.at(index));
}

QVariantMap EarthquakeModel::getEventById(const QString &eventId) const
{
    const auto it = m_byEventId.constFind(eventId);
    if (it == m_byEventId.constEnd()) {
        return {};
    }
    return quakeEventToVariantMap(*it);
}

void EarthquakeModel::refresh()
{
    if (m_loading) {
        return;
    }
    setLoading(true);
    if (!m_provider.fetchLast24Hours()) {
        setLoading(false);
    }
}

void EarthquakeModel::ingestEvents(const QVector<QuakeEvent> &incoming,
                                   int rawBatchCount,
                                   const QDateTime &nowUtc,
                                   bool persistToCache,
                                   bool preserveTruncated)
{
    const QDateTime refUtc = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime cutoffUtc = refUtc.addSecs(-24 * 3600);
    const QDateTime notifyCutoffUtc = refUtc.addSecs(-3600);

    // Track oldest timestamp in the raw AFAD batch to detect 1000-record 24h truncation.
    QDateTime oldestIncomingUtc;
    QVector<QuakeEvent> newlyDetectedSignificant;
    for (const QuakeEvent &ev : incoming) {
        if (!ev.isValid()) {
            continue;
        }
        if (!oldestIncomingUtc.isValid() || ev.timestampUtc < oldestIncomingUtc) {
            oldestIncomingUtc = ev.timestampUtc;
        }
        if (!TurkeyGeoFilter::isTurkeyEvent(ev.latitude, ev.longitude, ev.country)) {
            continue;
        }

        const auto it = m_byEventId.find(ev.eventId);
        if (it == m_byEventId.end()) {
            m_byEventId.insert(ev.eventId, ev);
            if (!ev.isEventUpdate && ev.magnitude >= m_notifyMinMagnitude
                && ev.timestampUtc >= notifyCutoffUtc
                && !m_notifiedEventIds.contains(ev.eventId)) {
                m_notifiedEventIds.insert(ev.eventId, refUtc);
                newlyDetectedSignificant.append(ev);
            }
        } else {
            // Update existing record if marked as an update or has a newer lastUpdateUtc.
            // Never emit a duplicate notification for updates to an existing eventID.
            const bool newerUpdate = ev.lastUpdateUtc.isValid()
                                     && (!it->lastUpdateUtc.isValid() || ev.lastUpdateUtc >= it->lastUpdateUtc);
            if (ev.isEventUpdate || newerUpdate) {
                *it = ev;
            }
        }
    }
    pruneNotifiedHistory(refUtc);

    // Prune events older than 24h only if they are not among the newest kDisplayLimit (10)
    // display-eligible (M >= 4.0) events.
    if (m_byEventId.size() > kDisplayLimit) {
        QVector<QuakeEvent> displayEligible;
        for (const QuakeEvent &ev : std::as_const(m_byEventId)) {
            if (ev.magnitude >= kDisplayMinMagnitude) {
                displayEligible.append(ev);
            }
        }
        std::sort(displayEligible.begin(), displayEligible.end(), [](const QuakeEvent &a, const QuakeEvent &b) {
            if (a.timestampUtc != b.timestampUtc) {
                return a.timestampUtc > b.timestampUtc;
            }
            return a.eventId > b.eventId;
        });
        QSet<QString> protectedIds;
        const int keepCount = std::min(static_cast<int>(displayEligible.size()), kDisplayLimit);
        for (int i = 0; i < keepCount; ++i) {
            protectedIds.insert(displayEligible.at(i).eventId);
        }
        for (auto it = m_byEventId.begin(); it != m_byEventId.end();) {
            if (it->timestampUtc < cutoffUtc && !protectedIds.contains(it.key())) {
                it = m_byEventId.erase(it);
            } else {
                ++it;
            }
        }
    }

    // If AFAD returned the maximum 1000 records and the oldest record is still newer than
    // the 24h cutoff, the 24h window is truncated and statistics are incomplete.
    const bool batchTruncated = (rawBatchCount >= AfadProvider::kMaxRecords)
                                && oldestIncomingUtc.isValid()
                                && (oldestIncomingUtc > cutoffUtc);
    const bool truncated = preserveTruncated ? (m_stats.truncated24h || batchTruncated) : batchTruncated;

    m_stats.lastUpdatedUtc = refUtc;
    m_staleData = false;
    m_lastError.clear();

    rebuildViewsAndStats(refUtc, truncated);

    if (persistToCache) {
        QVector<QuakeEvent> allEvents;
        allEvents.reserve(m_byEventId.size());
        for (const QuakeEvent &ev : std::as_const(m_byEventId)) {
            allEvents.append(ev);
        }
        QVector<NotifiedEventRecord> notifiedList;
        notifiedList.reserve(m_notifiedEventIds.size());
        for (auto it = m_notifiedEventIds.constBegin(); it != m_notifiedEventIds.constEnd(); ++it) {
            notifiedList.append(NotifiedEventRecord{it.key(), it.value()});
        }
        if (!m_store.save(allEvents, refUtc, truncated, notifiedList)) {
            qWarning() << "EarthquakeModel: failed to persist cache to" << m_store.cacheFilePath();
        }
    }

    emit statusChanged();

    if (m_notificationsEnabled) {
        for (const QuakeEvent &ev : newlyDetectedSignificant) {
            emit significantEarthquakeDetected(
                ev.eventId,
                ev.magnitude,
                ev.magnitudeType,
                ev.location.isEmpty() ? ev.province : ev.location,
                formatTurkeyDateTime(ev.timestampUtc));
        }
    }
}

void EarthquakeModel::pruneNotifiedHistory(const QDateTime &nowUtc)
{
    const QDateTime cutoff = nowUtc.toUTC().addDays(-kNotifiedRetentionDays);
    for (auto it = m_notifiedEventIds.begin(); it != m_notifiedEventIds.end();) {
        if (!it.value().isValid() || it.value() < cutoff) {
            it = m_notifiedEventIds.erase(it);
        } else {
            ++it;
        }
    }
    if (m_notifiedEventIds.size() <= kMaxNotifiedHistory) {
        return;
    }
    QVector<NotifiedEventRecord> sorted;
    sorted.reserve(m_notifiedEventIds.size());
    for (auto it = m_notifiedEventIds.constBegin(); it != m_notifiedEventIds.constEnd(); ++it) {
        sorted.append(NotifiedEventRecord{it.key(), it.value()});
    }
    std::sort(sorted.begin(), sorted.end(), [](const NotifiedEventRecord &a, const NotifiedEventRecord &b) {
        return a.notifiedAtUtc > b.notifiedAtUtc;
    });
    for (int i = kMaxNotifiedHistory; i < sorted.size(); ++i) {
        m_notifiedEventIds.remove(sorted.at(i).eventId);
    }
}

void EarthquakeModel::handleFetchError(const QString &errorMessage)
{
    m_lastError = errorMessage.trimmed();
    m_staleData = true;
    emit statusChanged();
}

void EarthquakeModel::rebuildViewsAndStats(const QDateTime &nowUtc, bool truncated)
{
    const QDateTime cutoffUtc = nowUtc.toUTC().addSecs(-24 * 3600);

    QVector<QuakeEvent> allSorted;
    allSorted.reserve(m_byEventId.size());
    QVector<QuakeEvent> displayCandidates;
    displayCandidates.reserve(m_byEventId.size());
    int total24 = 0;
    int m4Plus = 0;
    double maxMag = 0.0;
    QString maxId;

    for (const QuakeEvent &ev : std::as_const(m_byEventId)) {
        allSorted.append(ev);
        if (ev.magnitude >= m_displayMinMagnitude) {
            displayCandidates.append(ev);
        }
        if (ev.timestampUtc >= cutoffUtc) {
            ++total24;
            if (ev.magnitude >= 4.0) {
                ++m4Plus;
            }
            if (ev.magnitude > maxMag) {
                maxMag = ev.magnitude;
                maxId = ev.eventId;
            }
        }
    }

    auto descTimeCmp = [](const QuakeEvent &a, const QuakeEvent &b) {
        if (a.timestampUtc != b.timestampUtc) {
            return a.timestampUtc > b.timestampUtc;
        }
        return a.eventId > b.eventId;
    };
    std::sort(allSorted.begin(), allSorted.end(), descTimeCmp);
    std::sort(displayCandidates.begin(), displayCandidates.end(), descTimeCmp);

    m_allSortedEvents = std::move(allSorted);
    m_stats.total24h = total24;
    m_stats.maxMagnitude24h = maxMag;
    m_stats.maxMagnitudeEventId = maxId;
    m_stats.m4PlusCount24h = m4Plus;
    m_stats.truncated24h = truncated;

    const int displayCount = std::min(static_cast<int>(displayCandidates.size()), kDisplayLimit);
    QVector<QuakeEvent> topEvents;
    topEvents.reserve(displayCount);
    for (int i = 0; i < displayCount; ++i) {
        topEvents.append(displayCandidates.at(i));
    }

    beginResetModel();
    m_displayEvents = std::move(topEvents);
    endResetModel();

    emit dataUpdated();
}

void EarthquakeModel::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

} // namespace zethropol::earthquake

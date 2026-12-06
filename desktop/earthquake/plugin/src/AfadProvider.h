#pragma once

#include "EarthquakeTypes.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

class QNetworkReply;

namespace zethropol::earthquake {

struct AfadParseResult
{
    bool ok = false;
    int rawRecordCount = 0;
    QVector<QuakeEvent> events;
    QString errorMessage;
};

/// Official AFAD API v2 client:
///   https://servisnet.afad.gov.tr/apigateway/deprem/apiv2/event/filter
class AfadProvider : public QObject
{
    Q_OBJECT

public:
    static constexpr const char *kEndpointUrl =
        "https://servisnet.afad.gov.tr/apigateway/deprem/apiv2/event/filter";
    static constexpr int kMaxRecords = 1000;
    static constexpr int kSignificantLookbackDays = 90;
    static constexpr int kSignificantMaxRecords = 100;
    static constexpr int kTimeoutMs = 15000;
    static constexpr qint64 kMaxResponseBytes = 4 * 1024 * 1024; // 4 MiB

    explicit AfadProvider(QObject *parent = nullptr);
    ~AfadProvider() override;

    /// Builds the official AFAD query URL for a UTC [startUtc, endUtc] window
    /// with limit=1000, orderby=timedesc, and no magnitude filter.
    static QUrl buildFilterUrl(const QDateTime &startUtc, const QDateTime &endUtc);

    /// Builds the official AFAD query URL for recent M >= minMagnitude events
    /// over a wider lookback window (used to keep the main screen populated with
    /// the latest 10 M >= 4.0 earthquakes even when none occurred in the last 24h).
    static QUrl buildSignificantFilterUrl(const QDateTime &startUtc,
                                          const QDateTime &endUtc,
                                          double minMagnitude = 4.0,
                                          int limit = kSignificantMaxRecords);

    /// Pure deterministic parser for AFAD JSON responses (unit-testable offline).
    /// Handles both numeric and string-encoded numbers and skips malformed entries safely.
    static AfadParseResult parseAfadJson(const QByteArray &rawJson);

    bool isFetching() const noexcept { return m_activeReply != nullptr; }

    /// Fetches the last 24 hours from AFAD. Ignores overlapping calls while in flight.
    bool fetchLast24Hours(const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    /// Fetches recent M >= minMagnitude events over the given lookback window.
    bool fetchRecentSignificant(double minMagnitude = 4.0,
                                int lookbackDays = kSignificantLookbackDays,
                                const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    void cancel();

signals:
    void fetchSucceeded(const QVector<zethropol::earthquake::QuakeEvent> &events, int rawRecordCount);
    void significantFetchSucceeded(const QVector<zethropol::earthquake::QuakeEvent> &events);
    void fetchFailed(const QString &errorMessage);

private:
    void cleanupActiveReply();
    void cleanupSignificantReply();

    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_activeReply;
    QTimer m_timeoutTimer;
    QByteArray m_buffer;
    bool m_overflow = false;

    QPointer<QNetworkReply> m_sigReply;
    QTimer m_sigTimeoutTimer;
    QByteArray m_sigBuffer;
    bool m_sigOverflow = false;
};

} // namespace zethropol::earthquake

#include "AfadProvider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>

#include <cmath>

namespace zethropol::earthquake {

namespace {

bool parseJsonDouble(const QJsonValue &val, double *out)
{
    if (!out) {
        return false;
    }
    if (val.isDouble()) {
        const double d = val.toDouble();
        if (std::isfinite(d)) {
            *out = d;
            return true;
        }
        return false;
    }
    if (val.isString()) {
        bool ok = false;
        const double d = val.toString().trimmed().toDouble(&ok);
        if (ok && std::isfinite(d)) {
            *out = d;
            return true;
        }
    }
    return false;
}

bool parseJsonBool(const QJsonValue &val)
{
    if (val.isBool()) {
        return val.toBool();
    }
    if (val.isString()) {
        const QString s = val.toString().trimmed().toLower();
        return s == QLatin1String("true") || s == QLatin1String("1");
    }
    if (val.isDouble()) {
        return val.toInt() != 0;
    }
    return false;
}

QString parseJsonString(const QJsonValue &val)
{
    if (val.isString()) {
        return val.toString().trimmed();
    }
    if (val.isDouble()) {
        return QString::number(val.toInteger());
    }
    return {};
}

} // namespace

AfadProvider::AfadProvider(QObject *parent)
    : QObject(parent)
{
    m_timeoutTimer.setSingleShot(true);
    connect(&m_timeoutTimer, &QTimer::timeout, this, [this]() {
        if (!m_activeReply) {
            return;
        }
        cleanupActiveReply();
        emit fetchFailed(QStringLiteral("AFAD servisi zaman aşımına uğradı (15 sn)."));
    });

    m_sigTimeoutTimer.setSingleShot(true);
    connect(&m_sigTimeoutTimer, &QTimer::timeout, this, [this]() {
        if (!m_sigReply) {
            return;
        }
        cleanupSignificantReply();
    });
}

AfadProvider::~AfadProvider()
{
    cancel();
}

QUrl AfadProvider::buildFilterUrl(const QDateTime &startUtc, const QDateTime &endUtc)
{
    QUrl url(QString::fromLatin1(kEndpointUrl));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("start"), startUtc.toUTC().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss")));
    query.addQueryItem(QStringLiteral("end"), endUtc.toUTC().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss")));
    query.addQueryItem(QStringLiteral("orderby"), QStringLiteral("timedesc"));
    query.addQueryItem(QStringLiteral("limit"), QString::number(kMaxRecords));
    url.setQuery(query);
    return url;
}

QUrl AfadProvider::buildSignificantFilterUrl(const QDateTime &startUtc,
                                             const QDateTime &endUtc,
                                             double minMagnitude,
                                             int limit)
{
    QUrl url(QString::fromLatin1(kEndpointUrl));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("start"), startUtc.toUTC().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss")));
    query.addQueryItem(QStringLiteral("end"), endUtc.toUTC().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss")));
    query.addQueryItem(QStringLiteral("minmag"), QString::number(minMagnitude, 'f', 1));
    query.addQueryItem(QStringLiteral("orderby"), QStringLiteral("timedesc"));
    query.addQueryItem(QStringLiteral("limit"), QString::number(std::max(1, limit)));
    url.setQuery(query);
    return url;
}

AfadParseResult AfadProvider::parseAfadJson(const QByteArray &rawJson)
{
    AfadParseResult result;
    if (rawJson.trimmed().isEmpty()) {
        result.errorMessage = QStringLiteral("AFAD yanıtı boş.");
        return result;
    }

    QJsonParseError parseErr;
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson, &parseErr);
    if (parseErr.error != QJsonParseError::NoError) {
        result.errorMessage = QStringLiteral("AFAD JSON ayrıştırma hatası: %1").arg(parseErr.errorString());
        return result;
    }
    if (!doc.isArray()) {
        result.errorMessage = QStringLiteral("AFAD yanıtı beklenen dizi biçiminde değil.");
        return result;
    }

    const QJsonArray arr = doc.array();
    result.rawRecordCount = arr.size();
    result.events.reserve(arr.size());

    for (const QJsonValue &item : arr) {
        if (!item.isObject()) {
            continue;
        }
        const QJsonObject obj = item.toObject();
        const QString eventId = parseJsonString(obj.value(QStringLiteral("eventID")));
        const QDateTime utcDt = parseAfadUtcDateTime(parseJsonString(obj.value(QStringLiteral("date"))));
        double lat = 0.0;
        double lon = 0.0;
        double depth = 0.0;
        double mag = 0.0;
        const bool hasLat = parseJsonDouble(obj.value(QStringLiteral("latitude")), &lat);
        const bool hasLon = parseJsonDouble(obj.value(QStringLiteral("longitude")), &lon);
        const bool hasMag = parseJsonDouble(obj.value(QStringLiteral("magnitude")), &mag);
        parseJsonDouble(obj.value(QStringLiteral("depth")), &depth);

        if (eventId.isEmpty() || !utcDt.isValid() || !hasLat || !hasLon || !hasMag) {
            continue;
        }
        if (lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) {
            continue;
        }

        QuakeEvent ev;
        ev.eventId = eventId;
        ev.timestampUtc = utcDt;
        ev.timestampTurkey = toTurkeyLocalTime(utcDt);
        ev.latitude = lat;
        ev.longitude = lon;
        ev.depthKm = std::max(0.0, depth);
        ev.magnitude = mag;
        ev.magnitudeType = parseJsonString(obj.value(QStringLiteral("type")));
        ev.country = parseJsonString(obj.value(QStringLiteral("country")));
        ev.province = parseJsonString(obj.value(QStringLiteral("province")));
        ev.district = parseJsonString(obj.value(QStringLiteral("district")));
        ev.neighborhood = parseJsonString(obj.value(QStringLiteral("neighborhood")));
        ev.location = parseJsonString(obj.value(QStringLiteral("location")));
        ev.isEventUpdate = parseJsonBool(obj.value(QStringLiteral("isEventUpdate")));
        ev.lastUpdateUtc = parseAfadUtcDateTime(parseJsonString(obj.value(QStringLiteral("lastUpdateDate"))));
        ev.source = QStringLiteral("AFAD");
        ev.sourceReadings.append(QuakeSourceReading{
            ev.source,
            ev.eventId,
            ev.magnitude,
            ev.magnitudeType,
        });

        result.events.append(std::move(ev));
    }

    result.ok = true;
    return result;
}

bool AfadProvider::fetchLast24Hours(const QDateTime &nowUtc)
{
    if (m_activeReply) {
        return false; // Prevent overlapping concurrent requests
    }

    const QDateTime endUtc = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime startUtc = endUtc.addSecs(-24 * 3600);
    const QUrl url = buildFilterUrl(startUtc, endUtc);
    if (url.scheme() != QLatin1String("https")) {
        emit fetchFailed(QStringLiteral("Yalnızca HTTPS AFAD bağlantısına izin verilir."));
        return false;
    }

    QNetworkRequest req(url);
    req.setRawHeader("Accept", "application/json");
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zethropol-Earthquake/0.1"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    m_buffer.clear();
    m_overflow = false;
    m_activeReply = m_network.get(req);
    m_timeoutTimer.start(kTimeoutMs);

    connect(m_activeReply, &QNetworkReply::readyRead, this, [this]() {
        if (!m_activeReply || m_overflow) {
            return;
        }
        const QByteArray chunk = m_activeReply->readAll();
        if (m_buffer.size() + chunk.size() > kMaxResponseBytes) {
            m_overflow = true;
            cleanupActiveReply();
            emit fetchFailed(QStringLiteral("AFAD yanıtı 4 MiB boyut sınırını aştı."));
            return;
        }
        m_buffer.append(chunk);
    });

    connect(m_activeReply, &QNetworkReply::finished, this, [this]() {
        if (!m_activeReply) {
            return;
        }
        m_timeoutTimer.stop();
        const auto netErr = m_activeReply->error();
        const QString errStr = m_activeReply->errorString();
        const int httpStatus = m_activeReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray payload = m_buffer;
        cleanupActiveReply();

        if (m_overflow) {
            return;
        }
        if (netErr != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            emit fetchFailed(QStringLiteral("AFAD ağ hatası (HTTP %1): %2").arg(httpStatus).arg(errStr));
            return;
        }

        const AfadParseResult parsed = parseAfadJson(payload);
        if (!parsed.ok) {
            emit fetchFailed(parsed.errorMessage);
            return;
        }
        emit fetchSucceeded(parsed.events, parsed.rawRecordCount);
    });

    return true;
}

bool AfadProvider::fetchRecentSignificant(double minMagnitude, int lookbackDays, const QDateTime &nowUtc)
{
    if (m_sigReply) {
        return false;
    }

    const QDateTime endUtc = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime startUtc = endUtc.addDays(-std::max(1, lookbackDays));
    const QUrl url = buildSignificantFilterUrl(startUtc, endUtc, minMagnitude, kSignificantMaxRecords);
    if (url.scheme() != QLatin1String("https")) {
        return false;
    }

    QNetworkRequest req(url);
    req.setRawHeader("Accept", "application/json");
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zethropol-Earthquake/0.1"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    m_sigBuffer.clear();
    m_sigOverflow = false;
    m_sigReply = m_network.get(req);
    m_sigTimeoutTimer.start(kTimeoutMs);

    connect(m_sigReply, &QNetworkReply::readyRead, this, [this]() {
        if (!m_sigReply || m_sigOverflow) {
            return;
        }
        const QByteArray chunk = m_sigReply->readAll();
        if (m_sigBuffer.size() + chunk.size() > kMaxResponseBytes) {
            m_sigOverflow = true;
            cleanupSignificantReply();
            return;
        }
        m_sigBuffer.append(chunk);
    });

    connect(m_sigReply, &QNetworkReply::finished, this, [this]() {
        if (!m_sigReply) {
            return;
        }
        m_sigTimeoutTimer.stop();
        const auto netErr = m_sigReply->error();
        const int httpStatus = m_sigReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray payload = m_sigBuffer;
        cleanupSignificantReply();

        if (m_sigOverflow || netErr != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
            return;
        }
        const AfadParseResult parsed = parseAfadJson(payload);
        if (!parsed.ok) {
            return;
        }
        emit significantFetchSucceeded(parsed.events);
    });

    return true;
}

void AfadProvider::cancel()
{
    m_timeoutTimer.stop();
    cleanupActiveReply();
    m_sigTimeoutTimer.stop();
    cleanupSignificantReply();
}

void AfadProvider::cleanupActiveReply()
{
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
}

void AfadProvider::cleanupSignificantReply()
{
    if (m_sigReply) {
        m_sigReply->disconnect(this);
        m_sigReply->abort();
        m_sigReply->deleteLater();
        m_sigReply = nullptr;
    }
}

} // namespace zethropol::earthquake

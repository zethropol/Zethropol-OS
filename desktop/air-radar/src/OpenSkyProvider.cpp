#include "OpenSkyProvider.h"
#include "AdsbLolProvider.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimeZone>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace zethropol::airradar {

OpenSkyProvider::OpenSkyProvider(QObject *parent)
    : IFlightProvider(parent)
{
}

OpenSkyProvider::~OpenSkyProvider()
{
    cancel();
}

QString OpenSkyProvider::buildBoundingBoxUrl(double latitude, double longitude, int radiusNm)
{
    const double clampedLat = std::clamp(latitude, -85.0, 85.0);
    const double clampedLon = std::clamp(longitude, -180.0, 180.0);
    const double radiusKm = static_cast<double>(std::clamp(radiusNm, 1, 250)) * 1.852;

    const double deltaLat = radiusKm / 111.32;
    const double cosLat = std::max(0.15, std::cos(clampedLat * M_PI / 180.0));
    const double deltaLon = radiusKm / (111.32 * cosLat);

    const double lamin = std::clamp(clampedLat - deltaLat, -90.0, 90.0);
    const double lamax = std::clamp(clampedLat + deltaLat, -90.0, 90.0);
    const double lomin = std::clamp(clampedLon - deltaLon, -180.0, 180.0);
    const double lomax = std::clamp(clampedLon + deltaLon, -180.0, 180.0);

    return QStringLiteral("https://opensky-network.org/api/states/all?lamin=%1&lomin=%2&lamax=%3&lomax=%4")
        .arg(QString::number(lamin, 'f', 4),
             QString::number(lomin, 'f', 4),
             QString::number(lamax, 'f', 4),
             QString::number(lomax, 'f', 4));
}

ProviderFetchResult OpenSkyProvider::parseStatesResponse(const QByteArray &rawJson, const QDateTime &nowUtc)
{
    ProviderFetchResult res;
    res.providerId = QStringLiteral("opensky");
    res.providerDisplayName = QStringLiteral("OpenSky Network");
    res.fetchedAtUtc = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();

    const QJsonDocument doc = QJsonDocument::fromJson(rawJson);
    if (!doc.isObject()) {
        res.errorMessage = QStringLiteral("OpenSky Network geçersiz JSON yanıtı döndürdü.");
        return res;
    }

    const QJsonObject root = doc.object();
    const QJsonValue statesVal = root.value(QStringLiteral("states"));
    if (!statesVal.isArray() && !statesVal.isNull()) {
        res.errorMessage = QStringLiteral("OpenSky Network beklenmeyen states biçimi döndürdü.");
        return res;
    }

    const QJsonArray states = statesVal.toArray();
    QHash<QString, int> indexByIcao;
    res.flights.reserve(states.size());

    for (const QJsonValue &entry : states) {
        if (!entry.isArray()) {
            continue;
        }
        const QJsonArray row = entry.toArray();
        if (row.size() < 12) {
            continue;
        }

        const QString icao = row.at(0).toString().trimmed().toLower();
        if (icao.isEmpty()) {
            continue;
        }

        const QJsonValue lonVal = row.at(5);
        const QJsonValue latVal = row.at(6);
        if (!latVal.isDouble() || !lonVal.isDouble()) {
            continue;
        }
        const double lat = latVal.toDouble();
        const double lon = lonVal.toDouble();
        if (!std::isfinite(lat) || !std::isfinite(lon)
            || lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) {
            continue;
        }

        FlightRecord rec;
        rec.icao24 = icao;
        rec.callsign = row.at(1).toString().trimmed();
        if (row.size() > 14 && row.at(14).isString()) {
            rec.squawk = row.at(14).toString().trimmed();
        }
        rec.operatorName = row.at(2).toString().trimmed(); // Origin country fallback when operator unavailable

        const bool onGround = row.at(8).toBool(false);
        const QJsonValue baroAltM = row.at(7);
        const QJsonValue geoAltM = row.size() > 13 ? row.at(13) : QJsonValue();
        if (onGround) {
            rec.hasAltitude = true;
            rec.altitudeFeet = 0;
        } else if (baroAltM.isDouble() && std::isfinite(baroAltM.toDouble())) {
            rec.hasAltitude = true;
            rec.altitudeFeet = static_cast<int>(std::lround(baroAltM.toDouble() * 3.28084));
        } else if (geoAltM.isDouble() && std::isfinite(geoAltM.toDouble())) {
            rec.hasAltitude = true;
            rec.altitudeFeet = static_cast<int>(std::lround(geoAltM.toDouble() * 3.28084));
        }

        const QJsonValue velMs = row.at(9);
        if (velMs.isDouble() && std::isfinite(velMs.toDouble())) {
            rec.hasGroundSpeed = true;
            rec.groundSpeedKnots = velMs.toDouble() * 1.943844;
        }

        const QJsonValue trackVal = row.at(10);
        if (trackVal.isDouble() && std::isfinite(trackVal.toDouble())) {
            rec.hasHeading = true;
            rec.headingDeg = std::fmod(trackVal.toDouble() + 360.0, 360.0);
        }

        const QJsonValue vrMs = row.at(11);
        if (vrMs.isDouble() && std::isfinite(vrMs.toDouble())) {
            rec.hasVerticalRate = true;
            rec.verticalRateFpm = static_cast<int>(std::lround(vrMs.toDouble() * 196.8504));
        }

        rec.latitude = lat;
        rec.longitude = lon;

        const QJsonValue lastContact = row.at(4);
        if (lastContact.isDouble() && lastContact.toDouble() > 0.0) {
            rec.lastSeenUtc = QDateTime::fromSecsSinceEpoch(
                static_cast<qint64>(std::llround(lastContact.toDouble())), QTimeZone::UTC);
        } else {
            rec.lastSeenUtc = res.fetchedAtUtc;
        }

        const auto existingIt = indexByIcao.constFind(icao);
        if (existingIt != indexByIcao.constEnd()) {
            res.flights[existingIt.value()] = rec;
        } else {
            indexByIcao.insert(icao, res.flights.size());
            res.flights.append(rec);
        }
    }

    res.ok = true;
    res.httpStatus = 200;
    return res;
}

void OpenSkyProvider::fetchPoint(double latitude, double longitude, int radiusNm)
{
    cancel();

    const QUrl url(buildBoundingBoxUrl(latitude, longitude, radiusNm));
    QNetworkRequest req(url);
    req.setTransferTimeout(kDefaultTimeoutMs);
    req.setRawHeader("Accept", "application/json");
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolAirRadar/0.2.0"));

    QNetworkReply *reply = m_network.get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        if (m_activeReply == reply) {
            m_activeReply = nullptr;
        }
        const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QByteArray retryAfter = reply->rawHeader("Retry-After");
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString errStr = reply->errorString();
        reply->deleteLater();

        if (netErr == QNetworkReply::OperationCanceledError) {
            return;
        }

        if (statusCode == 429) {
            ProviderFetchResult res;
            res.ok = false;
            res.rateLimited = true;
            res.httpStatus = 429;
            res.providerId = providerId();
            res.providerDisplayName = displayName();
            res.retryAfterSec = AdsbLolProvider::parseRetryAfterSeconds(retryAfter, 60);
            res.fetchedAtUtc = QDateTime::currentDateTimeUtc();
            res.errorMessage = QStringLiteral("OpenSky hız sınırına ulaşıldı (HTTP 429). %1 sn sonra yeniden denenecek.")
                                   .arg(res.retryAfterSec);
            emit fetchCompleted(res);
            return;
        }

        if (netErr != QNetworkReply::NoError || (statusCode != 0 && statusCode >= 400)) {
            ProviderFetchResult res;
            res.ok = false;
            res.httpStatus = statusCode;
            res.providerId = providerId();
            res.providerDisplayName = displayName();
            res.fetchedAtUtc = QDateTime::currentDateTimeUtc();
            res.errorMessage = QStringLiteral("OpenSky bağlantı hatası: %1").arg(errStr);
            emit fetchCompleted(res);
            return;
        }

        emit fetchCompleted(parseStatesResponse(body));
    });
}

void OpenSkyProvider::cancel()
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
}

} // namespace zethropol::airradar

#include "AdsbLolProvider.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

namespace zethropol::airradar {

AdsbLolProvider::AdsbLolProvider(QObject *parent)
    : IFlightProvider(parent)
{
}

AdsbLolProvider::~AdsbLolProvider()
{
    cancel();
}

QString AdsbLolProvider::buildPointUrl(double latitude, double longitude, int radiusNm)
{
    const int clampedRadius = std::clamp(radiusNm, 1, 250);
    return QStringLiteral("https://api.adsb.lol/v2/point/%1/%2/%3")
        .arg(QString::number(latitude, 'f', 4),
             QString::number(longitude, 'f', 4),
             QString::number(clampedRadius));
}

int AdsbLolProvider::parseRetryAfterSeconds(const QByteArray &headerValue, int defaultBackoffSec)
{
    const QString trimmed = QString::fromLatin1(headerValue).trimmed();
    if (trimmed.isEmpty()) {
        return std::max(10, defaultBackoffSec);
    }
    bool ok = false;
    const int secs = trimmed.toInt(&ok);
    if (ok && secs > 0) {
        return std::clamp(secs, 5, 600);
    }
    const QDateTime dt = QDateTime::fromString(trimmed, Qt::RFC2822Date);
    if (dt.isValid()) {
        const qint64 delta = QDateTime::currentDateTimeUtc().secsTo(dt.toUTC());
        if (delta > 0) {
            return static_cast<int>(std::clamp<qint64>(delta, 5, 600));
        }
    }
    return std::max(10, defaultBackoffSec);
}

ProviderFetchResult AdsbLolProvider::parsePointResponse(const QByteArray &rawJson, const QDateTime &nowUtc)
{
    ProviderFetchResult res;
    res.providerId = QStringLiteral("adsb-lol");
    res.providerDisplayName = QStringLiteral("ADSB.lol");
    res.fetchedAtUtc = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();

    const QJsonDocument doc = QJsonDocument::fromJson(rawJson);
    if (!doc.isObject()) {
        res.errorMessage = QStringLiteral("ADSB.lol geçersiz JSON yanıtı döndürdü.");
        return res;
    }

    const QJsonObject root = doc.object();
    const QJsonArray acArray = root.value(QStringLiteral("ac")).toArray();

    // Deduplicate strictly by canonical lowercase ICAO24 hex
    QHash<QString, int> indexByIcao;
    res.flights.reserve(acArray.size());

    for (const QJsonValue &val : acArray) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString icao = obj.value(QStringLiteral("hex")).toString().trimmed().toLower();
        if (icao.isEmpty()) {
            continue;
        }
        const QJsonValue latVal = obj.value(QStringLiteral("lat"));
        const QJsonValue lonVal = obj.value(QStringLiteral("lon"));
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
        rec.callsign = obj.value(QStringLiteral("flight")).toString().trimmed();
        rec.squawk = obj.value(QStringLiteral("squawk")).toString().trimmed();

        const QString desc = obj.value(QStringLiteral("desc")).toString().trimmed();
        const QString typeCode = obj.value(QStringLiteral("t")).toString().trimmed();
        rec.aircraftModel = !desc.isEmpty() ? desc : typeCode;

        rec.operatorName = obj.value(QStringLiteral("ownOp")).toString().trimmed();

        const QJsonValue altBaro = obj.value(QStringLiteral("alt_baro"));
        const QJsonValue altGeom = obj.value(QStringLiteral("alt_geom"));
        if (altBaro.isDouble()) {
            rec.hasAltitude = true;
            rec.altitudeFeet = static_cast<int>(std::lround(altBaro.toDouble()));
        } else if (altBaro.toString().compare(QStringLiteral("ground"), Qt::CaseInsensitive) == 0) {
            rec.hasAltitude = true;
            rec.altitudeFeet = 0;
        } else if (altGeom.isDouble()) {
            rec.hasAltitude = true;
            rec.altitudeFeet = static_cast<int>(std::lround(altGeom.toDouble()));
        }

        const QJsonValue gsVal = obj.value(QStringLiteral("gs"));
        if (gsVal.isDouble() && std::isfinite(gsVal.toDouble())) {
            rec.hasGroundSpeed = true;
            rec.groundSpeedKnots = gsVal.toDouble();
        }

        const QJsonValue trackVal = obj.value(QStringLiteral("track"));
        if (trackVal.isDouble() && std::isfinite(trackVal.toDouble())) {
            rec.hasHeading = true;
            rec.headingDeg = std::fmod(trackVal.toDouble() + 360.0, 360.0);
        }

        const QJsonValue vrBaro = obj.value(QStringLiteral("baro_rate"));
        const QJsonValue vrGeom = obj.value(QStringLiteral("geom_rate"));
        if (vrBaro.isDouble()) {
            rec.hasVerticalRate = true;
            rec.verticalRateFpm = static_cast<int>(std::lround(vrBaro.toDouble()));
        } else if (vrGeom.isDouble()) {
            rec.hasVerticalRate = true;
            rec.verticalRateFpm = static_cast<int>(std::lround(vrGeom.toDouble()));
        }

        rec.latitude = lat;
        rec.longitude = lon;

        const double seenPosSec = obj.value(QStringLiteral("seen_pos")).toDouble(
            obj.value(QStringLiteral("seen")).toDouble(0.0));
        rec.lastSeenUtc = res.fetchedAtUtc.addMSecs(-static_cast<qint64>(std::max(0.0, seenPosSec) * 1000.0));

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

void AdsbLolProvider::fetchPoint(double latitude, double longitude, int radiusNm)
{
    cancel();

    const int clampedRadius = std::clamp(radiusNm, 1, 250);
    const QString latStr = QString::number(latitude, 'f', 4);
    const QString lonStr = QString::number(longitude, 'f', 4);
    const QString radStr = QString::number(clampedRadius);

    const QStringList mirrors = {
        QStringLiteral("https://opendata.adsb.fi/api/v2/lat/%1/lon/%2/dist/%3").arg(latStr, lonStr, radStr),
        QStringLiteral("https://api.adsb.lol/v2/point/%1/%2/%3").arg(latStr, lonStr, radStr),
        QStringLiteral("https://api.airplanes.live/v2/point/%1/%2/%3").arg(latStr, lonStr, radStr)
    };
    const QStringList labels = {
        QStringLiteral("ADSB.fi"),
        QStringLiteral("ADSB.lol"),
        QStringLiteral("Airplanes.live")
    };

    auto tryMirror = std::make_shared<std::function<void(int)>>();
    *tryMirror = [this, mirrors, labels, tryMirror](int idx) {
        QNetworkRequest req(QUrl(mirrors.at(idx)));
        req.setTransferTimeout(kDefaultTimeoutMs);
        req.setRawHeader("Accept", "application/json");
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolAirRadar/0.2.0"));

        QNetworkReply *reply = m_network.get(req);
        m_activeReply = reply;

        connect(reply, &QNetworkReply::finished, this, [this, reply, idx, mirrors, labels, tryMirror]() {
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

            const bool failed = (netErr != QNetworkReply::NoError || statusCode == 429 || (statusCode != 0 && statusCode >= 400));
            if (!failed) {
                ProviderFetchResult parsed = parsePointResponse(body);
                if (parsed.ok && (!parsed.flights.isEmpty() || idx + 1 >= mirrors.size())) {
                    parsed.providerDisplayName = labels.at(idx);
                    emit fetchCompleted(parsed);
                    return;
                }
            }

            if (idx + 1 < mirrors.size()) {
                (*tryMirror)(idx + 1);
                return;
            }

            ProviderFetchResult res;
            res.ok = false;
            res.rateLimited = (statusCode == 429);
            res.httpStatus = statusCode;
            res.providerId = providerId();
            res.providerDisplayName = displayName();
            res.retryAfterSec = (statusCode == 429) ? parseRetryAfterSeconds(retryAfter, 60) : 0;
            res.fetchedAtUtc = QDateTime::currentDateTimeUtc();
            res.errorMessage = (statusCode == 429)
                ? QStringLiteral("API hız sınırına ulaşıldı (HTTP 429). %1 sn sonra yeniden denenecek.").arg(res.retryAfterSec)
                : QStringLiteral("ADSB bağlantı hatası: %1").arg(errStr);
            emit fetchCompleted(res);
        });
    };

    (*tryMirror)(0);
}

void AdsbLolProvider::cancel()
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
}

} // namespace zethropol::airradar

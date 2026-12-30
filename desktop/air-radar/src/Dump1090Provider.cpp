#include "Dump1090Provider.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace zethropol::airradar {

Dump1090Provider::Dump1090Provider(const QString &endpointUrl, QObject *parent)
    : IFlightProvider(parent)
{
    setEndpointUrl(endpointUrl);
}

Dump1090Provider::~Dump1090Provider()
{
    cancel();
}

bool Dump1090Provider::isValidEndpointUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    if (trimmed.startsWith(QLatin1Char('/'))) {
        return true;
    }
    const QUrl parsed(trimmed);
    if (!parsed.isValid()) {
        return false;
    }
    const QString scheme = parsed.scheme().toLower();
    if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
        return !parsed.host().isEmpty();
    }
    if (scheme == QLatin1String("file")) {
        return !parsed.toLocalFile().isEmpty();
    }
    return false;
}

void Dump1090Provider::setEndpointUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    if (isValidEndpointUrl(trimmed)) {
        m_endpointUrl = trimmed;
    } else if (m_endpointUrl.isEmpty()) {
        m_endpointUrl = QStringLiteral("http://127.0.0.1:8080/data/aircraft.json");
    }
}

double Dump1090Provider::haversineKm(double lat1, double lon1, double lat2, double lon2)
{
    constexpr double kEarthRadiusKm = 6371.0;
    const double dLat = (lat2 - lat1) * M_PI / 180.0;
    const double dLon = (lon2 - lon1) * M_PI / 180.0;
    const double rLat1 = lat1 * M_PI / 180.0;
    const double rLat2 = lat2 * M_PI / 180.0;
    const double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0)
                     + std::cos(rLat1) * std::cos(rLat2) * std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    const double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(std::max(0.0, 1.0 - a)));
    return kEarthRadiusKm * c;
}

ProviderFetchResult Dump1090Provider::parseAircraftJson(const QByteArray &rawJson,
                                                        double centerLat,
                                                        double centerLon,
                                                        int radiusNm,
                                                        const QDateTime &nowUtc)
{
    ProviderFetchResult res;
    res.providerId = QStringLiteral("dump1090-local");
    res.providerDisplayName = QStringLiteral("Yerel ADS-B (dump1090)");
    res.fetchedAtUtc = nowUtc.isValid() ? nowUtc.toUTC() : QDateTime::currentDateTimeUtc();

    const QJsonDocument doc = QJsonDocument::fromJson(rawJson);
    if (!doc.isObject()) {
        res.errorMessage = QStringLiteral("Yerel dump1090/readsb geçersiz aircraft.json döndürdü.");
        return res;
    }

    const QJsonObject root = doc.object();
    const QJsonValue acVal = root.value(QStringLiteral("aircraft"));
    if (!acVal.isArray()) {
        res.errorMessage = QStringLiteral("aircraft.json içinde 'aircraft' dizisi bulunamadı.");
        return res;
    }

    const double maxRadiusKm = static_cast<double>(std::clamp(radiusNm, 1, 500)) * 1.852;
    const QJsonArray acArray = acVal.toArray();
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

        if (haversineKm(centerLat, centerLon, lat, lon) > maxRadiusKm) {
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

        // dump1090-fa/readsb uses alt_baro/alt_geom; older dump1090 uses altitude
        const QJsonValue altBaro = obj.contains(QStringLiteral("alt_baro"))
            ? obj.value(QStringLiteral("alt_baro"))
            : obj.value(QStringLiteral("altitude"));
        const QJsonValue altGeom = obj.value(QStringLiteral("alt_geom"));
        if (altBaro.isDouble() && std::isfinite(altBaro.toDouble())) {
            rec.hasAltitude = true;
            rec.altitudeFeet = static_cast<int>(std::lround(altBaro.toDouble()));
        } else if (altBaro.toString().compare(QStringLiteral("ground"), Qt::CaseInsensitive) == 0) {
            rec.hasAltitude = true;
            rec.altitudeFeet = 0;
        } else if (altGeom.isDouble() && std::isfinite(altGeom.toDouble())) {
            rec.hasAltitude = true;
            rec.altitudeFeet = static_cast<int>(std::lround(altGeom.toDouble()));
        }

        const QJsonValue gsVal = obj.contains(QStringLiteral("gs"))
            ? obj.value(QStringLiteral("gs"))
            : obj.value(QStringLiteral("speed"));
        if (gsVal.isDouble() && std::isfinite(gsVal.toDouble())) {
            rec.hasGroundSpeed = true;
            rec.groundSpeedKnots = gsVal.toDouble();
        }

        const QJsonValue trackVal = obj.value(QStringLiteral("track"));
        if (trackVal.isDouble() && std::isfinite(trackVal.toDouble())) {
            rec.hasHeading = true;
            rec.headingDeg = std::fmod(trackVal.toDouble() + 360.0, 360.0);
        }

        const QJsonValue vrVal = obj.contains(QStringLiteral("baro_rate"))
            ? obj.value(QStringLiteral("baro_rate"))
            : (obj.contains(QStringLiteral("vert_rate"))
                   ? obj.value(QStringLiteral("vert_rate"))
                   : obj.value(QStringLiteral("geom_rate")));
        if (vrVal.isDouble() && std::isfinite(vrVal.toDouble())) {
            rec.hasVerticalRate = true;
            rec.verticalRateFpm = static_cast<int>(std::lround(vrVal.toDouble()));
        }

        rec.latitude = lat;
        rec.longitude = lon;

        const double seenSec = obj.value(QStringLiteral("seen_pos")).toDouble(
            obj.value(QStringLiteral("seen")).toDouble(0.0));
        rec.lastSeenUtc = res.fetchedAtUtc.addMSecs(-static_cast<qint64>(std::max(0.0, seenSec) * 1000.0));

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

void Dump1090Provider::fetchPoint(double latitude, double longitude, int radiusNm)
{
    cancel();

    // Local file path support (e.g., /run/readsb/aircraft.json or file:///run/dump1090-fa/aircraft.json)
    QString localFilePath;
    if (m_endpointUrl.startsWith(QLatin1Char('/'))) {
        localFilePath = m_endpointUrl;
    } else {
        const QUrl parsed(m_endpointUrl);
        if (parsed.scheme().compare(QStringLiteral("file"), Qt::CaseInsensitive) == 0) {
            localFilePath = parsed.toLocalFile();
        }
    }

    if (!localFilePath.isEmpty()) {
        QFile f(localFilePath);
        if (!f.open(QIODevice::ReadOnly)) {
            ProviderFetchResult res;
            res.ok = false;
            res.providerId = providerId();
            res.providerDisplayName = displayName();
            res.fetchedAtUtc = QDateTime::currentDateTimeUtc();
            res.errorMessage = QStringLiteral("Yerel aircraft.json okunamadı: %1").arg(localFilePath);
            emit fetchCompleted(res);
            return;
        }
        const QByteArray raw = f.readAll();
        f.close();
        emit fetchCompleted(parseAircraftJson(raw, latitude, longitude, radiusNm));
        return;
    }

    const QUrl url(m_endpointUrl);
    QNetworkRequest req(url);
    req.setTransferTimeout(kDefaultTimeoutMs);
    req.setRawHeader("Accept", "application/json");
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolAirRadar/0.2.0"));

    QNetworkReply *reply = m_network.get(req);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply, latitude, longitude, radiusNm]() {
        if (m_activeReply == reply) {
            m_activeReply = nullptr;
        }
        const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QNetworkReply::NetworkError netErr = reply->error();
        const QString errStr = reply->errorString();
        reply->deleteLater();

        if (netErr == QNetworkReply::OperationCanceledError) {
            return;
        }

        if (netErr != QNetworkReply::NoError || (statusCode != 0 && statusCode >= 400)) {
            ProviderFetchResult res;
            res.ok = false;
            res.httpStatus = statusCode;
            res.providerId = providerId();
            res.providerDisplayName = displayName();
            res.fetchedAtUtc = QDateTime::currentDateTimeUtc();
            res.errorMessage = QStringLiteral("Yerel dump1090 bağlantı hatası: %1").arg(errStr);
            emit fetchCompleted(res);
            return;
        }

        emit fetchCompleted(parseAircraftJson(body, latitude, longitude, radiusNm));
    });
}

void Dump1090Provider::cancel()
{
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
}

} // namespace zethropol::airradar

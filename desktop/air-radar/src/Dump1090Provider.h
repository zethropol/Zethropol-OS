#pragma once

#include "IFlightProvider.h"

#include <QNetworkAccessManager>
#include <QPointer>

class QNetworkReply;

namespace zethropol::airradar {

class Dump1090Provider : public IFlightProvider {
    Q_OBJECT

public:
    static constexpr int kDefaultTimeoutMs = 5000;

    explicit Dump1090Provider(const QString &endpointUrl = QStringLiteral("http://127.0.0.1:8080/data/aircraft.json"),
                              QObject *parent = nullptr);
    ~Dump1090Provider() override;

    QString providerId() const override { return QStringLiteral("dump1090-local"); }
    QString displayName() const override { return QStringLiteral("Yerel ADS-B (dump1090)"); }

    QString endpointUrl() const { return m_endpointUrl; }
    void setEndpointUrl(const QString &url);

    void fetchPoint(double latitude, double longitude, int radiusNm) override;
    void cancel() override;

    static bool isValidEndpointUrl(const QString &url);
    static double haversineKm(double lat1, double lon1, double lat2, double lon2);
    static ProviderFetchResult parseAircraftJson(const QByteArray &rawJson,
                                                 double centerLat,
                                                 double centerLon,
                                                 int radiusNm,
                                                 const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

private:
    QString m_endpointUrl;
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_activeReply;
};

} // namespace zethropol::airradar

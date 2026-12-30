#pragma once

#include "IFlightProvider.h"

#include <QNetworkAccessManager>
#include <QPointer>

class QNetworkReply;

namespace zethropol::airradar {

class OpenSkyProvider : public IFlightProvider {
    Q_OBJECT

public:
    static constexpr int kDefaultTimeoutMs = 12000;

    explicit OpenSkyProvider(QObject *parent = nullptr);
    ~OpenSkyProvider() override;

    QString providerId() const override { return QStringLiteral("opensky"); }
    QString displayName() const override { return QStringLiteral("OpenSky Network"); }

    void fetchPoint(double latitude, double longitude, int radiusNm) override;
    void cancel() override;

    static QString buildBoundingBoxUrl(double latitude, double longitude, int radiusNm);
    static ProviderFetchResult parseStatesResponse(const QByteArray &rawJson,
                                                   const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());

private:
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_activeReply;
};

} // namespace zethropol::airradar

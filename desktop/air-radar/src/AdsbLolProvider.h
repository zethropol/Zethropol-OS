#pragma once

#include "IFlightProvider.h"

#include <QNetworkAccessManager>
#include <QPointer>

class QNetworkReply;

namespace zethropol::airradar {

class AdsbLolProvider : public IFlightProvider {
    Q_OBJECT

public:
    static constexpr int kDefaultTimeoutMs = 12000;

    explicit AdsbLolProvider(QObject *parent = nullptr);
    ~AdsbLolProvider() override;

    QString providerId() const override { return QStringLiteral("adsb-lol"); }
    QString displayName() const override { return QStringLiteral("ADSB.lol"); }

    void fetchPoint(double latitude, double longitude, int radiusNm) override;
    void cancel() override;

    static QString buildPointUrl(double latitude, double longitude, int radiusNm);
    static ProviderFetchResult parsePointResponse(const QByteArray &rawJson,
                                                  const QDateTime &nowUtc = QDateTime::currentDateTimeUtc());
    static int parseRetryAfterSeconds(const QByteArray &headerValue, int defaultBackoffSec = 60);

private:
    QNetworkAccessManager m_network;
    QPointer<QNetworkReply> m_activeReply;
};

} // namespace zethropol::airradar

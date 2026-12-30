#pragma once

#include "FlightTypes.h"
#include <QObject>
#include <QString>

namespace zethropol::airradar {

class IFlightProvider : public QObject {
    Q_OBJECT

public:
    explicit IFlightProvider(QObject *parent = nullptr) : QObject(parent) {}
    ~IFlightProvider() override = default;

    virtual QString providerId() const = 0;
    virtual QString displayName() const = 0;
    virtual void fetchPoint(double latitude, double longitude, int radiusNm) = 0;
    virtual void cancel() = 0;

signals:
    void fetchCompleted(const zethropol::airradar::ProviderFetchResult &result);
};

} // namespace zethropol::airradar

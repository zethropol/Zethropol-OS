#pragma once

#include "performance/PerformanceTypes.h"

#include <QObject>
#include <functional>

namespace zethropol::devicecenter {

struct PerformanceFetchResult {
    bool success = false;
    bool toolMissing = false;
    PerformanceSnapshot snapshot;
    QString errorMessage;
};

class IPerformanceAdapter : public QObject {
    Q_OBJECT

public:
    using FetchCallback = std::function<void(const PerformanceFetchResult &)>;

    explicit IPerformanceAdapter(QObject *parent = nullptr) : QObject(parent) {}
    ~IPerformanceAdapter() override = default;

    virtual PerformanceCapabilities capabilities() const noexcept = 0;

    virtual void fetchSnapshot(const QString &deviceId,
                               const QString &endpointId,
                               FetchCallback callback) = 0;
    virtual void cancel() = 0;
};

} // namespace zethropol::devicecenter

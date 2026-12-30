#pragma once

#include "IFlightProvider.h"

#include <QDateTime>
#include <memory>

namespace zethropol::airradar {

class Dump1090Provider;

class FailoverFlightProvider : public IFlightProvider {
    Q_OBJECT

public:
    static constexpr int kDefaultPrimaryCooldownSec = 120;

    explicit FailoverFlightProvider(std::unique_ptr<IFlightProvider> primary = nullptr,
                                    std::unique_ptr<IFlightProvider> secondary = nullptr,
                                    std::unique_ptr<IFlightProvider> localProvider = nullptr,
                                    QObject *parent = nullptr);
    ~FailoverFlightProvider() override;

    QString providerId() const override;
    QString displayName() const override;

    QString mode() const { return m_mode; }
    void setMode(const QString &mode);

    QString activeProviderId() const { return m_activeProviderId; }
    QString activeProviderName() const { return m_activeProviderName; }
    bool failoverActive() const { return m_failoverActive; }

    void setLocalReceiverUrl(const QString &url);

    void fetchPoint(double latitude, double longitude, int radiusNm) override;
    void cancel() override;

    /// Deterministic test hooks
    void setTestClockUtc(const QDateTime &nowUtc) { m_testClockUtc = nowUtc; }
    bool isPrimaryInCooldown() const;

private:
    QDateTime currentUtc() const;
    IFlightProvider *providerForMode(const QString &mode) const;
    void onSubProviderCompleted(IFlightProvider *source, const ProviderFetchResult &result);

    std::unique_ptr<IFlightProvider> m_primary;
    std::unique_ptr<IFlightProvider> m_secondary;
    std::unique_ptr<IFlightProvider> m_local;
    Dump1090Provider *m_dump1090Raw = nullptr;

    QString m_mode = QStringLiteral("auto");
    QString m_activeProviderId;
    QString m_activeProviderName;
    bool m_failoverActive = false;

    bool m_inFlight = false;
    bool m_attemptedFallbackThisCycle = false;
    IFlightProvider *m_currentRequestTarget = nullptr;
    double m_lastLat = 0.0;
    double m_lastLon = 0.0;
    int m_lastRadiusNm = 100;

    QDateTime m_primaryCooldownUntilUtc;
    QDateTime m_testClockUtc;
};

} // namespace zethropol::airradar

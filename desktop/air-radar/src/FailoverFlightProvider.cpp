#include "FailoverFlightProvider.h"
#include "AdsbLolProvider.h"
#include "Dump1090Provider.h"
#include "OpenSkyProvider.h"

#include <algorithm>

namespace zethropol::airradar {

FailoverFlightProvider::FailoverFlightProvider(std::unique_ptr<IFlightProvider> primary,
                                               std::unique_ptr<IFlightProvider> secondary,
                                               std::unique_ptr<IFlightProvider> localProvider,
                                               QObject *parent)
    : IFlightProvider(parent)
    , m_primary(primary ? std::move(primary) : std::make_unique<AdsbLolProvider>())
    , m_secondary(secondary ? std::move(secondary) : std::make_unique<OpenSkyProvider>())
    , m_local(localProvider ? std::move(localProvider) : std::make_unique<Dump1090Provider>())
{
    m_dump1090Raw = qobject_cast<Dump1090Provider *>(m_local.get());
    m_activeProviderId = m_primary ? m_primary->providerId() : QStringLiteral("adsb-lol");
    m_activeProviderName = m_primary ? m_primary->displayName() : QStringLiteral("ADSB.lol");

    auto wire = [this](IFlightProvider *p) {
        if (!p) {
            return;
        }
        connect(p, &IFlightProvider::fetchCompleted, this,
                [this, p](const ProviderFetchResult &res) { onSubProviderCompleted(p, res); });
    };
    wire(m_primary.get());
    wire(m_secondary.get());
    wire(m_local.get());
}

FailoverFlightProvider::~FailoverFlightProvider()
{
    cancel();
}

QDateTime FailoverFlightProvider::currentUtc() const
{
    return m_testClockUtc.isValid() ? m_testClockUtc.toUTC() : QDateTime::currentDateTimeUtc();
}

bool FailoverFlightProvider::isPrimaryInCooldown() const
{
    return m_primaryCooldownUntilUtc.isValid() && currentUtc() < m_primaryCooldownUntilUtc;
}

QString FailoverFlightProvider::providerId() const
{
    return m_activeProviderId;
}

QString FailoverFlightProvider::displayName() const
{
    return m_activeProviderName;
}

IFlightProvider *FailoverFlightProvider::providerForMode(const QString &mode) const
{
    if (mode == QLatin1String("adsb-lol")) {
        return m_primary.get();
    }
    if (mode == QLatin1String("opensky")) {
        return m_secondary.get();
    }
    if (mode == QLatin1String("dump1090-local")) {
        return m_local.get();
    }
    // "auto" mode: prefer primary unless in cooldown
    if (isPrimaryInCooldown() && m_secondary) {
        return m_secondary.get();
    }
    return m_primary.get();
}

void FailoverFlightProvider::setMode(const QString &mode)
{
    QString normalized = mode.trimmed().toLower();
    if (normalized != QLatin1String("auto")
        && normalized != QLatin1String("adsb-lol")
        && normalized != QLatin1String("opensky")
        && normalized != QLatin1String("dump1090-local")) {
        normalized = QStringLiteral("auto");
    }
    if (m_mode == normalized) {
        return;
    }
    cancel();
    m_mode = normalized;
    if (m_mode != QLatin1String("auto")) {
        m_failoverActive = false;
        m_primaryCooldownUntilUtc = QDateTime();
    }
    if (IFlightProvider *target = providerForMode(m_mode)) {
        m_activeProviderId = target->providerId();
        m_activeProviderName = target->displayName();
    }
}

void FailoverFlightProvider::setLocalReceiverUrl(const QString &url)
{
    if (m_dump1090Raw) {
        m_dump1090Raw->setEndpointUrl(url);
    }
}

void FailoverFlightProvider::fetchPoint(double latitude, double longitude, int radiusNm)
{
    cancel();

    m_lastLat = latitude;
    m_lastLon = longitude;
    m_lastRadiusNm = radiusNm;
    m_inFlight = true;
    m_attemptedFallbackThisCycle = false;

    IFlightProvider *target = providerForMode(m_mode);
    if (!target) {
        m_inFlight = false;
        ProviderFetchResult res;
        res.ok = false;
        res.fetchedAtUtc = currentUtc();
        res.errorMessage = QStringLiteral("Aktif uçuş veri sağlayıcısı bulunamadı.");
        emit fetchCompleted(res);
        return;
    }

    m_currentRequestTarget = target;
    m_activeProviderId = target->providerId();
    m_activeProviderName = target->displayName();
    target->fetchPoint(latitude, longitude, radiusNm);
}

void FailoverFlightProvider::cancel()
{
    m_inFlight = false;
    m_attemptedFallbackThisCycle = false;
    m_currentRequestTarget = nullptr;
    if (m_primary) {
        m_primary->cancel();
    }
    if (m_secondary) {
        m_secondary->cancel();
    }
    if (m_local) {
        m_local->cancel();
    }
}

void FailoverFlightProvider::onSubProviderCompleted(IFlightProvider *source, const ProviderFetchResult &result)
{
    if (!m_inFlight || source != m_currentRequestTarget) {
        return;
    }

    ProviderFetchResult enriched = result;
    if (enriched.providerId.isEmpty() && source) {
        enriched.providerId = source->providerId();
    }
    if (enriched.providerDisplayName.isEmpty() && source) {
        enriched.providerDisplayName = source->displayName();
    }

    if (enriched.ok) {
        m_inFlight = false;
        m_currentRequestTarget = nullptr;
        m_activeProviderId = enriched.providerId;
        m_activeProviderName = enriched.providerDisplayName;

        if (m_mode == QLatin1String("auto") && source == m_primary.get()) {
            m_primaryCooldownUntilUtc = QDateTime();
            m_failoverActive = false;
            enriched.failoverUsed = false;
        } else if (m_mode == QLatin1String("auto") && source == m_secondary.get()) {
            m_failoverActive = true;
            enriched.failoverUsed = true;
        } else {
            m_failoverActive = false;
            enriched.failoverUsed = false;
        }

        emit fetchCompleted(enriched);
        return;
    }

    // Automatic failover: if in "auto" mode and primary failed, immediately fall back to secondary
    if (m_mode == QLatin1String("auto")
        && source == m_primary.get()
        && m_secondary
        && !m_attemptedFallbackThisCycle) {
        const int cooldownSec = enriched.rateLimited
            ? std::max(kDefaultPrimaryCooldownSec, enriched.retryAfterSec)
            : kDefaultPrimaryCooldownSec;
        m_primaryCooldownUntilUtc = currentUtc().addSecs(cooldownSec);
        m_attemptedFallbackThisCycle = true;
        m_currentRequestTarget = m_secondary.get();
        m_activeProviderId = m_secondary->providerId();
        m_activeProviderName = m_secondary->displayName();
        m_secondary->fetchPoint(m_lastLat, m_lastLon, m_lastRadiusNm);
        return;
    }

    // No more fallbacks available this cycle
    m_inFlight = false;
    m_currentRequestTarget = nullptr;
    emit fetchCompleted(enriched);
}

} // namespace zethropol::airradar

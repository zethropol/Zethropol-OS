#include "BackupManager.h"
#include "MarketEngine.h"
#include "NewsAndCalendarEngine.h"
#include "Providers.h"

#include <QHash>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QThread>
#include <QUrl>

namespace Zethropol::LiveMarket {

MarketEngine::MarketEngine(ProviderManager *providers, MarketStore *store, ISecretStore *secrets, QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent), m_providers(providers), m_store(store), m_secrets(secrets), m_nam(nam)
{
    // Stage 8.21: Fair Round-Robin queue covering all 19 non-FX/non-Finnhub catalog instruments (EUR/USD via Frankfurter, AAPL/JPM via Finnhub)
    m_twelveDataQueue = {
        QStringLiteral("XAU/USD"), QStringLiteral("XAG/USD"),
        QStringLiteral("THYAO:BIST"), QStringLiteral("GARAN:BIST"),
        QStringLiteral("SAP:XETR"), QStringLiteral("7203:TSE"),
        QStringLiteral("SPX"), QStringLiteral("IXIC"), QStringLiteral("DJI"),
        QStringLiteral("GDAXI"), QStringLiteral("FTSE"), QStringLiteral("N225"), QStringLiteral("XU100:BIST"),
        QStringLiteral("WTI"), QStringLiteral("BRENT"), QStringLiteral("NG"),
        QStringLiteral("ZW"), QStringLiteral("ZC"), QStringLiteral("ZS"), QStringLiteral("KC"), QStringLiteral("SB"),
    };
    // Stage 8.25: Pre-seed all Twelve Data queue symbols in diagnostics so none can ever be missing from UI/JSON report.
    for (const QString &rawSym : m_twelveDataQueue) {
        const QString normSym = rawSym.contains(QLatin1Char(':')) ? rawSym.left(rawSym.indexOf(QLatin1Char(':'))) : rawSym;
        SymbolDiagnostic d;
        d.symbol = normSym;
        d.providerId = QStringLiteral("twelvedata");
        d.inQueue = true;
        d.requestSent = false;
        d.apiError = QStringLiteral("KUYRUKTA");
        m_symbolDiagnostics.insert(normSym, d);
    }
    m_timer.setInterval(15000);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        // Stage 8.20: Never drive Twelve Data on the 15s global loop; it uses its own dedicated m_twelveDataTimer.
        if (m_activeProviderId != QStringLiteral("twelvedata"))
            refreshNow(m_activeProviderId);
    });
    m_twelveDataTimer.setInterval(60000);
    connect(&m_twelveDataTimer, &QTimer::timeout, this, [this]() {
        if (m_providers) {
            const QString prevActive = m_activeProviderId;
            if (m_providers->providerById(QStringLiteral("yahoo")))
                refreshNow(QStringLiteral("yahoo"));
            if (auto *td = m_providers->providerById(QStringLiteral("twelvedata")); td && td->isConfigured())
                refreshNow(QStringLiteral("twelvedata"));
            m_activeProviderId = prevActive;
        }
    });
    if (m_providers) {
        if (auto *td = qobject_cast<TwelveDataProvider *>(m_providers->providerById(QStringLiteral("twelvedata")))) {
            connect(td, &TwelveDataProvider::creditHeadersReceived, this, [this](int used, int left) {
                reconcileProviderCreditHeaders(QStringLiteral("twelvedata"), used, left);
            });
        }
    }
    m_maintenanceTimer.setInterval(60000);
    connect(&m_maintenanceTimer, &QTimer::timeout, this, [this]() {
        checkScheduledMaintenance();
    });
    // News refresh every 10 minutes (independent of 15s market timer)
    m_newsTimer.setInterval(600000);
    connect(&m_newsTimer, &QTimer::timeout, this, [this]() {
        refreshLiveNews();
    });
    // ECB SDMX economic indicator refresh every 24 hours (strictly >= 3600s, never 15s)
    m_calendarTimer.setInterval(1800000); // 30 minutes, independent of 15s price loop
    connect(&m_calendarTimer, &QTimer::timeout, this, [this]() {
        refreshLiveCalendar();
    });

    m_economicTimer.setInterval(86400000);
    connect(&m_economicTimer, &QTimer::timeout, this, [this]() {
        refreshEcbIndicator();
        refreshWorldBankIndicators();
        refreshFredIndicators();
        refreshTcmbEvdsIndicators();
        refreshEiaEnergyStatistics();
    });
    connect(&m_alertEngine, &AlertEngine::alertTriggered, this, [this](int alertId, const QString &symbol, const QString &msg) {
        if (m_store && m_store->isOpen())
            m_store->updateAlertLastTriggered(alertId, QDateTime::currentDateTimeUtc());
        AlertEngine::dispatchDesktopNotification(QStringLiteral("Zethropol Piyasa Alarmı: ") + symbol, msg);
        emit alertsChanged();
    });
}

void MarketEngine::setRefreshIntervalSeconds(int seconds)
{
    m_timer.setInterval(qBound(5, seconds, 3600) * 1000);
}

int MarketEngine::refreshIntervalSeconds() const
{
    return m_timer.interval() / 1000;
}

void MarketEngine::start()
{
    if (m_store && m_store->isOpen()) {
        for (const auto &caps : m_providers->allCapabilities()) {
            m_store->upsertProvider(caps);
            m_quotaStates.insert(caps.providerId, m_store->loadProviderQuotaState(caps.providerId));
        }
        const auto saved = m_store->loadLatestQuotes();
        QVector<Quote> realOnly;
        for (const auto &q : saved) {
            if (!q.isDemo && q.providerId.compare(QStringLiteral("demo"), Qt::CaseInsensitive) != 0)
                realOnly.push_back(q);
        }
        if (!realOnly.isEmpty()) {
            m_quotes = realOnly;
            emit quotesUpdated();
        }
    }
    refreshNow(m_activeProviderId);
    // Stage 8.11: Also refresh Frankfurter (keyless FX) and any BYOK providers already configured in KWallet
    if (m_nam && m_providers) {
        if (m_activeProviderId != QStringLiteral("frankfurter") && m_providers->providerById(QStringLiteral("frankfurter")))
            refreshNow(QStringLiteral("frankfurter"));
        if (m_providers->providerById(QStringLiteral("yahoo")))
            refreshNow(QStringLiteral("yahoo"));
        if (auto *td = m_providers->providerById(QStringLiteral("twelvedata")); td && td->isConfigured()) {
            // Stage 8.19: Do not spend 1 credit on /api_usage at startup; /api_usage is synced only on HTTP 429.
            refreshNow(QStringLiteral("twelvedata"));
        }
        if (auto *fh = m_providers->providerById(QStringLiteral("finnhub")); fh && fh->isConfigured())
            refreshNow(QStringLiteral("finnhub"));
        m_activeProviderId = QStringLiteral("bitstamp");
    }
    fetchCandlesFor(m_activeSymbol, m_activeProviderId);
    m_timer.start();
    m_twelveDataTimer.setInterval(computeTwelveDataRefreshIntervalMs());
    m_twelveDataTimer.start();
    m_maintenanceTimer.start();
    if (m_nam) {
        refreshLiveNews();
        refreshLiveCalendar();
        refreshEcbIndicator();
        refreshWorldBankIndicators();
        refreshFredIndicators();
        refreshTcmbEvdsIndicators();
        refreshEiaEnergyStatistics();
        m_newsTimer.start();
        m_calendarTimer.start();
        m_economicTimer.start();
    }
}

void MarketEngine::stop()
{
    m_timer.stop();
    m_twelveDataTimer.stop();
    m_maintenanceTimer.stop();
    m_newsTimer.stop();
    m_calendarTimer.stop();
    m_economicTimer.stop();
}

void MarketEngine::refreshNow(const QString &providerId)
{
    if (!m_providers)
        return;
    IMarketProvider *provider = m_providers->providerById(providerId);
    if (!provider) {
        m_lastError = QStringLiteral("Sağlayıcı bulunamadı: ") + providerId;
        emit errorOccurred(m_lastError);
        emit statusChanged();
        return;
    }
    m_activeProviderId = providerId;
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    if (isProviderInQuotaCooldown(providerId, nowUtc)) {
        m_lastError = QStringLiteral("%1 kota bekleme süresinde (HTTP 429).").arg(provider->capabilities().displayName);
        if (providerId == QStringLiteral("twelvedata")) {
            for (const QString &rawSym : m_twelveDataQueue) {
                const QString normSym = rawSym.contains(QLatin1Char(':')) ? rawSym.left(rawSym.indexOf(QLatin1Char(':'))) : rawSym;
                auto &d = m_symbolDiagnostics[normSym];
                if (d.parsedPrice <= 0.0)
                    d.apiError = QStringLiteral("KOTA NEDENİYLE BEKLETİLİYOR");
            }
        }
        emit statusChanged();
        // Trigger fallback (e.g. Twelve Data quota -> Finnhub for supported US equities AAPL/JPM) without spamming primary
        const QStringList fallbacks = m_providers->fallbackChainFor(providerId);
        if (!fallbacks.isEmpty() && !isProviderInQuotaCooldown(fallbacks.first(), nowUtc)) {
            const QString fbId = fallbacks.first();
            if (auto *fb = m_providers->providerById(fbId)) {
                const QStringList fbSyms = (fbId == QStringLiteral("finnhub"))
                    ? QStringList{QStringLiteral("AAPL"), QStringLiteral("JPM")}
                    : QStringList{};
                fb->fetchQuotes(fbSyms, [this, fb](const QVector<Quote> &fbQuotes, const QString &fbErr) {
                    if (fbErr.isEmpty() && !fbQuotes.isEmpty()) {
                        const auto clean = QuoteValidator::sanitizeQuotes(fbQuotes);
                        if (!clean.isEmpty()) {
                            const auto merged = QuoteValidator::mergePreservingLastKnown(m_quotes, clean);
                            if (m_store && m_store->isOpen()) {
                                m_store->upsertQuotes(merged);
                                m_quotes = m_store->loadLatestQuotes();
                            } else {
                                m_quotes = merged;
                            }
                            m_lastUpdatedUtc = QDateTime::currentDateTimeUtc();
                            emit quotesUpdated();
                            emit statusChanged();
                        }
                    }
                });
            }
        }
        return;
    }
    m_providerLastRefreshUtc.insert(providerId, nowUtc);
    QStringList symbols;
    if (providerId == QStringLiteral("binance")) {
        symbols = {QStringLiteral("BTCUSDT"), QStringLiteral("ETHUSDT"), QStringLiteral("SOLUSDT")};
    } else if (providerId == QStringLiteral("bitstamp")) {
        symbols = {QStringLiteral("btcusdt"), QStringLiteral("ethusdt"), QStringLiteral("btcusd"), QStringLiteral("ethusd"), QStringLiteral("btceur"), QStringLiteral("etheur")};
    } else if (providerId == QStringLiteral("cryptocom")) {
        symbols = {QStringLiteral("BTC_USDT"), QStringLiteral("ETH_USDT"), QStringLiteral("SOL_USDT")};
    } else if (providerId == QStringLiteral("kraken")) {
        symbols = {QStringLiteral("XBTUSD"), QStringLiteral("ETHUSD")};
    } else if (providerId == QStringLiteral("twelvedata")) {
        // Stage 8.25: Reserve credits BEFORE advancing cursor so quota-deferred symbols are never lost!
        const int batchCount = qMin(4, m_twelveDataQueue.size());
        if (!tryReserveProviderCredits(providerId, batchCount, nowUtc)) {
            m_lastError = QStringLiteral("Twelve Data dakikalık/günlük kredi bütçesi dolu; istek engellendi.");
            for (int i = 0; i < batchCount; ++i) {
                const QString rawSym = m_twelveDataQueue.at((m_twelveDataCursor + i) % m_twelveDataQueue.size());
                const QString normSym = rawSym.contains(QLatin1Char(':')) ? rawSym.left(rawSym.indexOf(QLatin1Char(':'))) : rawSym;
                auto &d = m_symbolDiagnostics[normSym];
                if (d.parsedPrice <= 0.0)
                    d.apiError = QStringLiteral("KOTA NEDENİYLE BEKLETİLİYOR");
            }
            emit statusChanged();
            return;
        }
        symbols = nextTwelveDataRoundRobinBatch(batchCount);
    } else if (providerId == QStringLiteral("finnhub")) {
        symbols = {QStringLiteral("AAPL"), QStringLiteral("JPM")};
    }

    auto elapsed = std::make_shared<QElapsedTimer>();
    elapsed->start();

    auto normDiagSym = [](const QString &raw) -> QString {
        QString s = raw.contains(QLatin1Char(':')) ? raw.left(raw.indexOf(QLatin1Char(':'))) : raw;
        const QString lo = s.toLower();
        if (lo == QStringLiteral("btcusdt")) return QStringLiteral("BTCUSDT");
        if (lo == QStringLiteral("ethusdt")) return QStringLiteral("ETHUSDT");
        if (lo == QStringLiteral("btcusd")) return QStringLiteral("BTC/USD");
        if (lo == QStringLiteral("ethusd")) return QStringLiteral("ETH/USD");
        if (lo == QStringLiteral("btceur")) return QStringLiteral("BTC/EUR");
        if (lo == QStringLiteral("etheur")) return QStringLiteral("ETH/EUR");
        if (lo == QStringLiteral("btc_usdt")) return QStringLiteral("BTCUSDT");
        if (lo == QStringLiteral("eth_usdt")) return QStringLiteral("ETHUSDT");
        if (lo == QStringLiteral("sol_usdt")) return QStringLiteral("SOLUSDT");
        return s;
    };
    for (const QString &rawSym : symbols) {
        const QString normSym = normDiagSym(rawSym);
        SymbolDiagnostic d = m_symbolDiagnostics.value(normSym);
        d.symbol = normSym;
        d.providerId = providerId;
        d.inQueue = (providerId == QStringLiteral("twelvedata"));
        d.requestSent = true;
        d.apiError = QStringLiteral("İSTEK GÖNDERİLDİ");
        d.updatedUtc = nowUtc;
        m_symbolDiagnostics.insert(normSym, d);
    }

    provider->fetchQuotes(symbols, [this, provider, providerId, symbols, elapsed](const QVector<Quote> &quotes, const QString &error) {
        m_lastLatencyMs = static_cast<int>(elapsed->elapsed());
        if (!error.isEmpty()) {
            m_lastError = error;
            for (const QString &rawSym : symbols) {
                const QString normSym = rawSym.contains(QLatin1Char(':')) ? rawSym.left(rawSym.indexOf(QLatin1Char(':'))) : rawSym;
                auto &d = m_symbolDiagnostics[normSym];
                d.apiError = error;
                d.updatedUtc = QDateTime::currentDateTimeUtc();
            }
            if (error.contains(QStringLiteral("429"))
                || error.contains(QStringLiteral("rate-limit"), Qt::CaseInsensitive)
                || error.contains(QStringLiteral("kota"), Qt::CaseInsensitive)
                || error.contains(QStringLiteral("quota"), Qt::CaseInsensitive)
                || error.contains(QStringLiteral("credits"), Qt::CaseInsensitive)) {
                const bool isDaily = error.contains(QStringLiteral("daily"), Qt::CaseInsensitive)
                    || error.contains(QStringLiteral("day"), Qt::CaseInsensitive)
                    || error.contains(QStringLiteral("800"));
                markProviderQuotaCooldown(providerId, 60, QDateTime::currentDateTimeUtc(), isDaily);
                if (providerId == QStringLiteral("twelvedata"))
                    syncTwelveDataQuota();
            }
            emit errorOccurred(error);
            emit statusChanged();
            // Multi-hop priority-ordered fallback chain (1st -> 2nd -> 3rd; never overwrites valid live data with broken/DEMO data)
            QStringList fallbacks = m_providers->fallbackChainFor(providerId);
            if (!m_fallbackProviderId.isEmpty() && m_fallbackProviderId != providerId && !fallbacks.contains(m_fallbackProviderId))
                fallbacks.append(m_fallbackProviderId);
            auto tryFallback = std::make_shared<std::function<void(int)>>();
            *tryFallback = [this, fallbacks, tryFallback](int idx) {
                if (idx >= fallbacks.size())
                    return;
                const QString fbId = fallbacks.at(idx);
                auto *fb = m_providers->providerById(fbId);
                if (!fb) {
                    (*tryFallback)(idx + 1);
                    return;
                }
                const QStringList fbSyms = (fbId == QStringLiteral("finnhub"))
                    ? QStringList{QStringLiteral("AAPL"), QStringLiteral("JPM")}
                    : QStringList{};
                fb->fetchQuotes(fbSyms, [this, fb, fbId, idx, tryFallback](const QVector<Quote> &fbQuotes, const QString &fbErr) {
                    if (fbErr.isEmpty() && !fbQuotes.isEmpty()) {
                        const int staleSec = qMax(60, fb->capabilities().recommendedRefreshSeconds * 4);
                        const auto clean = QuoteValidator::sanitizeQuotes(fbQuotes, QDateTime::currentDateTimeUtc(), staleSec);
                        if (!clean.isEmpty()) {
                            const auto merged = QuoteValidator::mergePreservingLastKnown(m_quotes, clean);
                            if (m_store && m_store->isOpen()) {
                                m_store->upsertQuotes(merged);
                                m_quotes = m_store->loadLatestQuotes();
                            } else {
                                m_quotes = merged;
                            }
                            m_lastUpdatedUtc = QDateTime::currentDateTimeUtc();
                            m_isDemoMode = !m_quotes.isEmpty() && m_quotes.first().isDemo;
                            emit quotesUpdated();
                            emit statusChanged();
                            evaluateAlerts();
                            return;
                        }
                    }
                    (*tryFallback)(idx + 1);
                });
            };
            if (!fallbacks.isEmpty())
                (*tryFallback)(0);
            return;
        }
        m_lastError.clear();
        const int staleSec = qMax(60, provider->capabilities().recommendedRefreshSeconds * 4);
        const auto cleanQuotes = QuoteValidator::sanitizeQuotes(quotes, QDateTime::currentDateTimeUtc(), staleSec);
        if (!cleanQuotes.isEmpty()) {
            const auto merged = QuoteValidator::mergePreservingLastKnown(m_quotes, cleanQuotes);
            bool savedOk = false;
            if (m_store && m_store->isOpen()) {
                savedOk = m_store->upsertQuotes(merged);
                m_quotes = m_store->loadLatestQuotes();
                bool anyFav = false;
                for (const auto &q : m_quotes) {
                    if (q.isFavorite) { anyFav = true; break; }
                }
                if (!anyFav) {
                    for (const auto &src : cleanQuotes) {
                        if (src.isFavorite)
                            m_store->setFavorite(src.symbol, true);
                    }
                    m_quotes = m_store->loadLatestQuotes();
                }
            } else {
                m_quotes = merged;
            }
            for (const auto &q : cleanQuotes) {
                auto &d = m_symbolDiagnostics[q.symbol];
                d.symbol = q.symbol;
                d.providerId = q.providerId;
                d.requestSent = true;
                d.httpStatus = 200;
                d.apiError.clear();
                d.parsedPrice = q.price;
                d.savedToSqlite = savedOk;
                d.updatedUtc = QDateTime::currentDateTimeUtc();
            }
        }
        m_lastUpdatedUtc = QDateTime::currentDateTimeUtc();
        m_isDemoMode = !m_quotes.isEmpty() && m_quotes.first().isDemo;
        emit quotesUpdated();
        emit statusChanged();
        emit portfoliosChanged();
        evaluateAlerts();
    });
}

void MarketEngine::fetchCandlesFor(const QString &symbol, const QString &providerId, const QString &interval)
{
    if (!m_providers)
        return;
    // Smart per-symbol OHLC routing (preserving explicit "demo" fixture for unit tests)
    QString targetProviderId = providerId;
    if (providerId != QStringLiteral("demo")) {
        const QString up = symbol.trimmed().toUpper();
        if (up.startsWith(QStringLiteral("SOL")) && m_providers->providerById(QStringLiteral("cryptocom")))
            targetProviderId = QStringLiteral("cryptocom");
        else if ((up.startsWith(QStringLiteral("BTC")) || up.startsWith(QStringLiteral("ETH")))
                 && m_providers->providerById(QStringLiteral("bitstamp")))
            targetProviderId = QStringLiteral("bitstamp");
        else if (m_providers->providerById(QStringLiteral("yahoo")))
            targetProviderId = QStringLiteral("yahoo");
    }
    IMarketProvider *provider = m_providers->providerById(targetProviderId);
    if (!provider)
        return;
    if (targetProviderId == QStringLiteral("twelvedata") && !tryReserveProviderCredits(targetProviderId, 1)) {
        m_lastError = QStringLiteral("Twelve Data OHLC isteği kredi bütçesi nedeniyle ertelendi.");
        emit statusChanged();
        return;
    }
    m_activeSymbol = symbol;
    emit statusChanged();
    provider->fetchCandles(symbol, interval, 60, [this, symbol, interval](const QVector<Candle> &candles, const QString &error) {
        if (!error.isEmpty()) {
            // Offline/error fallback: load previously archived candles from SQLite without fabricating data.
            if (m_store && m_store->isOpen()) {
                const auto archived = m_store->loadCandles(symbol, interval, 120);
                if (!archived.isEmpty()) {
                    m_candles = archived;
                    emit candlesUpdated();
                }
            }
            emit errorOccurred(error);
            emit statusChanged();
            return;
        }
        m_candles = candles;
        if (m_store && m_store->isOpen() && !candles.isEmpty())
            m_store->upsertCandles(symbol, interval, candles);
        emit candlesUpdated();
        emit statusChanged();
    });
}

void MarketEngine::testProviderConnection(const QString &providerId, std::function<void(bool ok, const QString &message)> callback)
{
    if (!m_providers) {
        callback(false, QStringLiteral("ProviderManager mevcut değil."));
        return;
    }
    IMarketProvider *p = m_providers->providerById(providerId);
    if (!p) {
        callback(false, QStringLiteral("Sağlayıcı bulunamadı: ") + providerId);
        return;
    }
    if (!p->isConfigured()) {
        callback(false, QStringLiteral("%1 yapılandırılmamış (API anahtarı eksik veya KWallet kapalı).").arg(p->capabilities().displayName));
        return;
    }
    QStringList syms;
    if (providerId == QStringLiteral("binance")) syms = {QStringLiteral("BTCUSDT")};
    else if (providerId == QStringLiteral("bitstamp")) syms = {QStringLiteral("btcusdt")};
    else if (providerId == QStringLiteral("cryptocom")) syms = {QStringLiteral("SOL_USDT")};
    else if (providerId == QStringLiteral("twelvedata")) {
        if (!tryReserveProviderCredits(QStringLiteral("twelvedata"), 1)) {
            callback(false, QStringLiteral("Twelve Data dakikalık/günlük kredi bütçesi dolu."));
            return;
        }
        syms = {QStringLiteral("EUR/USD")};
    } else if (providerId == QStringLiteral("finnhub")) syms = {QStringLiteral("AAPL")};

    p->fetchQuotes(syms, [p, callback = std::move(callback)](const QVector<Quote> &quotes, const QString &err) {
        if (!err.isEmpty()) {
            callback(false, err);
        } else if (quotes.isEmpty()) {
            callback(false, QStringLiteral("Boş yanıt alındı."));
        } else {
            callback(true, QStringLiteral("%1 bağlantısı doğrulandı (%2 kayıt).").arg(p->capabilities().displayName).arg(quotes.size()));
        }
    });
}

bool MarketEngine::toggleFavorite(const QString &symbol)
{
    bool nextState = false;
    for (auto &q : m_quotes) {
        if (q.symbol == symbol) {
            nextState = !q.isFavorite;
            q.isFavorite = nextState;
            break;
        }
    }
    if (m_store && m_store->isOpen())
        m_store->setFavorite(symbol, nextState);
    emit quotesUpdated();
    return nextState;
}

QString MarketEngine::secretKeyForProvider(const QString &providerId)
{
    if (providerId == QStringLiteral("twelvedata")) return QStringLiteral("twelvedata_api_key");
    if (providerId == QStringLiteral("finnhub")) return QStringLiteral("finnhub_api_key");
    if (providerId == QStringLiteral("fred")) return QStringLiteral("fred_api_key");
    if (providerId == QStringLiteral("tcmb_evds")) return QStringLiteral("tcmb_evds_api_key");
    if (providerId == QStringLiteral("eia")) return QStringLiteral("eia_api_key");
    return {};
}

bool MarketEngine::isSecretStoreAvailable() const
{
    return m_secrets && m_secrets->isAvailable();
}

bool MarketEngine::hasProviderApiKey(const QString &providerId) const
{
    const QString key = secretKeyForProvider(providerId);
    if (key.isEmpty() || !m_secrets || !m_secrets->isAvailable())
        return false;
    return !m_secrets->readSecret(key).trimmed().isEmpty();
}

bool MarketEngine::saveProviderApiKey(const QString &providerId, const QString &apiKey, QString *errorOut)
{
    const QString key = secretKeyForProvider(providerId);
    if (key.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Desteklenmeyen BYOK sağlayıcı.");
        return false;
    }
    if (!m_secrets || !m_secrets->isAvailable()) {
        if (errorOut) *errorOut = QStringLiteral("KDE Wallet kullanılamıyor; API anahtarı düz metin olarak saklanmaz.");
        return false;
    }
    const bool ok = m_secrets->storeSecret(key, apiKey.trimmed(), errorOut);
    if (ok) emit statusChanged();
    return ok;
}

bool MarketEngine::removeProviderApiKey(const QString &providerId, QString *errorOut)
{
    const QString key = secretKeyForProvider(providerId);
    if (key.isEmpty() || !m_secrets) return false;
    const bool ok = m_secrets->removeSecret(key, errorOut);
    if (ok) emit statusChanged();
    return ok;
}

QVector<AlertRule> MarketEngine::alerts() const
{
    return (m_store && m_store->isOpen()) ? m_store->loadAlerts() : QVector<AlertRule>{};
}

int MarketEngine::addAlert(const QString &symbol, const QString &condition, double threshold, int cooldownSec)
{
    if (!m_store || !m_store->isOpen()) return -1;
    AlertRule r;
    r.symbol = symbol.trimmed().toUpper();
    r.condition = condition.trimmed().toLower();
    r.threshold = threshold;
    r.enabled = true;
    r.cooldownSec = qMax(10, cooldownSec);
    const int id = m_store->addAlert(r);
    if (id > 0) emit alertsChanged();
    return id;
}

bool MarketEngine::removeAlert(int alertId)
{
    if (!m_store || !m_store->isOpen()) return false;
    const bool ok = m_store->removeAlert(alertId);
    if (ok) emit alertsChanged();
    return ok;
}

void MarketEngine::evaluateAlerts()
{
    if (!m_store || !m_store->isOpen()) return;
    QVector<AlertRule> rules = m_store->loadAlerts();
    if (rules.isEmpty()) return;
    m_alertEngine.evaluate(m_quotes, rules);
}

QVector<Portfolio> MarketEngine::portfolios() const
{
    return (m_store && m_store->isOpen()) ? m_store->loadPortfolios() : QVector<Portfolio>{};
}

int MarketEngine::createPortfolio(const QString &name, const QString &baseCurrency)
{
    if (!m_store || !m_store->isOpen()) return -1;
    const int id = m_store->createPortfolio(name, baseCurrency);
    if (id > 0) emit portfoliosChanged();
    return id;
}

bool MarketEngine::removePortfolio(int portfolioId)
{
    if (!m_store || !m_store->isOpen()) return false;
    const bool ok = m_store->removePortfolio(portfolioId);
    if (ok) emit portfoliosChanged();
    return ok;
}

int MarketEngine::addPortfolioAsset(int portfolioId, const QString &symbol, double quantity, double avgCost)
{
    if (!m_store || !m_store->isOpen()) return -1;
    const int id = m_store->addPortfolioAsset(portfolioId, symbol, quantity, avgCost);
    if (id > 0) emit portfoliosChanged();
    return id;
}

QVector<PortfolioAsset> MarketEngine::portfolioAssets(int portfolioId) const
{
    return (m_store && m_store->isOpen()) ? m_store->loadPortfolioAssets(portfolioId) : QVector<PortfolioAsset>{};
}

bool MarketEngine::removePortfolioAsset(int assetId)
{
    if (!m_store || !m_store->isOpen()) return false;
    const bool ok = m_store->removePortfolioAsset(assetId);
    if (ok) emit portfoliosChanged();
    return ok;
}

double MarketEngine::computePortfolioValue(int portfolioId) const
{
    QHash<QString, double> prices;
    for (const auto &q : m_quotes) {
        if (!q.isDemo && std::isfinite(q.price) && q.price > 0.0)
            prices.insert(q.symbol, q.price);
    }
    double total = 0.0;
    for (const auto &a : portfolioAssets(portfolioId)) {
        if (prices.contains(a.symbol))
            total += a.quantity * prices.value(a.symbol);
    }
    return total;
}

QVariantList MarketEngine::computePortfolioBreakdown(int portfolioId) const
{
    QHash<QString, Quote> liveQuotes;
    for (const auto &q : m_quotes) {
        if (!q.isDemo && std::isfinite(q.price) && q.price > 0.0)
            liveQuotes.insert(q.symbol, q);
    }
    const auto assets = portfolioAssets(portfolioId);
    const double total = computePortfolioValue(portfolioId);
    QVariantList out;
    for (const auto &a : assets) {
        const bool hasPrice = liveQuotes.contains(a.symbol);
        const double px = hasPrice ? liveQuotes.value(a.symbol).price : 0.0;
        const bool isStale = hasPrice && liveQuotes.value(a.symbol).freshness == DataFreshness::Stale;
        const double val = hasPrice ? (a.quantity * px) : 0.0;
        const double pct = (hasPrice && total > 1e-9) ? (val / total) * 100.0 : 0.0;
        out.append(QVariantMap{
            {QStringLiteral("id"), a.id},
            {QStringLiteral("symbol"), a.symbol},
            {QStringLiteral("quantity"), a.quantity},
            {QStringLiteral("avgCost"), a.avgCost},
            {QStringLiteral("price"), px},
            {QStringLiteral("hasLivePrice"), hasPrice},
            {QStringLiteral("isStale"), isStale},
            {QStringLiteral("value"), val},
            {QStringLiteral("allocationPercent"), pct},
        });
    }
    return out;
}

QVariantMap MarketEngine::assetDetail(const QString &symbol) const
{
    for (const auto &q : m_quotes) {
        if (q.symbol == symbol) {
            return {
                {QStringLiteral("symbol"), q.symbol},
                {QStringLiteral("name"), q.name},
                {QStringLiteral("category"), q.category},
                {QStringLiteral("currency"), q.currency},
                {QStringLiteral("price"), q.price},
                {QStringLiteral("dailyChange"), q.dailyChange},
                {QStringLiteral("changePercent"), q.changePercent24h},
                {QStringLiteral("high24h"), q.high24h},
                {QStringLiteral("low24h"), q.low24h},
                {QStringLiteral("volume24h"), q.volume24h},
                {QStringLiteral("providerId"), q.providerId},
                {QStringLiteral("timestamp"), q.timestampUtc.isValid() ? q.timestampUtc.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QStringLiteral("-")},
                {QStringLiteral("freshness"), freshnessToString(q.freshness)},
                {QStringLiteral("dataKind"), q.dataKind},
                {QStringLiteral("delayNote"), q.delayNote},
                {QStringLiteral("licenseNote"), q.licenseNote},
                {QStringLiteral("isDemo"), q.isDemo},
                {QStringLiteral("isFavorite"), q.isFavorite},
            };
        }
    }
    return {};
}

bool MarketEngine::saveDashboardLayout(const QString &layoutId, const QString &configJson)
{
    if (!m_store || !m_store->isOpen()) return false;
    return m_store->saveDashboardLayout(layoutId, layoutId, configJson);
}

QString MarketEngine::loadDashboardLayout(const QString &layoutId) const
{
    return (m_store && m_store->isOpen()) ? m_store->loadDashboardLayoutJson(layoutId) : QString();
}

QVector<ProviderCapabilities> MarketEngine::providerCapabilities() const
{
    return m_providers ? m_providers->allCapabilities() : QVector<ProviderCapabilities>{};
}

QString MarketEngine::providerStatusLabel() const
{
    IMarketProvider *p = m_providers ? m_providers->providerById(m_activeProviderId) : nullptr;
    const bool configured = p ? p->isConfigured() : false;
    const QString quotaLbl = providerQuotaStatusLabel(m_activeProviderId);
    if (!quotaLbl.isEmpty())
        return quotaLbl;
    return QuoteValidator::classifyProviderStatus(0, m_lastError, configured, !m_quotes.isEmpty());
}

bool MarketEngine::isProviderInQuotaCooldown(const QString &providerId, const QDateTime &nowUtc) const
{
    if (m_quotaStates.contains(providerId)) {
        const auto &st = m_quotaStates.value(providerId);
        if (st.isDailyExhausted(nowUtc) || st.isMinuteExhausted(nowUtc))
            return true;
    }
    const QDateTime until = m_providerCooldownUntilUtc.value(providerId);
    return until.isValid() && nowUtc < until;
}

QString MarketEngine::providerQuotaStatusLabel(const QString &providerId, const QDateTime &nowUtc) const
{
    if (m_quotaStates.contains(providerId)) {
        const QString lbl = m_quotaStates.value(providerId).quotaStatusLabel(nowUtc);
        if (!lbl.isEmpty())
            return lbl;
    }
    const QDateTime until = m_providerCooldownUntilUtc.value(providerId);
    if (until.isValid() && nowUtc < until)
        return QStringLiteral("DAKİKALIK KOTA AŞIMI");
    return {};
}

ProviderQuotaState MarketEngine::providerQuotaState(const QString &providerId) const
{
    if (m_quotaStates.contains(providerId))
        return m_quotaStates.value(providerId);
    if (m_store && m_store->isOpen())
        return m_store->loadProviderQuotaState(providerId);
    ProviderQuotaState st;
    st.providerId = providerId;
    return st;
}

void MarketEngine::markProviderQuotaCooldown(const QString &providerId, int retryAfterSec, const QDateTime &nowUtc, bool isDaily)
{
    ProviderQuotaState st = providerQuotaState(providerId);
    st.providerId = providerId;
    if (isDaily) {
        st.quotaScope = QStringLiteral("daily");
        st.dailyResetUtc = ProviderQuotaState::nextUtcMidnight(nowUtc);
        st.cooldownUntilUtc = st.dailyResetUtc;
        st.dailyUsed = qMax(st.dailyUsed, st.dailyLimit);
    } else {
        st.quotaScope = QStringLiteral("minute");
        st.minuteResetUtc = nowUtc.addSecs(qBound(15, retryAfterSec, 3600));
        st.cooldownUntilUtc = st.minuteResetUtc;
    }
    m_quotaStates.insert(providerId, st);
    m_providerCooldownUntilUtc.insert(providerId, st.cooldownUntilUtc);
    if (m_store && m_store->isOpen())
        m_store->saveProviderQuotaState(st);
}

void MarketEngine::recordProviderCreditsSpent(const QString &providerId, int cost, const QDateTime &nowUtc)
{
    if (cost <= 0) return;
    ProviderQuotaState st = providerQuotaState(providerId);
    st.providerId = providerId;
    if (!st.dailyResetUtc.isValid() || nowUtc >= st.dailyResetUtc) {
        st.dailyUsed = 0;
        st.dailyResetUtc = ProviderQuotaState::nextUtcMidnight(nowUtc);
        if (st.quotaScope == QStringLiteral("daily"))
            st.quotaScope.clear();
    }
    if (!st.minuteResetUtc.isValid() || nowUtc >= st.minuteResetUtc) {
        st.minuteUsed = 0;
        st.minuteResetUtc = nowUtc.addSecs(60);
        if (st.quotaScope == QStringLiteral("minute"))
            st.quotaScope.clear();
    }
    st.minuteUsed += cost;
    st.dailyUsed += cost;
    st.lastSuccessUtc = nowUtc;
    m_quotaStates.insert(providerId, st);
    if (m_store && m_store->isOpen())
        m_store->saveProviderQuotaState(st);
}

bool MarketEngine::tryReserveProviderCredits(const QString &providerId, int cost, const QDateTime &nowUtc)
{
    if (cost <= 0)
        return true;
    ProviderQuotaState st = providerQuotaState(providerId);
    st.providerId = providerId;
    if (!st.dailyResetUtc.isValid() || nowUtc >= st.dailyResetUtc) {
        st.dailyUsed = 0;
        st.dailyResetUtc = ProviderQuotaState::nextUtcMidnight(nowUtc);
        if (st.quotaScope == QStringLiteral("daily"))
            st.quotaScope.clear();
    }
    if (!st.minuteResetUtc.isValid() || nowUtc >= st.minuteResetUtc) {
        st.minuteUsed = 0;
        st.minuteResetUtc = nowUtc.addSecs(60);
        if (st.quotaScope == QStringLiteral("minute"))
            st.quotaScope.clear();
    }
    if (!st.canSpendCredits(cost, nowUtc))
        return false;
    st.minuteUsed += cost;
    st.dailyUsed += cost;
    m_quotaStates.insert(providerId, st);
    if (m_store && m_store->isOpen())
        m_store->saveProviderQuotaState(st);
    return true;
}

void MarketEngine::reconcileProviderCreditHeaders(const QString &providerId, int creditsUsed, int creditsLeft, const QDateTime &nowUtc)
{
    ProviderQuotaState st = providerQuotaState(providerId);
    st.providerId = providerId;
    if (creditsUsed >= 0 && creditsLeft >= 0) {
        st.minuteUsed = creditsUsed;
        st.minuteLimit = qMax(1, creditsUsed + creditsLeft);
    } else if (creditsLeft >= 0 && st.minuteLimit > 0) {
        st.minuteUsed = qMax(0, st.minuteLimit - creditsLeft);
    }
    if (!st.minuteResetUtc.isValid() || nowUtc >= st.minuteResetUtc)
        st.minuteResetUtc = nowUtc.addSecs(60);
    st.lastSuccessUtc = nowUtc;
    m_quotaStates.insert(providerId, st);
    if (m_store && m_store->isOpen())
        m_store->saveProviderQuotaState(st);
    if (providerId == QStringLiteral("twelvedata"))
        m_twelveDataTimer.setInterval(computeTwelveDataRefreshIntervalMs());
}

int MarketEngine::computeTwelveDataRefreshIntervalMs() const
{
    const ProviderQuotaState st = providerQuotaState(QStringLiteral("twelvedata"));
    const int budget = st.effectiveMinuteBudget(); // 6 for Basic 8/min
    // 4-symbol batch: Basic (budget <= 8) -> strictly >= 60s; higher paid plans scale proportionally down to 15s min
    if (budget <= 8)
        return 60000;
    const int batchesPerMin = qMax(1, budget / 4);
    return qBound(15000, 60000 / batchesPerMin, 300000);
}

QStringList MarketEngine::nextTwelveDataRoundRobinBatch(int maxCount)
{
    if (m_twelveDataQueue.isEmpty() || maxCount <= 0)
        return {};
    const int count = qMin(maxCount, m_twelveDataQueue.size());
    QStringList batch;
    batch.reserve(count);
    for (int i = 0; i < count; ++i) {
        batch.append(m_twelveDataQueue.at(m_twelveDataCursor));
        m_twelveDataCursor = (m_twelveDataCursor + 1) % m_twelveDataQueue.size();
    }
    return batch;
}

QVector<SymbolDiagnostic> MarketEngine::symbolDiagnostics() const
{
    QVector<SymbolDiagnostic> out;
    out.reserve(m_symbolDiagnostics.size());
    for (auto it = m_symbolDiagnostics.constBegin(); it != m_symbolDiagnostics.constEnd(); ++it)
        out.push_back(it.value());
    return out;
}

void MarketEngine::applyProviderQuotaState(const ProviderQuotaState &state)
{
    if (state.providerId.trimmed().isEmpty())
        return;
    m_quotaStates.insert(state.providerId, state);
    if (state.cooldownUntilUtc.isValid())
        m_providerCooldownUntilUtc.insert(state.providerId, state.cooldownUntilUtc);
    if (m_store && m_store->isOpen())
        m_store->saveProviderQuotaState(state);
    if (state.providerId == QStringLiteral("twelvedata"))
        m_twelveDataTimer.setInterval(computeTwelveDataRefreshIntervalMs());
    emit statusChanged();
}

void MarketEngine::syncTwelveDataQuota()
{
    if (!m_providers)
        return;
    auto *td = qobject_cast<TwelveDataProvider *>(m_providers->providerById(QStringLiteral("twelvedata")));
    if (!td || !td->isConfigured())
        return;
    if (!tryReserveProviderCredits(QStringLiteral("twelvedata"), 1))
        return;
    td->fetchApiUsage([this](const ProviderQuotaState &st, const QString &err) {
        if (err.isEmpty() && !st.providerId.isEmpty())
            applyProviderQuotaState(st);
    });
}

AppSettings MarketEngine::loadSettings() const
{
    return (m_store && m_store->isOpen()) ? m_store->loadAppSettings() : AppSettings{};
}

bool MarketEngine::saveSettings(const AppSettings &settings)
{
    if (!m_store || !m_store->isOpen()) return false;
    setRefreshIntervalSeconds(qMax(15, settings.refreshIntervalSec));
    const bool ok = m_store->saveAppSettings(settings);
    if (ok) emit statusChanged();
    return ok;
}

ArchiveStats MarketEngine::archiveStats() const
{
    return (m_store && m_store->isOpen()) ? m_store->archiveStats() : ArchiveStats{};
}

int MarketEngine::runRetentionCleanup()
{
    if (!m_store || !m_store->isOpen()) return -1;
    if (m_maintenanceBusy.exchange(true))
        return -1;
    const AppSettings s = m_store->loadAppSettings();
    const int removed = m_store->applyRetentionPolicy(s.retention);
    m_maintenanceBusy.store(false);
    m_maintenanceStatus = removed >= 0
        ? QStringLiteral("Arşiv temizliği tamamlandı (%1 kayıt silindi).").arg(removed)
        : QStringLiteral("Arşiv temizliği başarısız.");
    emit maintenanceChanged();
    emit statusChanged();
    return removed;
}

bool MarketEngine::startAsyncBackup(const QString &backupDir)
{
    if (!m_store || !m_store->isOpen() || backupDir.trimmed().isEmpty())
        return false;
    if (m_maintenanceBusy.exchange(true))
        return false;

    m_maintenanceStatus = QStringLiteral("Şifreli yedek oluşturuluyor…");
    emit maintenanceChanged();

    const int maxBackups = m_store->loadAppSettings().maxBackupCount;
    const QString dbPath = m_store->dbPath();
    QPointer<MarketEngine> self(this);
    QThread *worker = QThread::create([self, dbPath, backupDir, maxBackups]() {
        if (!self) return;
        MarketStore workerStore(dbPath);
        BackupRecord rec;
        QString err;
        bool ok = workerStore.open(&err);
        if (ok) {
            BackupManager bm(&workerStore, self->m_secrets);
            ok = bm.createEncryptedBackup(backupDir, &rec, &err);
            if (ok) {
                bm.pruneOldBackups(backupDir, maxBackups);
            }
        }
        QMetaObject::invokeMethod(self.data(), [self, ok, rec, err]() {
            if (!self) return;
            self->m_maintenanceBusy.store(false);
            if (ok) {
                self->m_lastAutoBackupUtc = QDateTime::currentDateTimeUtc();
                self->m_maintenanceStatus = QStringLiteral("Şifreli yedek hazır: ") + rec.backupId;
            } else {
                self->m_maintenanceStatus = QStringLiteral("Yedekleme hatası: ") + err;
            }
            emit self->maintenanceChanged();
            emit self->statusChanged();
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
    return true;
}

bool MarketEngine::startAsyncRetentionCleanup()
{
    if (!m_store || !m_store->isOpen())
        return false;
    if (m_maintenanceBusy.exchange(true))
        return false;

    m_maintenanceStatus = QStringLiteral("Arşiv temizliği sürüyor…");
    emit maintenanceChanged();

    const RetentionPolicy policy = m_store->loadAppSettings().retention;
    const QString dbPath = m_store->dbPath();
    QPointer<MarketEngine> self(this);
    QThread *worker = QThread::create([self, dbPath, policy]() {
        if (!self) return;
        MarketStore workerStore(dbPath);
        const int removed = workerStore.open() ? workerStore.applyRetentionPolicy(policy) : -1;
        QMetaObject::invokeMethod(self.data(), [self, removed]() {
            if (!self) return;
            self->m_maintenanceBusy.store(false);
            self->m_maintenanceStatus = removed >= 0
                ? QStringLiteral("Arşiv temizliği tamamlandı (%1 kayıt silindi).").arg(removed)
                : QStringLiteral("Arşiv temizliği başarısız.");
            emit self->maintenanceChanged();
            emit self->statusChanged();
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
    return true;
}

bool MarketEngine::checkScheduledMaintenance(const QDateTime &nowUtc)
{
    if (!m_store || !m_store->isOpen() || m_maintenanceBusy.load())
        return false;
    const AppSettings s = m_store->loadAppSettings();
    if (s.autoBackupEnabled && !s.backupDirectory.trimmed().isEmpty()) {
        QDateTime lastBk = m_lastAutoBackupUtc;
        if (!lastBk.isValid()) {
            const auto hist = m_store->loadBackupHistory();
            if (!hist.isEmpty())
                lastBk = hist.first().createdUtc;
        }
        const qint64 intervalSec = static_cast<qint64>(qMax(1, s.autoBackupIntervalHours)) * 3600LL;
        if (!lastBk.isValid() || lastBk.secsTo(nowUtc) >= intervalSec) {
            return startAsyncBackup(s.backupDirectory);
        }
    }
    return false;
}

void MarketEngine::refreshLiveNews()
{
    if (!m_nam || !m_store || !m_store->isOpen())
        return;

    struct FeedSpec {
        QString url;
        QString source;
        QString lang;
        QString country;
        QString category;
    };
    const QVector<FeedSpec> feeds = {
        {QStringLiteral("https://www.aa.com.tr/tr/rss/default?cat=ekonomi"), QStringLiteral("Anadolu Ajansı"), QStringLiteral("tr"), QStringLiteral("TR"), QStringLiteral("bist")},
        {QStringLiteral("https://www.ecb.europa.eu/rss/press.html"), QStringLiteral("ECB Press Releases"), QStringLiteral("en"), QStringLiteral("EU"), QStringLiteral("forex")},
        {QStringLiteral("https://www.ecb.europa.eu/rss/statpress.html"), QStringLiteral("ECB Statistical Press"), QStringLiteral("en"), QStringLiteral("EU"), QStringLiteral("economic")},
        {QStringLiteral("https://www.federalreserve.gov/feeds/press_all.xml"), QStringLiteral("Federal Reserve"), QStringLiteral("en"), QStringLiteral("US"), QStringLiteral("economic")},
        {QStringLiteral("https://apps.bea.gov/rss/rss.xml"), QStringLiteral("US BEA"), QStringLiteral("en"), QStringLiteral("US"), QStringLiteral("economic")},
        {QStringLiteral("https://www.bankofengland.co.uk/rss/news"), QStringLiteral("Bank of England"), QStringLiteral("en"), QStringLiteral("GB"), QStringLiteral("economic")},
        {QStringLiteral("https://www.boj.or.jp/en/rss/whatsnew.xml"), QStringLiteral("Bank of Japan"), QStringLiteral("en"), QStringLiteral("JP"), QStringLiteral("economic")},
    };

    for (const auto &f : feeds) {
        QNetworkRequest req{QUrl(f.url)};
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, f]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400)) {
                return; // Preserve previously stored news in SQLite; never replace with DEMO
            }
            const auto parsed = NewsAndCalendarEngine::parseRssOrAtom(
                reply->readAll(), f.source, f.lang, f.country, f.category);
            if (!parsed.isEmpty() && m_store && m_store->isOpen()) {
                m_store->upsertNewsItems(parsed);
                emit newsUpdated();
            }
        });
    }
}

void MarketEngine::refreshLiveCalendar()
{
    if (!m_nam || !m_store || !m_store->isOpen())
        return;

    // Keyless live weekly economic calendar JSON (ForexFactory / FairEconomy)
    for (const QString &urlStr : {
             QStringLiteral("https://nfs.faireconomy.media/ff_calendar_thisweek.json"),
             QStringLiteral("https://nfs.faireconomy.media/ff_calendar_nextweek.json"),
         }) {
        QNetworkRequest req{QUrl(urlStr)};
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolLiveMarket/0.1.0"));
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            const auto parsed = NewsAndCalendarEngine::parseFairEconomyCalendarJson(reply->readAll());
            if (!parsed.isEmpty() && m_store && m_store->isOpen()) {
                m_store->upsertCalendarEvents(parsed);
                emit calendarUpdated();
            }
        });
    }

    // Stage 8.1: Official structured iCalendar (.ics) release schedules only.
    // Press-release RSS feeds (ECB/Fed/BEA) are strictly routed to refreshLiveNews(), never misclassified as future calendar events.
    struct CalendarIcsSpec {
        QString url;
        QString sourceName;
        QString country;
        QString language;
        QString importance;
    };
    const QVector<CalendarIcsSpec> feeds = {
        {QStringLiteral("https://www.bls.gov/schedule/news_release/bls.ics"),
         QStringLiteral("US BLS Release Schedule"), QStringLiteral("US"), QStringLiteral("en"), QStringLiteral("high")},
    };

    for (const auto &spec : feeds) {
        QNetworkRequest req{QUrl(spec.url)};
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolLiveMarket/0.1.0"));
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, spec]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            const auto parsed = NewsAndCalendarEngine::parseOfficialCalendarIcs(
                reply->readAll(), spec.sourceName, spec.country, spec.language, spec.importance);
            if (!parsed.isEmpty() && m_store && m_store->isOpen()) {
                m_store->upsertCalendarEvents(parsed);
                emit calendarUpdated();
            }
        });
    }

    // Stage 8.2: Official FRED Release Dates structured JSON calendar (BYOK via KWallet)
    if (NewsAndCalendarEngine::isEconomicSourceConfigured(QStringLiteral("fred"), m_secrets)) {
        const QString apiKey = m_secrets->readSecret(QStringLiteral("fred_api_key")).trimmed();
        const QString startStr = QDate::currentDate().addDays(-7).toString(Qt::ISODate);
        QUrl fredUrl(QStringLiteral("https://api.stlouisfed.org/fred/releases/dates?realtime_start=%1&include_release_dates_with_no_data=true&sort_order=desc&limit=50&file_type=json&api_key=%2")
                         .arg(startStr, apiKey));
        QNetworkRequest req(fredUrl);
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            const auto parsed = NewsAndCalendarEngine::parseFredReleaseDatesJson(reply->readAll());
            if (!parsed.isEmpty() && m_store && m_store->isOpen()) {
                m_store->upsertCalendarEvents(parsed);
                emit calendarUpdated();
            }
        });
    }
}

void MarketEngine::refreshEcbIndicator()
{
    if (!m_nam || !m_store || !m_store->isOpen())
        return;

    struct EcbSeriesSpec {
        QString url;
        QString indicatorId;
        QString name;
        QString unit;
    };
    const QVector<EcbSeriesSpec> seriesList = {
        {QStringLiteral("https://data-api.ecb.europa.eu/service/data/FM/B.U2.EUR.4F.KR.MRR_FR.LEV?lastNObservations=5&format=csvdata"),
         QStringLiteral("ECB:FM.B.U2.EUR.4F.KR.MRR_FR.LEV"), QStringLiteral("ECB Main Refinancing Rate"), QStringLiteral("%")},
        {QStringLiteral("https://data-api.ecb.europa.eu/service/data/ICP/M.U2.N.000000.4.ANR?lastNObservations=5&format=csvdata"),
         QStringLiteral("ECB:ICP.M.U2.N.000000.4.ANR"), QStringLiteral("Euro Area HICP Annual Inflation"), QStringLiteral("%")},
        {QStringLiteral("https://data-api.ecb.europa.eu/service/data/LFSI/M.I9.S.UNEHRT.TOTAL0.15_74.T?lastNObservations=5&format=csvdata"),
         QStringLiteral("ECB:LFSI.M.I9.S.UNEHRT.TOTAL0.15_74.T"), QStringLiteral("Euro Area Unemployment Rate"), QStringLiteral("%")},
    };

    for (const auto &spec : seriesList) {
        QNetworkRequest req{QUrl(spec.url)};
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, spec]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            EconomicIndicator ind;
            if (NewsAndCalendarEngine::parseEcbSdmxCsv(reply->readAll(), QDate::currentDate(), &ind)) {
                ind.indicatorId = spec.indicatorId;
                ind.name = spec.name;
                ind.unit = spec.unit;
                if (m_store && m_store->isOpen()) {
                    m_store->upsertEconomicIndicator(ind);
                    emit economicIndicatorsUpdated();
                }
            }
        });
    }
}

void MarketEngine::refreshWorldBankIndicators()
{
    if (!m_nam || !m_store || !m_store->isOpen())
        return;
    struct WbSpec { QString countryIso; QString country; QString code; QString name; QString unit; };
    const QVector<WbSpec> specs = {
        {QStringLiteral("TUR"), QStringLiteral("TR"), QStringLiteral("FP.CPI.TOTL.ZG"), QStringLiteral("Türkiye Yıllık Enflasyon (TÜFE)"), QStringLiteral("%")},
        {QStringLiteral("TUR"), QStringLiteral("TR"), QStringLiteral("SL.UEM.TOTL.ZS"), QStringLiteral("Türkiye İşsizlik Oranı"), QStringLiteral("%")},
        {QStringLiteral("TUR"), QStringLiteral("TR"), QStringLiteral("NY.GDP.MKTP.KD.ZG"), QStringLiteral("Türkiye GSYH Büyümesi"), QStringLiteral("%")},
        {QStringLiteral("USA"), QStringLiteral("US"), QStringLiteral("FP.CPI.TOTL.ZG"), QStringLiteral("ABD Yıllık Enflasyon (CPI)"), QStringLiteral("%")},
        {QStringLiteral("USA"), QStringLiteral("US"), QStringLiteral("SL.UEM.TOTL.ZS"), QStringLiteral("ABD İşsizlik Oranı"), QStringLiteral("%")},
        {QStringLiteral("USA"), QStringLiteral("US"), QStringLiteral("NY.GDP.MKTP.KD.ZG"), QStringLiteral("ABD GSYH Büyümesi"), QStringLiteral("%")},
    };
    for (const auto &s : specs) {
        QUrl url(QStringLiteral("https://api.worldbank.org/v2/country/%1/indicator/%2?format=json&per_page=5")
                     .arg(s.countryIso, s.code));
        QNetworkRequest req(url);
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, s]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            EconomicIndicator ind;
            if (NewsAndCalendarEngine::parseWorldBankJson(reply->readAll(), s.countryIso + QLatin1Char('_') + s.code, s.name, s.country, s.unit, &ind)) {
                if (m_store && m_store->isOpen()) {
                    m_store->upsertEconomicIndicator(ind);
                    emit economicIndicatorsUpdated();
                }
            }
        });
    }
}

void MarketEngine::refreshFredIndicators()
{
    if (!m_nam || !m_store || !m_store->isOpen() || !NewsAndCalendarEngine::isEconomicSourceConfigured(QStringLiteral("fred"), m_secrets))
        return;
    const QString apiKey = m_secrets->readSecret(QStringLiteral("fred_api_key")).trimmed();
    struct FredSpec { QString seriesId; QString name; QString unit; };
    const QVector<FredSpec> series = {
        {QStringLiteral("FEDFUNDS"), QStringLiteral("ABD Fed Politika Faizi"), QStringLiteral("%")},
        {QStringLiteral("CPIAUCSL"), QStringLiteral("ABD TÜFE (CPI-U)"), QStringLiteral("Index")},
        {QStringLiteral("UNRATE"), QStringLiteral("ABD İşsizlik Oranı"), QStringLiteral("%")},
        {QStringLiteral("GDP"), QStringLiteral("ABD GSYH (GDP)"), QStringLiteral("B USD")},
        {QStringLiteral("INDPRO"), QStringLiteral("ABD Sanayi Üretimi"), QStringLiteral("Index")},
    };
    for (const auto &s : series) {
        QUrl url(QStringLiteral("https://api.stlouisfed.org/fred/series/observations?series_id=%1&api_key=%2&file_type=json&sort_order=desc&limit=5")
                     .arg(s.seriesId, apiKey));
        QNetworkRequest req(url);
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, s]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            EconomicIndicator ind;
            if (NewsAndCalendarEngine::parseFredObservationsJson(reply->readAll(), s.seriesId, s.name, QStringLiteral("US"), s.unit, QDate::currentDate(), &ind)) {
                if (m_store && m_store->isOpen()) {
                    m_store->upsertEconomicIndicator(ind);
                    emit economicIndicatorsUpdated();
                }
            }
        });
    }
}

void MarketEngine::refreshTcmbEvdsIndicators()
{
    if (!m_nam || !m_store || !m_store->isOpen() || !NewsAndCalendarEngine::isEconomicSourceConfigured(QStringLiteral("tcmb_evds"), m_secrets))
        return;
    const QString apiKey = m_secrets->readSecret(QStringLiteral("tcmb_evds_api_key")).trimmed();
    const QString endDate = QDate::currentDate().toString(QStringLiteral("dd-MM-yyyy"));
    const QString startDate = QDate::currentDate().addMonths(-6).toString(QStringLiteral("dd-MM-yyyy"));
    struct EvdsSpec { QString seriesCode; QString name; QString unit; };
    const QVector<EvdsSpec> series = {
        {QStringLiteral("TP.FG.J0"), QStringLiteral("Türkiye TÜFE Genel Endeks"), QStringLiteral("Index")},
        {QStringLiteral("TP.TUFE1YI.T1"), QStringLiteral("Türkiye Yİ-ÜFE"), QStringLiteral("Index")},
        {QStringLiteral("TP.SUE.G01"), QStringLiteral("Türkiye Sanayi Üretim Endeksi"), QStringLiteral("Index")},
    };
    for (const auto &s : series) {
        QUrl url(QStringLiteral("https://evds2.tcmb.gov.tr/service/evds/series=%1&startDate=%2&endDate=%3&type=json")
                     .arg(s.seriesCode, startDate, endDate));
        QNetworkRequest req(url);
        req.setRawHeader("key", apiKey.toUtf8());
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, s]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            EconomicIndicator ind;
            if (NewsAndCalendarEngine::parseTcmbEvdsJson(reply->readAll(), s.seriesCode, s.name, s.unit, QDate::currentDate(), &ind)) {
                if (m_store && m_store->isOpen()) {
                    m_store->upsertEconomicIndicator(ind);
                    emit economicIndicatorsUpdated();
                }
            }
        });
    }
}

void MarketEngine::refreshEiaEnergyStatistics()
{
    if (!m_nam || !m_store || !m_store->isOpen() || !NewsAndCalendarEngine::isEconomicSourceConfigured(QStringLiteral("eia"), m_secrets))
        return;
    const QString apiKey = m_secrets->readSecret(QStringLiteral("eia_api_key")).trimmed();
    struct EiaSpec { QString route; QString seriesId; QString name; QString unit; };
    const QVector<EiaSpec> series = {
        {QStringLiteral("petroleum/pri/spt/data/?frequency=daily&data[0]=value&facets[series][]=RWTC&sort[0][column]=period&sort[0][direction]=desc&length=5"),
         QStringLiteral("RWTC"), QStringLiteral("WTI Spot Fiyatı (EIA Resmî İstatistik)"), QStringLiteral("USD/bbl")},
        {QStringLiteral("petroleum/pri/spt/data/?frequency=daily&data[0]=value&facets[series][]=RBRTE&sort[0][column]=period&sort[0][direction]=desc&length=5"),
         QStringLiteral("RBRTE"), QStringLiteral("Brent Spot Fiyatı (EIA Resmî İstatistik)"), QStringLiteral("USD/bbl")},
        {QStringLiteral("natural-gas/pri/fut/data/?frequency=daily&data[0]=value&facets[series][]=RNGWHHD&sort[0][column]=period&sort[0][direction]=desc&length=5"),
         QStringLiteral("RNGWHHD"), QStringLiteral("Henry Hub Doğal Gaz (EIA Resmî İstatistik)"), QStringLiteral("USD/MMBtu")},
    };
    for (const auto &s : series) {
        QUrl url(QStringLiteral("https://api.eia.gov/v2/%1&api_key=%2").arg(s.route, apiKey));
        QNetworkRequest req(url);
        req.setTransferTimeout(6000);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_nam->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, s]() {
            reply->deleteLater();
            const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError || (httpStatus > 0 && httpStatus >= 400))
                return;
            EconomicIndicator ind;
            if (NewsAndCalendarEngine::parseEiaSpotSeriesJson(reply->readAll(), s.seriesId, s.name, s.unit, QDate::currentDate(), &ind)) {
                if (m_store && m_store->isOpen()) {
                    m_store->upsertEconomicIndicator(ind);
                    emit economicIndicatorsUpdated();
                }
            }
        });
    }
}

QVector<NewsItem> MarketEngine::cachedNews() const
{
    return (m_store && m_store->isOpen()) ? m_store->loadNewsItems(100) : QVector<NewsItem>{};
}

QVector<EconomicCalendarEvent> MarketEngine::cachedCalendarEvents() const
{
    return (m_store && m_store->isOpen()) ? m_store->loadCalendarEvents(100) : QVector<EconomicCalendarEvent>{};
}

QVector<EconomicIndicator> MarketEngine::cachedEconomicIndicators() const
{
    return (m_store && m_store->isOpen()) ? m_store->loadEconomicIndicators() : QVector<EconomicIndicator>{};
}

} // namespace Zethropol::LiveMarket

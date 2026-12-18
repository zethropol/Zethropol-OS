#include "BackupManager.h"
#include "InstrumentCatalog.h"
#include "MarketModel.h"
#include "NewsAndCalendarEngine.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <algorithm>

namespace Zethropol::LiveMarket {

MarketModel::MarketModel(MarketEngine *engine, QObject *parent)
    : QAbstractListModel(parent), m_engine(engine)
{
    if (m_engine) {
        connect(m_engine, &MarketEngine::quotesUpdated, this, [this]() {
            rebuildFiltered();
            emit summaryChanged();
        });
        connect(m_engine, &MarketEngine::candlesUpdated, this, &MarketModel::candlesChanged);
        connect(m_engine, &MarketEngine::statusChanged, this, [this]() {
            rebuildFiltered();
            emit statusChanged();
        });
        connect(m_engine, &MarketEngine::alertsChanged, this, &MarketModel::alertsChanged);
        connect(m_engine, &MarketEngine::portfoliosChanged, this, &MarketModel::portfoliosChanged);
        connect(m_engine, &MarketEngine::maintenanceChanged, this, &MarketModel::maintenanceChanged);
        connect(m_engine, &MarketEngine::newsUpdated, this, &MarketModel::newsChanged);
        connect(m_engine, &MarketEngine::calendarUpdated, this, &MarketModel::calendarChanged);
        connect(m_engine, &MarketEngine::economicIndicatorsUpdated, this, &MarketModel::economicIndicatorsChanged);
    }
    rebuildFiltered();
}

int MarketModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_filtered.size();
}

QVariant MarketModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filtered.size())
        return {};
    const auto &q = m_filtered.at(index.row());
    switch (role) {
    case SymbolRole: return q.symbol;
    case NameRole: return q.name;
    case CategoryRole: return q.category;
    case CurrencyRole: return q.currency;
    case PriceRole: return q.price;
    case ChangePercentRole: return q.changePercent24h;
    case HighRole: return q.high24h;
    case LowRole: return q.low24h;
    case VolumeRole: return q.volume24h;
    case ProviderIdRole: return q.providerId;
    case IsDemoRole: return q.isDemo;
    case IsFavoriteRole: return q.isFavorite;
    case HasPriceRole: return q.hasPrice;
    case StatusLabelRole: return q.statusLabel;
    default: return {};
    }
}

QHash<int, QByteArray> MarketModel::roleNames() const
{
    return {
        {SymbolRole, "symbol"},
        {NameRole, "name"},
        {CategoryRole, "category"},
        {CurrencyRole, "currency"},
        {PriceRole, "price"},
        {ChangePercentRole, "changePercent"},
        {HighRole, "high24h"},
        {LowRole, "low24h"},
        {VolumeRole, "volume24h"},
        {ProviderIdRole, "providerId"},
        {IsDemoRole, "isDemo"},
        {IsFavoriteRole, "isFavorite"},
        {HasPriceRole, "hasPrice"},
        {StatusLabelRole, "statusLabel"},
    };
}

void MarketModel::setSelectedCategory(const QString &category)
{
    const QString norm = category.trimmed().toLower();
    if (m_selectedCategory == norm)
        return;
    m_selectedCategory = norm;
    rebuildFiltered();
    emit filterChanged();
    emit summaryChanged();
}

void MarketModel::setSearchQuery(const QString &query)
{
    const QString norm = query.trimmed().toLower();
    if (m_searchQuery == norm)
        return;
    m_searchQuery = norm;
    rebuildFiltered();
    emit filterChanged();
    emit summaryChanged();
}

QString MarketModel::activeSymbol() const
{
    return m_engine ? m_engine->activeSymbol() : QString();
}

QVariantMap MarketModel::activeAssetDetail() const
{
    return m_engine ? m_engine->assetDetail(m_engine->activeSymbol()) : QVariantMap{};
}

QString MarketModel::activeProvider() const
{
    return m_engine ? m_engine->activeProviderId() : QStringLiteral("bitstamp");
}

QString MarketModel::lastUpdatedText() const
{
    if (!m_engine || !m_engine->lastUpdatedUtc().isValid())
        return QStringLiteral("Bekleniyor…");
    return m_engine->lastUpdatedUtc().toLocalTime().toString(QStringLiteral("HH:mm:ss"));
}

bool MarketModel::isDemoMode() const
{
    return m_engine && m_engine->isDemoMode();
}

QString MarketModel::lastError() const
{
    return m_engine ? m_engine->lastError() : QString();
}

QString MarketModel::providerStatusLabel() const
{
    return m_engine ? m_engine->providerStatusLabel() : QStringLiteral("BEKLEMEDE");
}

int MarketModel::lastLatencyMs() const
{
    return m_engine ? m_engine->lastLatencyMs() : 0;
}

bool MarketModel::secretStoreAvailable() const
{
    return m_engine && m_engine->isSecretStoreAvailable();
}

QVariantList MarketModel::providersList() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &c : m_engine->providerCapabilities()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), c.providerId},
            {QStringLiteral("name"), c.displayName},
            {QStringLiteral("requiresApiKey"), c.requiresApiKey},
            {QStringLiteral("supportsBatch"), c.supportsBatch},
            {QStringLiteral("supportsOhlc"), c.supportsOhlc},
            {QStringLiteral("categories"), c.supportedCategories.join(QStringLiteral(", "))},
            {QStringLiteral("recommendedRefreshSeconds"), c.recommendedRefreshSeconds},
            {QStringLiteral("licenseNote"), c.licenseNote},
            {QStringLiteral("delayNote"), c.delayNote},
            {QStringLiteral("hasKey"), m_engine->hasProviderApiKey(c.providerId)},
        });
    }
    return out;
}

QVariantList MarketModel::alertsList() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &a : m_engine->alerts()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), a.id},
            {QStringLiteral("symbol"), a.symbol},
            {QStringLiteral("condition"), a.condition},
            {QStringLiteral("threshold"), a.threshold},
            {QStringLiteral("enabled"), a.enabled},
        });
    }
    return out;
}

QVariantList MarketModel::portfoliosList() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &p : m_engine->portfolios()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("name"), p.name},
            {QStringLiteral("baseCurrency"), p.baseCurrency},
            {QStringLiteral("totalValue"), m_engine->computePortfolioValue(p.id)},
        });
    }
    return out;
}

QVariantList MarketModel::newsList() const
{
    NewsFilter f;
    f.language = m_newsLang;
    f.country = m_newsCountry;
    f.importance = m_newsImportance;
    const auto stored = m_engine ? m_engine->cachedNews() : QVector<NewsItem>{};
    const auto items = NewsAndCalendarEngine::filterNews(stored, f);
    QVariantList out;
    for (const auto &it : items) {
        out.append(QVariantMap{
            {QStringLiteral("title"), it.title},
            {QStringLiteral("summary"), it.summary},
            {QStringLiteral("source"), it.source},
            {QStringLiteral("url"), it.url},
            {QStringLiteral("language"), it.language},
            {QStringLiteral("country"), it.country},
            {QStringLiteral("category"), it.category},
            {QStringLiteral("importance"), it.importance},
            {QStringLiteral("published"), it.publishedUtc.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))},
            {QStringLiteral("isDemo"), it.isDemo},
        });
    }
    return out;
}

QVariantList MarketModel::calendarList() const
{
    CalendarFilter f;
    f.country = m_calCountry;
    f.importance = m_calImportance;
    const auto events = m_engine
        ? NewsAndCalendarEngine::filterCalendar(m_engine->cachedCalendarEvents(), f)
        : QVector<EconomicCalendarEvent>{};
    QVariantList out;
    for (const auto &ev : events) {
        out.append(QVariantMap{
            {QStringLiteral("title"), ev.title},
            {QStringLiteral("country"), ev.country},
            {QStringLiteral("importance"), ev.importance},
            {QStringLiteral("scheduled"), ev.scheduledUtc.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))},
            {QStringLiteral("previous"), ev.previousValue},
            {QStringLiteral("forecast"), ev.forecastValue},
            {QStringLiteral("actual"), ev.isReleased ? ev.actualValue : QStringLiteral("Açıklanmadı")},
            {QStringLiteral("isReleased"), ev.isReleased},
            {QStringLiteral("source"), ev.source},
            {QStringLiteral("currency"), ev.currency},
            {QStringLiteral("sourceUrl"), ev.sourceUrl},
            {QStringLiteral("eventType"), ev.eventType},
            {QStringLiteral("status"), ev.status},
            {QStringLiteral("isDemo"), ev.isDemo},
        });
    }
    return out;
}

QVariantList MarketModel::economicIndicatorsList() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &ind : m_engine->cachedEconomicIndicators()) {
        out.append(QVariantMap{
            {QStringLiteral("id"), ind.indicatorId},
            {QStringLiteral("name"), ind.name},
            {QStringLiteral("country"), ind.country},
            {QStringLiteral("value"), ind.value},
            {QStringLiteral("unit"), ind.unit},
            {QStringLiteral("releaseDate"), ind.releaseDate},
            {QStringLiteral("source"), ind.source},
            {QStringLiteral("refreshIntervalSec"), ind.refreshIntervalSec},
            {QStringLiteral("dataKind"), ind.dataKind},
        });
    }
    return out;
}

QVariantList MarketModel::symbolDiagnosticsList() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &d : m_engine->symbolDiagnostics()) {
        out.append(QVariantMap{
            {QStringLiteral("symbol"), d.symbol},
            {QStringLiteral("providerId"), d.providerId},
            {QStringLiteral("inQueue"), d.inQueue},
            {QStringLiteral("requestSent"), d.requestSent},
            {QStringLiteral("httpStatus"), d.httpStatus},
            {QStringLiteral("apiError"), d.apiError},
            {QStringLiteral("parsedPrice"), d.parsedPrice},
            {QStringLiteral("savedToSqlite"), d.savedToSqlite},
            {QStringLiteral("updatedUtc"), d.updatedUtc.isValid() ? d.updatedUtc.toUTC().toString(Qt::ISODate) : QString()},
        });
    }
    return out;
}

QString MarketModel::exportDiagnosticsReportJson(const QString &filePath) const
{
    if (!m_engine)
        return {};
    QJsonObject root;
    root.insert(QStringLiteral("generatedUtc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    root.insert(QStringLiteral("activeProvider"), m_engine->activeProviderId());
    root.insert(QStringLiteral("providerStatusLabel"), m_engine->providerStatusLabel());

    const auto tdQuota = m_engine->providerQuotaState(QStringLiteral("twelvedata"));
    QJsonObject qObj;
    qObj.insert(QStringLiteral("minuteUsed"), tdQuota.minuteUsed);
    qObj.insert(QStringLiteral("minuteLimit"), tdQuota.minuteLimit);
    qObj.insert(QStringLiteral("dailyUsed"), tdQuota.dailyUsed);
    qObj.insert(QStringLiteral("dailyLimit"), tdQuota.dailyLimit);
    qObj.insert(QStringLiteral("quotaScope"), tdQuota.quotaScope);
    root.insert(QStringLiteral("twelveDataQuota"), qObj);

    QJsonArray arr;
    for (const auto &d : m_engine->symbolDiagnostics()) {
        QJsonObject o;
        o.insert(QStringLiteral("symbol"), d.symbol);
        o.insert(QStringLiteral("providerId"), d.providerId);
        o.insert(QStringLiteral("inQueue"), d.inQueue);
        o.insert(QStringLiteral("requestSent"), d.requestSent);
        o.insert(QStringLiteral("httpStatus"), d.httpStatus);
        o.insert(QStringLiteral("apiError"), d.apiError);
        o.insert(QStringLiteral("parsedPrice"), d.parsedPrice);
        o.insert(QStringLiteral("savedToSqlite"), d.savedToSqlite);
        o.insert(QStringLiteral("updatedUtc"), d.updatedUtc.isValid() ? d.updatedUtc.toUTC().toString(Qt::ISODate) : QString());
        arr.append(o);
    }
    root.insert(QStringLiteral("symbols"), arr);

    QString targetPath = filePath.trimmed();
    if (targetPath.isEmpty()) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        targetPath = dir + QStringLiteral("/diagnostics-report.json");
    }
    QFile f(targetPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return {};
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    f.close();
    return targetPath;
}

void MarketModel::setNewsFilter(const QString &language, const QString &country, const QString &importance)
{
    m_newsLang = language;
    m_newsCountry = country;
    m_newsImportance = importance;
    emit newsChanged();
}

void MarketModel::setCalendarFilter(const QString &country, const QString &importance)
{
    m_calCountry = country;
    m_calImportance = importance;
    emit calendarChanged();
}

QVariantMap MarketModel::archiveStatsMap() const
{
    if (!m_engine) return {};
    const auto st = m_engine->archiveStats();
    return {
        {QStringLiteral("priceHistory"), st.priceHistoryCount},
        {QStringLiteral("candles"), st.candlesCount},
        {QStringLiteral("news"), st.newsCount},
        {QStringLiteral("calendar"), st.calendarCount},
        {QStringLiteral("economic"), st.economicIndicatorsCount},
        {QStringLiteral("sizeBytes"), st.databaseSizeBytes},
    };
}

QVariantMap MarketModel::appSettingsMap() const
{
    if (!m_engine) return {};
    const auto s = m_engine->loadSettings();
    return {
        {QStringLiteral("defaultCurrency"), s.defaultCurrency},
        {QStringLiteral("refreshIntervalSec"), s.refreshIntervalSec},
        {QStringLiteral("maxTrackedAssets"), s.maxTrackedAssets},
        {QStringLiteral("priceHistoryDays"), s.retention.priceHistoryDays},
        {QStringLiteral("newsDays"), s.retention.newsDays},
        {QStringLiteral("calendarDays"), s.retention.calendarDays},
        {QStringLiteral("economicDays"), s.retention.economicIndicatorDays},
        {QStringLiteral("autoCleanup"), s.retention.autoCleanupEnabled},
        {QStringLiteral("autoBackup"), s.autoBackupEnabled},
        {QStringLiteral("maxBackupCount"), s.maxBackupCount},
    };
}

bool MarketModel::maintenanceBusy() const
{
    return m_engine && m_engine->isMaintenanceBusy();
}

QString MarketModel::maintenanceStatus() const
{
    return m_engine ? m_engine->maintenanceStatus() : QString();
}

int MarketModel::runArchiveCleanup()
{
    return m_engine ? m_engine->runRetentionCleanup() : -1;
}

bool MarketModel::startAsyncArchiveCleanup()
{
    return m_engine && m_engine->startAsyncRetentionCleanup();
}

QString MarketModel::createEncryptedBackupNow(const QString &backupDir)
{
    if (!m_engine) return QStringLiteral("Engine unavailable.");
    BackupManager bm(m_engine->store(), m_engine->secretStore());
    BackupRecord rec;
    QString err;
    if (!bm.createEncryptedBackup(backupDir, &rec, &err))
        return err;
    return QStringLiteral("Şifreli yedek oluşturuldu: ") + rec.backupId;
}

void MarketModel::switchProvider(const QString &providerId)
{
    if (m_engine && !providerId.trimmed().isEmpty())
        m_engine->refreshNow(providerId.trimmed());
}

bool MarketModel::hasApiKey(const QString &providerId) const
{
    return m_engine && m_engine->hasProviderApiKey(providerId);
}

QString MarketModel::saveApiKey(const QString &providerId, const QString &apiKey)
{
    if (!m_engine) return QStringLiteral("Engine unavailable.");
    QString err;
    if (m_engine->saveProviderApiKey(providerId, apiKey, &err)) {
        rebuildFiltered();
        emit summaryChanged();
        if (providerId == QStringLiteral("twelvedata") || providerId == QStringLiteral("finnhub"))
            m_engine->refreshNow(providerId);
        return {};
    }
    return err.isEmpty() ? QStringLiteral("Anahtar kaydedilemedi.") : err;
}

bool MarketModel::removeApiKey(const QString &providerId)
{
    if (!m_engine) return false;
    const bool ok = m_engine->removeProviderApiKey(providerId);
    if (ok) {
        rebuildFiltered();
        emit summaryChanged();
    }
    return ok;
}

int MarketModel::addAlert(const QString &symbol, const QString &condition, double threshold)
{
    return m_engine ? m_engine->addAlert(symbol, condition, threshold) : -1;
}

bool MarketModel::removeAlert(int alertId)
{
    return m_engine && m_engine->removeAlert(alertId);
}

int MarketModel::createPortfolio(const QString &name, const QString &baseCurrency)
{
    return m_engine ? m_engine->createPortfolio(name, baseCurrency) : -1;
}

bool MarketModel::removePortfolio(int portfolioId)
{
    return m_engine && m_engine->removePortfolio(portfolioId);
}

int MarketModel::addPortfolioAsset(int portfolioId, const QString &symbol, double quantity, double avgCost)
{
    return m_engine ? m_engine->addPortfolioAsset(portfolioId, symbol, quantity, avgCost) : -1;
}

bool MarketModel::removePortfolioAsset(int assetId)
{
    return m_engine && m_engine->removePortfolioAsset(assetId);
}

QVariantList MarketModel::portfolioAssets(int portfolioId) const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &a : m_engine->portfolioAssets(portfolioId)) {
        out.append(QVariantMap{
            {QStringLiteral("id"), a.id},
            {QStringLiteral("symbol"), a.symbol},
            {QStringLiteral("quantity"), a.quantity},
            {QStringLiteral("avgCost"), a.avgCost},
        });
    }
    return out;
}

QVariantList MarketModel::portfolioBreakdown(int portfolioId) const
{
    return m_engine ? m_engine->computePortfolioBreakdown(portfolioId) : QVariantList{};
}

bool MarketModel::saveDashboardLayout(const QString &configJson)
{
    return m_engine && m_engine->saveDashboardLayout(QStringLiteral("default"), configJson);
}

QString MarketModel::loadDashboardLayout() const
{
    return m_engine ? m_engine->loadDashboardLayout(QStringLiteral("default")) : QString();
}

QVariantMap MarketModel::quoteToMap(const Quote &q)
{
    return {
        {QStringLiteral("symbol"), q.symbol},
        {QStringLiteral("name"), q.name},
        {QStringLiteral("category"), q.category},
        {QStringLiteral("currency"), q.currency},
        {QStringLiteral("price"), q.price},
        {QStringLiteral("changePercent"), q.changePercent24h},
        {QStringLiteral("providerId"), q.providerId},
        {QStringLiteral("isDemo"), q.isDemo},
        {QStringLiteral("isFavorite"), q.isFavorite},
    };
}

QVariantList MarketModel::favorites() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &q : m_engine->cachedQuotes()) {
        if (q.isFavorite)
            out.append(quoteToMap(q));
    }
    return out;
}

QVariantList MarketModel::gainers() const
{
    QVariantList out;
    if (!m_engine) return out;
    QVector<Quote> sorted = m_engine->cachedQuotes();
    std::sort(sorted.begin(), sorted.end(), [](const Quote &a, const Quote &b) {
        return a.changePercent24h > b.changePercent24h;
    });
    for (int i = 0; i < qMin(4, sorted.size()); ++i) {
        if (sorted[i].changePercent24h > 0.0)
            out.append(quoteToMap(sorted[i]));
    }
    return out;
}

QVariantList MarketModel::losers() const
{
    QVariantList out;
    if (!m_engine) return out;
    QVector<Quote> sorted = m_engine->cachedQuotes();
    std::sort(sorted.begin(), sorted.end(), [](const Quote &a, const Quote &b) {
        return a.changePercent24h < b.changePercent24h;
    });
    for (int i = 0; i < qMin(4, sorted.size()); ++i) {
        if (sorted[i].changePercent24h < 0.0)
            out.append(quoteToMap(sorted[i]));
    }
    return out;
}

QVariantList MarketModel::marketSessions() const
{
    const QDateTime utc = QDateTime::currentDateTimeUtc();
    QVariantList out;
    for (const QString &ex : {QStringLiteral("BINANCE"), QStringLiteral("BIST"), QStringLiteral("NASDAQ"), QStringLiteral("XETRA"), QStringLiteral("TSE")}) {
        const auto info = InstrumentCatalog::evaluateExchangeSession(ex, utc);
        out.append(QVariantMap{
            {QStringLiteral("name"), info.exchange},
            {QStringLiteral("open"), info.isOpen},
            {QStringLiteral("state"), info.state},
            {QStringLiteral("detail"), info.state + QStringLiteral(" • ") + info.localTimeText},
        });
    }
    return out;
}

QVariantList MarketModel::activeCandlesVariant() const
{
    QVariantList out;
    if (!m_engine) return out;
    for (const auto &c : m_engine->activeCandles()) {
        out.append(QVariantMap{
            {QStringLiteral("t"), c.timestampMs},
            {QStringLiteral("o"), c.open},
            {QStringLiteral("h"), c.high},
            {QStringLiteral("l"), c.low},
            {QStringLiteral("c"), c.close},
            {QStringLiteral("v"), c.volume},
        });
    }
    return out;
}

void MarketModel::refresh()
{
    if (m_engine)
        m_engine->refreshNow(m_engine->activeProviderId());
}

void MarketModel::selectSymbol(const QString &symbol)
{
    selectSymbolWithInterval(symbol, QStringLiteral("1h"));
}

void MarketModel::selectSymbolWithInterval(const QString &symbol, const QString &interval)
{
    if (m_engine && !symbol.isEmpty())
        m_engine->fetchCandlesFor(symbol, m_engine->activeProviderId(), interval);
}

void MarketModel::testProviderConnection(const QString &providerId)
{
    if (!m_engine) return;
    m_connectionTestStatus = QStringLiteral("Test ediliyor…");
    emit connectionTestChanged();
    m_engine->testProviderConnection(providerId, [this](bool ok, const QString &msg) {
        m_connectionTestStatus = (ok ? QStringLiteral("BAŞARILI: ") : QStringLiteral("HATA: ")) + msg;
        emit connectionTestChanged();
    });
}

void MarketModel::toggleFavorite(const QString &symbol)
{
    if (m_engine)
        m_engine->toggleFavorite(symbol);
}

void MarketModel::rebuildFiltered()
{
    beginResetModel();
    m_filtered.clear();
    if (m_engine) {
        QSet<QString> seenSymbols;
        for (const auto &raw : m_engine->cachedQuotes()) {
            Quote q = raw;
            q.hasPrice = (q.price > 0.0);
            if (q.statusLabel.isEmpty())
                q.statusLabel = (q.freshness == DataFreshness::Stale) ? QStringLiteral("SON VERİ") : QStringLiteral("CANLI");
            seenSymbols.insert(q.symbol);
            const bool catOk = (m_selectedCategory == QStringLiteral("all") || q.category == m_selectedCategory);
            const bool searchOk = m_searchQuery.isEmpty()
                || q.symbol.toLower().contains(m_searchQuery)
                || q.name.toLower().contains(m_searchQuery)
                || q.category.toLower().contains(m_searchQuery);
            if (catOk && searchOk)
                m_filtered.push_back(q);
        }

        // Stage 8.10: In production (non-demo), keep all catalog instruments visible even when BYOK API key is missing.
        // Never fabricate prices (hasPrice=false, price=0.0, statusLabel="ANAHTAR GEREKLİ" / "BEKLEMEDE").
        if (!m_engine->isDemoMode()) {
            QHash<QString, bool> requiresKeyByProvider;
            for (const auto &c : m_engine->providerCapabilities())
                requiresKeyByProvider.insert(c.providerId, c.requiresApiKey);

            static const InstrumentCatalog kCatalog;
            for (const auto &inst : kCatalog.allInstruments()) {
                if (seenSymbols.contains(inst.symbol))
                    continue;
                const bool catOk = (m_selectedCategory == QStringLiteral("all") || inst.category == m_selectedCategory);
                const bool searchOk = m_searchQuery.isEmpty()
                    || inst.symbol.toLower().contains(m_searchQuery)
                    || inst.name.toLower().contains(m_searchQuery)
                    || inst.category.toLower().contains(m_searchQuery)
                    || inst.exchange.toLower().contains(m_searchQuery);
                if (!catOk || !searchOk)
                    continue;

                const bool reqKey = requiresKeyByProvider.value(
                    inst.providerId,
                    inst.providerId == QStringLiteral("twelvedata") || inst.providerId == QStringLiteral("finnhub"));
                const bool hasKey = m_engine->hasProviderApiKey(inst.providerId);

                Quote placeholder;
                placeholder.instrumentId = inst.instrumentId;
                placeholder.symbol = inst.symbol;
                placeholder.name = inst.name;
                placeholder.category = inst.category;
                placeholder.exchange = inst.exchange;
                placeholder.currency = inst.currency;
                placeholder.providerId = inst.providerId;
                placeholder.price = 0.0;
                placeholder.hasPrice = false;
                placeholder.isDemo = false;
                placeholder.isFavorite = inst.isFavorite;
                placeholder.freshness = DataFreshness::Offline;
                const QString quotaLbl = m_engine->providerQuotaStatusLabel(inst.providerId);
                placeholder.statusLabel = (reqKey && !hasKey)
                    ? QStringLiteral("ANAHTAR GEREKLİ")
                    : (!quotaLbl.isEmpty() ? quotaLbl : QStringLiteral("BEKLEMEDE"));
                m_filtered.push_back(placeholder);
                seenSymbols.insert(inst.symbol);
            }
        }
    }
    endResetModel();
}

} // namespace Zethropol::LiveMarket

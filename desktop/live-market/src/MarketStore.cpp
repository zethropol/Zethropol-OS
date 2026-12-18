#include "MarketStore.h"

#include <QJsonDocument>
#include <QJsonObject>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace Zethropol::LiveMarket {

MarketStore::MarketStore(QString dbPath)
    : m_dbPath(std::move(dbPath)),
      m_connectionName(QStringLiteral("zethropol_live_market_") + QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

MarketStore::~MarketStore()
{
    close();
}

bool MarketStore::open(QString *errorOut)
{
    if (m_open)
        return true;

    if (m_dbPath != QStringLiteral(":memory:")) {
        const QFileInfo fi(m_dbPath);
        if (!fi.dir().exists() && !QDir().mkpath(fi.dir().absolutePath())) {
            if (errorOut) *errorOut = QStringLiteral("Failed to create database directory.");
            return false;
        }
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        if (errorOut) *errorOut = db.lastError().text();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    {
        QSqlQuery q(db);
        q.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
        q.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
        q.exec(QStringLiteral("PRAGMA foreign_keys=ON;"));
    }

    if (!initSchema(errorOut)) {
        close();
        return false;
    }

    m_open = true;
    if (m_dbPath != QStringLiteral(":memory:")) {
        QFile::setPermissions(m_dbPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
    return true;
}

void MarketStore::close()
{
    if (m_open) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen())
                db.close();
        }
        QSqlDatabase::removeDatabase(m_connectionName);
        m_open = false;
    }
}

bool MarketStore::isOpen() const { return m_open; }

int MarketStore::schemaVersion() const
{
    if (!m_open) return 0;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("PRAGMA user_version;")) && q.next())
        return q.value(0).toInt();
    return 0;
}

QString MarketStore::journalMode() const
{
    if (!m_open) return {};
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("PRAGMA journal_mode;")) && q.next())
        return q.value(0).toString().toLower();
    return {};
}

QStringList MarketStore::tableNames() const
{
    if (!m_open) return {};
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    return db.tables(QSql::Tables);
}

bool MarketStore::initSchema(QString *errorOut)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    const QStringList statements = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS instruments (symbol TEXT PRIMARY KEY, name TEXT NOT NULL, category TEXT NOT NULL, currency TEXT NOT NULL, provider_id TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS providers (provider_id TEXT PRIMARY KEY, display_name TEXT NOT NULL, requires_api_key INTEGER NOT NULL DEFAULT 0, enabled INTEGER NOT NULL DEFAULT 1)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS provider_capabilities (provider_id TEXT NOT NULL, category TEXT NOT NULL, supports_batch INTEGER NOT NULL DEFAULT 0, supports_ohlc INTEGER NOT NULL DEFAULT 0, recommended_refresh_sec INTEGER NOT NULL DEFAULT 15, PRIMARY KEY (provider_id, category))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS quotes (symbol TEXT PRIMARY KEY, name TEXT NOT NULL, category TEXT NOT NULL, currency TEXT NOT NULL, price REAL NOT NULL, change_pct_24h REAL NOT NULL, high_24h REAL NOT NULL, low_24h REAL NOT NULL, volume_24h REAL NOT NULL, provider_id TEXT NOT NULL, timestamp_utc TEXT NOT NULL, is_demo INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS price_history (id INTEGER PRIMARY KEY AUTOINCREMENT, symbol TEXT NOT NULL, price REAL NOT NULL, provider_id TEXT NOT NULL, timestamp_utc TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_price_history_sym_ts ON price_history(symbol, timestamp_utc)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS candles (symbol TEXT NOT NULL, interval TEXT NOT NULL, timestamp_ms INTEGER NOT NULL, open REAL NOT NULL, high REAL NOT NULL, low REAL NOT NULL, close REAL NOT NULL, volume REAL NOT NULL, PRIMARY KEY (symbol, interval, timestamp_ms))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS watchlists (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE, created_at TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS favorites (symbol TEXT PRIMARY KEY, added_at TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS portfolios (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE, base_currency TEXT NOT NULL DEFAULT 'USD', created_at TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS portfolio_assets (id INTEGER PRIMARY KEY AUTOINCREMENT, portfolio_id INTEGER NOT NULL, symbol TEXT NOT NULL, quantity REAL NOT NULL, avg_cost REAL NOT NULL, FOREIGN KEY(portfolio_id) REFERENCES portfolios(id) ON DELETE CASCADE)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS alerts (id INTEGER PRIMARY KEY AUTOINCREMENT, symbol TEXT NOT NULL, condition TEXT NOT NULL, threshold REAL NOT NULL, enabled INTEGER NOT NULL DEFAULT 1, cooldown_sec INTEGER NOT NULL DEFAULT 300, last_triggered_utc TEXT)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS dashboard_layouts (layout_id TEXT PRIMARY KEY, name TEXT NOT NULL, config_json TEXT NOT NULL, updated_at TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS app_settings (key TEXT PRIMARY KEY, value TEXT NOT NULL)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_alerts_symbol ON alerts(symbol)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_portfolio_assets_pid ON portfolio_assets(portfolio_id)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS instrument_catalog (instrument_id TEXT PRIMARY KEY, symbol TEXT NOT NULL, name TEXT NOT NULL, category TEXT NOT NULL, exchange TEXT NOT NULL, currency TEXT NOT NULL, provider_id TEXT NOT NULL, active INTEGER NOT NULL DEFAULT 1)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS provider_symbol_mappings (instrument_id TEXT NOT NULL, provider_id TEXT NOT NULL, provider_symbol TEXT NOT NULL, priority INTEGER NOT NULL DEFAULT 1, supports_quote INTEGER NOT NULL DEFAULT 1, supports_ohlc INTEGER NOT NULL DEFAULT 0, PRIMARY KEY (instrument_id, provider_id))"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS economic_indicators (indicator_id TEXT PRIMARY KEY, name TEXT NOT NULL, country TEXT NOT NULL, value REAL NOT NULL, unit TEXT NOT NULL, release_date TEXT NOT NULL, source TEXT NOT NULL, refresh_interval_sec INTEGER NOT NULL DEFAULT 86400)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS market_calendar (exchange TEXT PRIMARY KEY, timezone_id TEXT NOT NULL, open_time TEXT NOT NULL, close_time TEXT NOT NULL, updated_at TEXT NOT NULL)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS news_items (dedup_key TEXT PRIMARY KEY, title TEXT NOT NULL, summary TEXT NOT NULL, source TEXT NOT NULL, url TEXT NOT NULL, published_utc TEXT NOT NULL, language TEXT NOT NULL, country TEXT NOT NULL, category TEXT NOT NULL, importance TEXT NOT NULL, is_demo INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_news_published ON news_items(published_utc DESC)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS economic_calendar_events (event_id TEXT PRIMARY KEY, title TEXT NOT NULL, country TEXT NOT NULL, language TEXT NOT NULL, category TEXT NOT NULL, scheduled_utc TEXT NOT NULL, timezone_id TEXT NOT NULL, importance TEXT NOT NULL, previous_val TEXT NOT NULL, forecast_val TEXT NOT NULL, actual_val TEXT NOT NULL, is_released INTEGER NOT NULL DEFAULT 0, source TEXT NOT NULL, last_updated_utc TEXT NOT NULL, is_demo INTEGER NOT NULL DEFAULT 0)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS backup_history (backup_id TEXT PRIMARY KEY, file_path TEXT NOT NULL, created_utc TEXT NOT NULL, size_bytes INTEGER NOT NULL DEFAULT 0, status TEXT NOT NULL)"),
    };

    if (!db.transaction()) {
        if (errorOut) *errorOut = db.lastError().text();
        return false;
    }
    QSqlQuery q(db);
    for (const auto &sql : statements) {
        if (!q.exec(sql)) {
            if (errorOut) *errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    if (!q.exec(QStringLiteral("PRAGMA user_version = %1;").arg(kSchemaVersion))) {
        if (errorOut) *errorOut = q.lastError().text();
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        if (errorOut) *errorOut = db.lastError().text();
        return false;
    }
    return true;
}

bool MarketStore::upsertProvider(const ProviderCapabilities &caps, QString *errorOut)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) return false;

    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO providers (provider_id, display_name, requires_api_key, enabled) VALUES (?, ?, ?, 1)"));
    q.addBindValue(caps.providerId);
    q.addBindValue(caps.displayName);
    q.addBindValue(caps.requiresApiKey ? 1 : 0);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        db.rollback();
        return false;
    }

    for (const auto &cat : caps.supportedCategories) {
        QSqlQuery cq(db);
        cq.prepare(QStringLiteral("INSERT OR REPLACE INTO provider_capabilities (provider_id, category, supports_batch, supports_ohlc, recommended_refresh_sec) VALUES (?, ?, ?, ?, ?)"));
        cq.addBindValue(caps.providerId);
        cq.addBindValue(cat);
        cq.addBindValue(caps.supportsBatch ? 1 : 0);
        cq.addBindValue(caps.supportsOhlc ? 1 : 0);
        cq.addBindValue(caps.recommendedRefreshSeconds);
        if (!cq.exec()) {
            if (errorOut) *errorOut = cq.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool MarketStore::upsertQuotes(const QVector<Quote> &quotes, QString *errorOut)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) return false;

    QSqlQuery iq(db);
    iq.prepare(QStringLiteral("INSERT OR REPLACE INTO instruments (symbol, name, category, currency, provider_id) VALUES (?, ?, ?, ?, ?)"));
    QSqlQuery qq(db);
    qq.prepare(QStringLiteral("INSERT OR REPLACE INTO quotes (symbol, name, category, currency, price, change_pct_24h, high_24h, low_24h, volume_24h, provider_id, timestamp_utc, is_demo) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    QSqlQuery hq(db);
    hq.prepare(QStringLiteral("INSERT INTO price_history (symbol, price, provider_id, timestamp_utc) VALUES (?, ?, ?, ?)"));

    for (const auto &item : quotes) {
        const QString ts = item.timestampUtc.isValid()
            ? item.timestampUtc.toUTC().toString(Qt::ISODate)
            : QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

        iq.bindValue(0, item.symbol);
        iq.bindValue(1, item.name);
        iq.bindValue(2, item.category);
        iq.bindValue(3, item.currency);
        iq.bindValue(4, item.providerId);
        if (!iq.exec()) {
            if (errorOut) *errorOut = iq.lastError().text();
            db.rollback();
            return false;
        }

        qq.bindValue(0, item.symbol);
        qq.bindValue(1, item.name);
        qq.bindValue(2, item.category);
        qq.bindValue(3, item.currency);
        qq.bindValue(4, item.price);
        qq.bindValue(5, item.changePercent24h);
        qq.bindValue(6, item.high24h);
        qq.bindValue(7, item.low24h);
        qq.bindValue(8, item.volume24h);
        qq.bindValue(9, item.providerId);
        qq.bindValue(10, ts);
        qq.bindValue(11, item.isDemo ? 1 : 0);
        if (!qq.exec()) {
            if (errorOut) *errorOut = qq.lastError().text();
            db.rollback();
            return false;
        }

        hq.bindValue(0, item.symbol);
        hq.bindValue(1, item.price);
        hq.bindValue(2, item.providerId);
        hq.bindValue(3, ts);
        if (!hq.exec()) {
            if (errorOut) *errorOut = hq.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QVector<Quote> MarketStore::loadLatestQuotes(QString *errorOut) const
{
    QVector<Quote> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "SELECT q.symbol, q.name, q.category, q.currency, q.price, q.change_pct_24h, "
            "q.high_24h, q.low_24h, q.volume_24h, q.provider_id, q.timestamp_utc, q.is_demo, "
            "CASE WHEN f.symbol IS NOT NULL THEN 1 ELSE 0 END AS is_fav "
            "FROM quotes q LEFT JOIN favorites f ON q.symbol = f.symbol ORDER BY q.symbol ASC"))) {
        if (errorOut) *errorOut = q.lastError().text();
        return out;
    }
    while (q.next()) {
        Quote item;
        item.symbol = q.value(0).toString();
        item.name = q.value(1).toString();
        item.category = q.value(2).toString();
        item.currency = q.value(3).toString();
        item.price = q.value(4).toDouble();
        item.changePercent24h = q.value(5).toDouble();
        item.high24h = q.value(6).toDouble();
        item.low24h = q.value(7).toDouble();
        item.volume24h = q.value(8).toDouble();
        item.providerId = q.value(9).toString();
        item.timestampUtc = QDateTime::fromString(q.value(10).toString(), Qt::ISODate);
        item.isDemo = q.value(11).toInt() != 0;
        item.isFavorite = q.value(12).toInt() != 0;
        out.push_back(item);
    }
    return out;
}

bool MarketStore::setFavorite(const QString &symbol, bool favorite, QString *errorOut)
{
    if (!m_open || symbol.trimmed().isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (favorite) {
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO favorites (symbol, added_at) VALUES (?, ?)"));
        q.addBindValue(symbol);
        q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    } else {
        q.prepare(QStringLiteral("DELETE FROM favorites WHERE symbol = ?"));
        q.addBindValue(symbol);
    }
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool MarketStore::upsertCandles(const QString &symbol, const QString &interval, const QVector<Candle> &candles, QString *errorOut)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) return false;

    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO candles (symbol, interval, timestamp_ms, open, high, low, close, volume) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const auto &c : candles) {
        q.bindValue(0, symbol);
        q.bindValue(1, interval);
        q.bindValue(2, c.timestampMs);
        q.bindValue(3, c.open);
        q.bindValue(4, c.high);
        q.bindValue(5, c.low);
        q.bindValue(6, c.close);
        q.bindValue(7, c.volume);
        if (!q.exec()) {
            if (errorOut) *errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QVector<Candle> MarketStore::loadCandles(const QString &symbol, const QString &interval, int limit) const
{
    QVector<Candle> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT timestamp_ms, open, high, low, close, volume FROM candles WHERE symbol = ? AND interval = ? ORDER BY timestamp_ms ASC LIMIT ?"));
    q.addBindValue(symbol);
    q.addBindValue(interval);
    q.addBindValue(qBound(1, limit, 5000));
    if (q.exec()) {
        while (q.next()) {
            out.push_back({
                q.value(0).toLongLong(),
                q.value(1).toDouble(),
                q.value(2).toDouble(),
                q.value(3).toDouble(),
                q.value(4).toDouble(),
                q.value(5).toDouble(),
            });
        }
    }
    return out;
}

int MarketStore::addAlert(const AlertRule &rule, QString *errorOut)
{
    if (!m_open || rule.symbol.trimmed().isEmpty()) return -1;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO alerts (symbol, condition, threshold, enabled, cooldown_sec, last_triggered_utc) VALUES (?, ?, ?, ?, ?, ?)"));
    q.addBindValue(rule.symbol);
    q.addBindValue(rule.condition);
    q.addBindValue(rule.threshold);
    q.addBindValue(rule.enabled ? 1 : 0);
    q.addBindValue(qMax(10, rule.cooldownSec));
    q.addBindValue(rule.lastTriggeredUtc.isValid() ? rule.lastTriggeredUtc.toUTC().toString(Qt::ISODate) : QVariant(QMetaType::fromType<QString>()));
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return -1;
    }
    return q.lastInsertId().toInt();
}

QVector<AlertRule> MarketStore::loadAlerts() const
{
    QVector<AlertRule> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT id, symbol, condition, threshold, enabled, cooldown_sec, last_triggered_utc FROM alerts ORDER BY id ASC"))) {
        while (q.next()) {
            AlertRule r;
            r.id = q.value(0).toInt();
            r.symbol = q.value(1).toString();
            r.condition = q.value(2).toString();
            r.threshold = q.value(3).toDouble();
            r.enabled = q.value(4).toInt() != 0;
            r.cooldownSec = q.value(5).toInt();
            const QString ts = q.value(6).toString();
            if (!ts.isEmpty())
                r.lastTriggeredUtc = QDateTime::fromString(ts, Qt::ISODate);
            out.push_back(r);
        }
    }
    return out;
}

bool MarketStore::updateAlertLastTriggered(int alertId, const QDateTime &tsUtc, QString *errorOut)
{
    if (!m_open || alertId <= 0) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE alerts SET last_triggered_utc = ? WHERE id = ?"));
    q.addBindValue(tsUtc.toUTC().toString(Qt::ISODate));
    q.addBindValue(alertId);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool MarketStore::removeAlert(int alertId, QString *errorOut)
{
    if (!m_open || alertId <= 0) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM alerts WHERE id = ?"));
    q.addBindValue(alertId);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

int MarketStore::createPortfolio(const QString &name, const QString &baseCurrency, QString *errorOut)
{
    if (!m_open || name.trimmed().isEmpty()) return -1;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO portfolios (name, base_currency, created_at) VALUES (?, ?, ?)"));
    q.addBindValue(name.trimmed());
    q.addBindValue(baseCurrency.trimmed().isEmpty() ? QStringLiteral("USD") : baseCurrency.trimmed());
    q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return -1;
    }
    return q.lastInsertId().toInt();
}

QVector<Portfolio> MarketStore::loadPortfolios() const
{
    QVector<Portfolio> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT id, name, base_currency FROM portfolios ORDER BY id ASC"))) {
        while (q.next()) {
            out.push_back({q.value(0).toInt(), q.value(1).toString(), q.value(2).toString()});
        }
    }
    return out;
}

bool MarketStore::removePortfolio(int portfolioId, QString *errorOut)
{
    if (!m_open || portfolioId <= 0) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM portfolios WHERE id = ?"));
    q.addBindValue(portfolioId);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

int MarketStore::addPortfolioAsset(int portfolioId, const QString &symbol, double quantity, double avgCost, QString *errorOut)
{
    if (!m_open || portfolioId <= 0 || symbol.trimmed().isEmpty() || quantity <= 0.0) return -1;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT INTO portfolio_assets (portfolio_id, symbol, quantity, avg_cost) VALUES (?, ?, ?, ?)"));
    q.addBindValue(portfolioId);
    q.addBindValue(symbol.trimmed().toUpper());
    q.addBindValue(quantity);
    q.addBindValue(qMax(0.0, avgCost));
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return -1;
    }
    return q.lastInsertId().toInt();
}

QVector<PortfolioAsset> MarketStore::loadPortfolioAssets(int portfolioId) const
{
    QVector<PortfolioAsset> out;
    if (!m_open || portfolioId <= 0) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT id, portfolio_id, symbol, quantity, avg_cost FROM portfolio_assets WHERE portfolio_id = ? ORDER BY id ASC"));
    q.addBindValue(portfolioId);
    if (q.exec()) {
        while (q.next()) {
            out.push_back({q.value(0).toInt(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toDouble(), q.value(4).toDouble()});
        }
    }
    return out;
}

bool MarketStore::removePortfolioAsset(int assetId, QString *errorOut)
{
    if (!m_open || assetId <= 0) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM portfolio_assets WHERE id = ?"));
    q.addBindValue(assetId);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool MarketStore::saveDashboardLayout(const QString &layoutId, const QString &name, const QString &configJson, QString *errorOut)
{
    if (!m_open || layoutId.trimmed().isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO dashboard_layouts (layout_id, name, config_json, updated_at) VALUES (?, ?, ?, ?)"));
    q.addBindValue(layoutId.trimmed());
    q.addBindValue(name.trimmed().isEmpty() ? layoutId.trimmed() : name.trimmed());
    q.addBindValue(configJson);
    q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

QString MarketStore::loadDashboardLayoutJson(const QString &layoutId) const
{
    if (!m_open || layoutId.trimmed().isEmpty()) return {};
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT config_json FROM dashboard_layouts WHERE layout_id = ?"));
    q.addBindValue(layoutId.trimmed());
    if (q.exec() && q.next())
        return q.value(0).toString();
    return {};
}

bool MarketStore::upsertCatalogInstrument(const Instrument &inst, QString *errorOut)
{
    if (!m_open || inst.instrumentId.trimmed().isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO instrument_catalog (instrument_id, symbol, name, category, exchange, currency, provider_id, active) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(inst.instrumentId);
    q.addBindValue(inst.symbol);
    q.addBindValue(inst.name);
    q.addBindValue(inst.category);
    q.addBindValue(inst.exchange);
    q.addBindValue(inst.currency);
    q.addBindValue(inst.providerId);
    q.addBindValue(inst.active ? 1 : 0);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

bool MarketStore::deactivateCatalogInstrument(const QString &instrumentId, QString *errorOut)
{
    if (!m_open || instrumentId.trimmed().isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("UPDATE instrument_catalog SET active = 0 WHERE instrument_id = ?"));
    q.addBindValue(instrumentId);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

QVector<Instrument> MarketStore::loadCatalogInstruments(bool includeInactive) const
{
    QVector<Instrument> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    const QString sql = includeInactive
        ? QStringLiteral("SELECT instrument_id, symbol, name, category, exchange, currency, provider_id, active FROM instrument_catalog ORDER BY instrument_id ASC")
        : QStringLiteral("SELECT instrument_id, symbol, name, category, exchange, currency, provider_id, active FROM instrument_catalog WHERE active = 1 ORDER BY instrument_id ASC");
    if (q.exec(sql)) {
        while (q.next()) {
            out.push_back({
                q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                q.value(3).toString(), q.value(4).toString(), q.value(5).toString(),
                q.value(6).toString(), q.value(7).toInt() != 0, false,
            });
        }
    }
    return out;
}

bool MarketStore::upsertEconomicIndicator(const EconomicIndicator &ind, QString *errorOut)
{
    if (!m_open || ind.indicatorId.trimmed().isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO economic_indicators (indicator_id, name, country, value, unit, release_date, source, refresh_interval_sec) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(ind.indicatorId);
    q.addBindValue(ind.name);
    q.addBindValue(ind.country);
    q.addBindValue(ind.value);
    q.addBindValue(ind.unit);
    q.addBindValue(ind.releaseDate);
    q.addBindValue(ind.source);
    q.addBindValue(qMax(3600, ind.refreshIntervalSec)); // Never 15s polling for economic indicators
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

QVector<EconomicIndicator> MarketStore::loadEconomicIndicators() const
{
    QVector<EconomicIndicator> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT indicator_id, name, country, value, unit, release_date, source, refresh_interval_sec FROM economic_indicators ORDER BY indicator_id ASC"))) {
        while (q.next()) {
            out.push_back({
                q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                q.value(3).toDouble(), q.value(4).toString(), q.value(5).toString(),
                q.value(6).toString(), q.value(7).toInt(),
            });
        }
    }
    return out;
}

bool MarketStore::upsertNewsItems(const QVector<NewsItem> &items, QString *errorOut)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) return false;

    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO news_items (dedup_key, title, summary, source, url, published_utc, language, country, category, importance, is_demo) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const auto &it : items) {
        if (it.dedupKey.isEmpty() || it.title.isEmpty()) continue;
        q.bindValue(0, it.dedupKey);
        q.bindValue(1, it.title);
        q.bindValue(2, it.summary.isNull() ? QStringLiteral("") : it.summary);
        q.bindValue(3, it.source);
        q.bindValue(4, it.url);
        q.bindValue(5, it.publishedUtc.isValid() ? it.publishedUtc.toUTC().toString(Qt::ISODate) : QStringLiteral(""));
        q.bindValue(6, it.language);
        q.bindValue(7, it.country);
        q.bindValue(8, it.category);
        q.bindValue(9, it.importance);
        q.bindValue(10, it.isDemo ? 1 : 0);
        if (!q.exec()) {
            if (errorOut) *errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QVector<NewsItem> MarketStore::loadNewsItems(int limit) const
{
    QVector<NewsItem> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT dedup_key, title, summary, source, url, published_utc, language, country, category, importance, is_demo FROM news_items ORDER BY published_utc DESC LIMIT ?"));
    q.addBindValue(qBound(1, limit, 500));
    if (q.exec()) {
        while (q.next()) {
            NewsItem it;
            it.dedupKey = q.value(0).toString();
            it.title = q.value(1).toString();
            it.summary = q.value(2).toString();
            it.source = q.value(3).toString();
            it.url = q.value(4).toString();
            it.publishedUtc = QDateTime::fromString(q.value(5).toString(), Qt::ISODate);
            it.language = q.value(6).toString();
            it.country = q.value(7).toString();
            it.category = q.value(8).toString();
            it.importance = q.value(9).toString();
            it.isDemo = q.value(10).toInt() != 0;
            out.push_back(it);
        }
    }
    return out;
}

bool MarketStore::upsertCalendarEvents(const QVector<EconomicCalendarEvent> &events, QString *errorOut)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) return false;

    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO economic_calendar_events (event_id, title, country, language, category, scheduled_utc, timezone_id, importance, previous_val, forecast_val, actual_val, is_released, source, last_updated_utc, is_demo) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    for (const auto &ev : events) {
        if (ev.eventId.isEmpty() || ev.title.isEmpty()) continue;
        q.bindValue(0, ev.eventId);
        q.bindValue(1, ev.title);
        q.bindValue(2, ev.country);
        q.bindValue(3, ev.language);
        q.bindValue(4, ev.category);
        q.bindValue(5, ev.scheduledUtc.isValid() ? ev.scheduledUtc.toUTC().toString(Qt::ISODate) : QStringLiteral(""));
        q.bindValue(6, ev.timeZoneId);
        q.bindValue(7, ev.importance);
        q.bindValue(8, ev.previousValue);
        q.bindValue(9, ev.forecastValue);
        q.bindValue(10, ev.isReleased ? ev.actualValue : QStringLiteral(""));
        q.bindValue(11, ev.isReleased ? 1 : 0);
        q.bindValue(12, ev.source);
        q.bindValue(13, ev.lastUpdatedUtc.isValid() ? ev.lastUpdatedUtc.toUTC().toString(Qt::ISODate) : QStringLiteral(""));
        q.bindValue(14, ev.isDemo ? 1 : 0);
        if (!q.exec()) {
            if (errorOut) *errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

QVector<EconomicCalendarEvent> MarketStore::loadCalendarEvents(int limit) const
{
    QVector<EconomicCalendarEvent> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT event_id, title, country, language, category, scheduled_utc, timezone_id, importance, previous_val, forecast_val, actual_val, is_released, source, last_updated_utc, is_demo FROM economic_calendar_events ORDER BY scheduled_utc ASC LIMIT ?"));
    q.addBindValue(qBound(1, limit, 500));
    if (q.exec()) {
        while (q.next()) {
            EconomicCalendarEvent ev;
            ev.eventId = q.value(0).toString();
            ev.title = q.value(1).toString();
            ev.country = q.value(2).toString();
            ev.language = q.value(3).toString();
            ev.category = q.value(4).toString();
            ev.scheduledUtc = QDateTime::fromString(q.value(5).toString(), Qt::ISODate);
            ev.timeZoneId = q.value(6).toString();
            ev.importance = q.value(7).toString();
            ev.previousValue = q.value(8).toString();
            ev.forecastValue = q.value(9).toString();
            ev.actualValue = q.value(10).toString();
            ev.isReleased = q.value(11).toInt() != 0;
            ev.source = q.value(12).toString();
            ev.lastUpdatedUtc = QDateTime::fromString(q.value(13).toString(), Qt::ISODate);
            ev.isDemo = q.value(14).toInt() != 0;
            out.push_back(ev);
        }
    }
    return out;
}

int MarketStore::purgeDemoData(QString *errorOut)
{
    if (!m_open)
        return -1;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) {
        if (errorOut) *errorOut = db.lastError().text();
        return -1;
    }
    int totalRemoved = 0;
    const QStringList statements = {
        QStringLiteral("DELETE FROM quotes WHERE is_demo = 1 OR LOWER(provider_id) = 'demo' OR name LIKE '%(DEMO)%'"),
        QStringLiteral("DELETE FROM news_items WHERE is_demo = 1 OR source LIKE 'DEMO%'"),
        QStringLiteral("DELETE FROM economic_calendar_events WHERE is_demo = 1 OR source LIKE '%(DEMO)%'"),
        QStringLiteral("DELETE FROM providers WHERE LOWER(provider_id) = 'demo'"),
        QStringLiteral("DELETE FROM provider_capabilities WHERE LOWER(provider_id) = 'demo'"),
    };
    QSqlQuery q(db);
    for (const QString &sql : statements) {
        if (!q.exec(sql)) {
            if (errorOut) *errorOut = q.lastError().text();
            db.rollback();
            return -1;
        }
        if (q.numRowsAffected() > 0)
            totalRemoved += q.numRowsAffected();
    }
    if (!db.commit()) {
        if (errorOut) *errorOut = db.lastError().text();
        return -1;
    }
    return totalRemoved;
}

bool MarketStore::saveProviderQuotaState(const ProviderQuotaState &state)
{
    if (!m_open || state.providerId.trimmed().isEmpty())
        return false;
    QJsonObject obj;
    obj.insert(QStringLiteral("providerId"), state.providerId);
    obj.insert(QStringLiteral("minuteUsed"), state.minuteUsed);
    obj.insert(QStringLiteral("minuteLimit"), state.minuteLimit);
    obj.insert(QStringLiteral("dailyUsed"), state.dailyUsed);
    obj.insert(QStringLiteral("dailyLimit"), state.dailyLimit);
    obj.insert(QStringLiteral("dailyReserve"), state.dailyReserve);
    obj.insert(QStringLiteral("minuteResetUtc"), state.minuteResetUtc.isValid() ? state.minuteResetUtc.toUTC().toString(Qt::ISODate) : QString());
    obj.insert(QStringLiteral("dailyResetUtc"), state.dailyResetUtc.isValid() ? state.dailyResetUtc.toUTC().toString(Qt::ISODate) : QString());
    obj.insert(QStringLiteral("cooldownUntilUtc"), state.cooldownUntilUtc.isValid() ? state.cooldownUntilUtc.toUTC().toString(Qt::ISODate) : QString());
    obj.insert(QStringLiteral("quotaScope"), state.quotaScope);
    obj.insert(QStringLiteral("lastSuccessUtc"), state.lastSuccessUtc.isValid() ? state.lastSuccessUtc.toUTC().toString(Qt::ISODate) : QString());

    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO app_settings (key, value) VALUES (?, ?)"));
    q.addBindValue(QStringLiteral("quota_state_") + state.providerId);
    q.addBindValue(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    return q.exec();
}

ProviderQuotaState MarketStore::loadProviderQuotaState(const QString &providerId) const
{
    ProviderQuotaState st;
    st.providerId = providerId;
    if (!m_open || providerId.trimmed().isEmpty())
        return st;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT value FROM app_settings WHERE key = ?"));
    q.addBindValue(QStringLiteral("quota_state_") + providerId);
    if (q.exec() && q.next()) {
        const QJsonObject obj = QJsonDocument::fromJson(q.value(0).toString().toUtf8()).object();
        if (!obj.isEmpty()) {
            st.minuteUsed = obj.value(QStringLiteral("minuteUsed")).toInt(0);
            st.minuteLimit = obj.value(QStringLiteral("minuteLimit")).toInt(8);
            st.dailyUsed = obj.value(QStringLiteral("dailyUsed")).toInt(0);
            st.dailyLimit = obj.value(QStringLiteral("dailyLimit")).toInt(800);
            st.dailyReserve = obj.value(QStringLiteral("dailyReserve")).toInt(40);
            st.minuteResetUtc = QDateTime::fromString(obj.value(QStringLiteral("minuteResetUtc")).toString(), Qt::ISODate);
            st.dailyResetUtc = QDateTime::fromString(obj.value(QStringLiteral("dailyResetUtc")).toString(), Qt::ISODate);
            st.cooldownUntilUtc = QDateTime::fromString(obj.value(QStringLiteral("cooldownUntilUtc")).toString(), Qt::ISODate);
            st.quotaScope = obj.value(QStringLiteral("quotaScope")).toString();
            st.lastSuccessUtc = QDateTime::fromString(obj.value(QStringLiteral("lastSuccessUtc")).toString(), Qt::ISODate);
        }
    }
    return st;
}

bool MarketStore::integrityCheckOk() const
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    return q.exec(QStringLiteral("PRAGMA integrity_check;")) && q.next()
        && q.value(0).toString().compare(QStringLiteral("ok"), Qt::CaseInsensitive) == 0;
}

bool MarketStore::saveAppSettings(const AppSettings &s, QString *errorOut)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) return false;

    const QVector<QPair<QString, QString>> kvs = {
        {QStringLiteral("default_currency"), s.defaultCurrency.trimmed().isEmpty() ? QStringLiteral("USD") : s.defaultCurrency.trimmed()},
        {QStringLiteral("refresh_interval_sec"), QString::number(qBound(15, s.refreshIntervalSec, 3600))},
        {QStringLiteral("max_tracked_assets"), QString::number(qBound(5, s.maxTrackedAssets, 500))},
        {QStringLiteral("retention_price_days"), QString::number(qBound(1, s.retention.priceHistoryDays, 3650))},
        {QStringLiteral("retention_news_days"), QString::number(qBound(1, s.retention.newsDays, 3650))},
        {QStringLiteral("retention_calendar_days"), QString::number(qBound(1, s.retention.calendarDays, 3650))},
        {QStringLiteral("retention_economic_days"), QString::number(qBound(1, s.retention.economicIndicatorDays, 3650))},
        {QStringLiteral("auto_cleanup_enabled"), s.retention.autoCleanupEnabled ? QStringLiteral("1") : QStringLiteral("0")},
        {QStringLiteral("auto_backup_enabled"), s.autoBackupEnabled ? QStringLiteral("1") : QStringLiteral("0")},
        {QStringLiteral("auto_backup_interval_hours"), QString::number(qBound(1, s.autoBackupIntervalHours, 720))},
        {QStringLiteral("backup_directory"), s.backupDirectory.isNull() ? QStringLiteral("") : s.backupDirectory},
        {QStringLiteral("max_backup_count"), QString::number(qBound(1, s.maxBackupCount, 50))},
    };
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO app_settings (key, value) VALUES (?, ?)"));
    for (const auto &kv : kvs) {
        q.bindValue(0, kv.first);
        q.bindValue(1, kv.second);
        if (!q.exec()) {
            if (errorOut) *errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

AppSettings MarketStore::loadAppSettings() const
{
    AppSettings s;
    if (!m_open) return s;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    QHash<QString, QString> map;
    if (q.exec(QStringLiteral("SELECT key, value FROM app_settings"))) {
        while (q.next())
            map.insert(q.value(0).toString(), q.value(1).toString());
    }
    if (map.contains(QStringLiteral("default_currency"))) s.defaultCurrency = map.value(QStringLiteral("default_currency"));
    if (map.contains(QStringLiteral("refresh_interval_sec"))) s.refreshIntervalSec = qBound(15, map.value(QStringLiteral("refresh_interval_sec")).toInt(), 3600);
    if (map.contains(QStringLiteral("max_tracked_assets"))) s.maxTrackedAssets = qBound(5, map.value(QStringLiteral("max_tracked_assets")).toInt(), 500);
    if (map.contains(QStringLiteral("retention_price_days"))) s.retention.priceHistoryDays = qBound(1, map.value(QStringLiteral("retention_price_days")).toInt(), 3650);
    if (map.contains(QStringLiteral("retention_news_days"))) s.retention.newsDays = qBound(1, map.value(QStringLiteral("retention_news_days")).toInt(), 3650);
    if (map.contains(QStringLiteral("retention_calendar_days"))) s.retention.calendarDays = qBound(1, map.value(QStringLiteral("retention_calendar_days")).toInt(), 3650);
    if (map.contains(QStringLiteral("retention_economic_days"))) s.retention.economicIndicatorDays = qBound(1, map.value(QStringLiteral("retention_economic_days")).toInt(), 3650);
    if (map.contains(QStringLiteral("auto_cleanup_enabled"))) s.retention.autoCleanupEnabled = map.value(QStringLiteral("auto_cleanup_enabled")) == QStringLiteral("1");
    if (map.contains(QStringLiteral("auto_backup_enabled"))) s.autoBackupEnabled = map.value(QStringLiteral("auto_backup_enabled")) == QStringLiteral("1");
    if (map.contains(QStringLiteral("auto_backup_interval_hours"))) s.autoBackupIntervalHours = qBound(1, map.value(QStringLiteral("auto_backup_interval_hours")).toInt(), 720);
    if (map.contains(QStringLiteral("backup_directory"))) s.backupDirectory = map.value(QStringLiteral("backup_directory"));
    if (map.contains(QStringLiteral("max_backup_count"))) s.maxBackupCount = qBound(1, map.value(QStringLiteral("max_backup_count")).toInt(), 50);
    return s;
}

ArchiveStats MarketStore::archiveStats() const
{
    ArchiveStats st;
    if (!m_open) return st;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    auto countOf = [&](const QString &table) -> int {
        QSqlQuery q(db);
        if (q.exec(QStringLiteral("SELECT COUNT(*) FROM ") + table) && q.next())
            return q.value(0).toInt();
        return 0;
    };
    st.priceHistoryCount = countOf(QStringLiteral("price_history"));
    st.candlesCount = countOf(QStringLiteral("candles"));
    st.newsCount = countOf(QStringLiteral("news_items"));
    st.calendarCount = countOf(QStringLiteral("economic_calendar_events"));
    st.economicIndicatorsCount = countOf(QStringLiteral("economic_indicators"));
    if (m_dbPath != QStringLiteral(":memory:"))
        st.databaseSizeBytes = QFileInfo(m_dbPath).size();
    return st;
}

int MarketStore::applyRetentionPolicy(const RetentionPolicy &policy, const QDateTime &nowUtc, QString *errorOut)
{
    if (!m_open || !nowUtc.isValid()) return -1;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    if (!db.transaction()) {
        if (errorOut) *errorOut = db.lastError().text();
        return -1;
    }

    int removedTotal = 0;
    const QString priceCutoffIso = nowUtc.addDays(-qMax(1, policy.priceHistoryDays)).toUTC().toString(Qt::ISODate);
    const qint64 candleCutoffMs = nowUtc.addDays(-qMax(1, policy.priceHistoryDays)).toMSecsSinceEpoch();
    const QString newsCutoffIso = nowUtc.addDays(-qMax(1, policy.newsDays)).toUTC().toString(Qt::ISODate);
    const QString calCutoffIso = nowUtc.addDays(-qMax(1, policy.calendarDays)).toUTC().toString(Qt::ISODate);

    auto runDelete = [&](const QString &sql, const QVariant &cutoff) -> bool {
        QSqlQuery q(db);
        q.prepare(sql);
        q.addBindValue(cutoff);
        if (!q.exec()) {
            if (errorOut) *errorOut = q.lastError().text();
            return false;
        }
        removedTotal += qMax(0, q.numRowsAffected());
        return true;
    };

    // Never deletes from `quotes` (preserves last-known prices for offline mode).
    // Only deletes rows with non-empty valid timestamps older than cutoff.
    if (!runDelete(QStringLiteral("DELETE FROM price_history WHERE length(timestamp_utc) >= 10 AND timestamp_utc < ?"), priceCutoffIso)
        || !runDelete(QStringLiteral("DELETE FROM candles WHERE timestamp_ms > 0 AND timestamp_ms < ?"), candleCutoffMs)
        || !runDelete(QStringLiteral("DELETE FROM news_items WHERE length(published_utc) >= 10 AND published_utc < ?"), newsCutoffIso)
        || !runDelete(QStringLiteral("DELETE FROM economic_calendar_events WHERE length(scheduled_utc) >= 10 AND scheduled_utc < ?"), calCutoffIso)) {
        db.rollback();
        return -1;
    }

    if (!db.commit()) {
        if (errorOut) *errorOut = db.lastError().text();
        return -1;
    }
    return removedTotal;
}

bool MarketStore::recordBackupMetadata(const BackupRecord &rec, QString *errorOut)
{
    if (!m_open || rec.backupId.isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO backup_history (backup_id, file_path, created_utc, size_bytes, status) VALUES (?, ?, ?, ?, ?)"));
    q.addBindValue(rec.backupId);
    q.addBindValue(rec.filePath);
    q.addBindValue(rec.createdUtc.toUTC().toString(Qt::ISODate));
    q.addBindValue(rec.sizeBytes);
    q.addBindValue(rec.status);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

QVector<BackupRecord> MarketStore::loadBackupHistory() const
{
    QVector<BackupRecord> out;
    if (!m_open) return out;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT backup_id, file_path, created_utc, size_bytes, status FROM backup_history ORDER BY created_utc DESC"))) {
        while (q.next()) {
            out.push_back({
                q.value(0).toString(),
                q.value(1).toString(),
                QDateTime::fromString(q.value(2).toString(), Qt::ISODate),
                q.value(3).toLongLong(),
                q.value(4).toString(),
            });
        }
    }
    return out;
}

bool MarketStore::removeBackupMetadata(const QString &backupId, QString *errorOut)
{
    if (!m_open || backupId.isEmpty()) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM backup_history WHERE backup_id = ?"));
    q.addBindValue(backupId);
    if (!q.exec()) {
        if (errorOut) *errorOut = q.lastError().text();
        return false;
    }
    return true;
}

} // namespace Zethropol::LiveMarket

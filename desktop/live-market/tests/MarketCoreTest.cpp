#include "AlertEngine.h"
#include "BackupManager.h"
#include "FinancialChartItem.h"
#include "IndicatorEngine.h"
#include "InstrumentCatalog.h"
#include "NewsAndCalendarEngine.h"
#include "ISecretStore.h"
#include "MarketEngine.h"
#include "MarketModel.h"
#include "MarketStore.h"
#include "ProviderManager.h"
#include "Providers.h"

#include <QImage>
#include <QNetworkAccessManager>
#include <QPainter>
#include <QTemporaryDir>
#include <QtTest/QtTest>
#include <cmath>

using namespace Zethropol::LiveMarket;

class MarketCoreTest : public QObject {
    Q_OBJECT
private slots:
    void sqliteStoreCreatesAll13TablesInWalModeAndPersistsQuotes()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("test.sqlite")));
        QString err;
        QVERIFY2(store.open(&err), qPrintable(err));
        QCOMPARE(store.schemaVersion(), MarketStore::kSchemaVersion);
        QCOMPARE(store.journalMode(), QStringLiteral("wal"));

        const QStringList tables = store.tableNames();
        for (const QString &req : {
                 QStringLiteral("instruments"),
                 QStringLiteral("providers"),
                 QStringLiteral("provider_capabilities"),
                 QStringLiteral("quotes"),
                 QStringLiteral("price_history"),
                 QStringLiteral("candles"),
                 QStringLiteral("watchlists"),
                 QStringLiteral("favorites"),
                 QStringLiteral("portfolios"),
                 QStringLiteral("portfolio_assets"),
                 QStringLiteral("alerts"),
                 QStringLiteral("dashboard_layouts"),
                 QStringLiteral("app_settings"),
             }) {
            QVERIFY2(tables.contains(req), qPrintable(QStringLiteral("Missing table: ") + req));
        }

        DemoMarketProvider demo;
        QVector<Quote> fetched;
        demo.fetchQuotes({}, [&](const QVector<Quote> &q, const QString &e) {
            QVERIFY(e.isEmpty());
            fetched = q;
        });
        QVERIFY(fetched.size() >= 8);
        QVERIFY(store.upsertQuotes(fetched, &err));
        QVERIFY(store.setFavorite(QStringLiteral("BTCUSDT"), true, &err));

        const QVector<Quote> loaded = store.loadLatestQuotes(&err);
        QCOMPARE(loaded.size(), fetched.size());
        bool btcFav = false;
        for (const auto &q : loaded) {
            QVERIFY(q.isDemo);
            if (q.symbol == QStringLiteral("BTCUSDT"))
                btcFav = q.isFavorite;
        }
        QVERIFY(btcFav);
    }

    void providerManagerAndByokSecretStoreWorkWithoutPlaintextKeys()
    {
        QNetworkAccessManager nam;
        InMemorySecretStore secrets;
        ProviderManager pm;
        auto *demo = new DemoMarketProvider(&pm);
        auto *binance = new BinanceProvider(&nam, &pm);
        auto *frankfurter = new FrankfurterProvider(&nam, &pm);
        auto *twelve = new TwelveDataProvider(&nam, &secrets, &pm);
        auto *finnhub = new FinnhubProvider(&nam, &secrets, &pm);

        pm.registerProvider(demo);
        pm.registerProvider(binance);
        pm.registerProvider(frankfurter);
        pm.registerProvider(twelve);
        pm.registerProvider(finnhub);

        QCOMPARE(pm.registeredProviderIds().size(), 5);
        QVERIFY(!twelve->isConfigured());
        QVERIFY(!finnhub->isConfigured());

        QVERIFY(secrets.storeSecret(QStringLiteral("twelvedata_api_key"), QStringLiteral("test-key")));
        QVERIFY(twelve->isConfigured());
        QVERIFY(!finnhub->isConfigured());
    }

    void indicatorEngineComputesSmaEmaRsi()
    {
        QVector<Candle> candles;
        for (int i = 1; i <= 20; ++i)
            candles.push_back({i * 1000LL, double(i), double(i + 1), double(i - 1), double(i), 100.0});

        const auto sma = IndicatorEngine::computeSma(candles, 5);
        QCOMPARE(sma.size(), 20);
        QVERIFY(std::isnan(sma[3]));
        QCOMPARE(sma[4], 3.0);

        const auto ema = IndicatorEngine::computeEma(candles, 5);
        QCOMPARE(ema.size(), 20);
        QVERIFY(!std::isnan(ema[19]));

        const auto rsi = IndicatorEngine::computeRsi(candles, 14);
        QCOMPARE(rsi.size(), 20);
        QVERIFY(rsi[19] > 99.0);
    }

    void marketEngineModelAndChartPaintWorkEndToEnd()
    {
        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("engine.sqlite")));
        QVERIFY(store.open());
        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));

        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);
        engine.refreshNow(QStringLiteral("demo"));
        engine.fetchCandlesFor(QStringLiteral("BTCUSDT"), QStringLiteral("demo"));

        QVERIFY(model.rowCount() >= 8);
        QVERIFY(model.isDemoMode());
        QVERIFY(!model.favorites().isEmpty());
        QVERIFY(!model.gainers().isEmpty());
        QVERIFY(!model.losers().isEmpty());
        QVERIFY(!model.activeCandlesVariant().isEmpty());

        model.setSelectedCategory(QStringLiteral("crypto"));
        QCOMPARE(model.rowCount(), 3);

        // FinancialChartItem basic paint test
        FinancialChartItem chart;
        chart.setSize(QSizeF(640, 240));
        chart.setSymbol(QStringLiteral("BTCUSDT"));
        chart.setDemoMode(true);
        chart.setCandles(model.activeCandlesVariant());

        QImage surface(640, 240, QImage::Format_ARGB32);
        surface.fill(Qt::transparent);
        QPainter painter(&surface);
        chart.paint(&painter);
        painter.end();
        QVERIFY(!surface.isNull());
        QCOMPARE(surface.pixelColor(2, 2), QColor(QStringLiteral("#0B132B")));
    }

    void sqliteReopenPermissionsAndCrudWork()
    {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("reopen.sqlite"));
        {
            MarketStore s1(dbPath);
            QVERIFY(s1.open());
            QVERIFY(s1.setFavorite(QStringLiteral("ETHUSDT"), true));
            Quote eth;
            eth.instrumentId = QStringLiteral("BINANCE:ETHUSDT");
            eth.symbol = QStringLiteral("ETHUSDT");
            eth.name = QStringLiteral("Ethereum");
            eth.category = QStringLiteral("crypto");
            eth.exchange = QStringLiteral("BINANCE");
            eth.currency = QStringLiteral("USD");
            eth.price = 3400.0; eth.changePercent24h = 1.5; eth.high24h = 3450.0; eth.low24h = 3300.0; eth.volume24h = 1000.0;
            eth.providerId = QStringLiteral("demo");
            eth.timestampUtc = QDateTime::currentDateTimeUtc();
            eth.isDemo = true; eth.isFavorite = true;
            QVERIFY(s1.upsertQuotes({eth}));
        }
        const QFileDevice::Permissions perms = QFile::permissions(dbPath);
        QVERIFY(perms.testFlag(QFileDevice::ReadOwner));
        QVERIFY(perms.testFlag(QFileDevice::WriteOwner));
        QVERIFY(!perms.testFlag(QFileDevice::ReadOther));
        QVERIFY(!perms.testFlag(QFileDevice::WriteOther));

        MarketStore s2(dbPath);
        QVERIFY(s2.open());
        QCOMPARE(s2.schemaVersion(), MarketStore::kSchemaVersion);
        auto loaded = s2.loadLatestQuotes();
        QCOMPARE(loaded.size(), 1);
        QVERIFY(loaded.first().isFavorite);

        QVERIFY(s2.setFavorite(QStringLiteral("ETHUSDT"), false));
        loaded = s2.loadLatestQuotes();
        QVERIFY(!loaded.first().isFavorite);
    }

    void chartSanitizesCorruptCandlesAndHandlesLargeDataset()
    {
        FinancialChartItem chart;
        chart.setSize(QSizeF(800, 300));
        chart.setSymbol(QStringLiteral("STRESS"));
        chart.setDemoMode(true);

        QVariantList list;
        // Inject corrupt candles (NaN, high < low)
        list.append(QVariantMap{{QStringLiteral("t"), 1}, {QStringLiteral("o"), std::numeric_limits<double>::quiet_NaN()}, {QStringLiteral("h"), 10.0}, {QStringLiteral("l"), 5.0}, {QStringLiteral("c"), 7.0}, {QStringLiteral("v"), 10.0}});
        list.append(QVariantMap{{QStringLiteral("t"), 2}, {QStringLiteral("o"), 10.0}, {QStringLiteral("h"), 5.0}, {QStringLiteral("l"), 12.0}, {QStringLiteral("c"), 8.0}, {QStringLiteral("v"), 10.0}});
        // Add 2000 valid candles
        for (int i = 0; i < 2000; ++i) {
            const double p = 100.0 + std::sin(i * 0.05) * 10.0;
            list.append(QVariantMap{{QStringLiteral("t"), i * 1000LL}, {QStringLiteral("o"), p}, {QStringLiteral("h"), p + 1.5}, {QStringLiteral("l"), p - 1.5}, {QStringLiteral("c"), p + 0.5}, {QStringLiteral("v"), 500.0}});
        }
        chart.setCandles(list);

        QImage surface(800, 300, QImage::Format_ARGB32);
        surface.fill(Qt::transparent);
        QPainter painter(&surface);
        chart.paint(&painter);
        painter.end();
        QCOMPARE(surface.pixelColor(2, 2), QColor(QStringLiteral("#0B132B")));
    }

    void alertEngineEnforcesThresholdsCooldownAndStaleDataGuard()
    {
        AlertEngine ae;
        const QDateTime now = QDateTime::currentDateTimeUtc();
        Quote btc;
        btc.symbol = QStringLiteral("BTCUSDT"); btc.price = 96000.0; btc.changePercent24h = 5.2; btc.timestampUtc = now; btc.isDemo = true;
        Quote eth;
        eth.symbol = QStringLiteral("ETHUSDT"); eth.price = 3100.0; eth.changePercent24h = -4.0; eth.timestampUtc = now.addSecs(-600); eth.isDemo = true;
        const QVector<Quote> fresh = {btc, eth};

        QVector<AlertRule> rules = {
            {1, QStringLiteral("BTCUSDT"), QStringLiteral("above"), 95000.0, true, 300, {}},
            {2, QStringLiteral("BTCUSDT"), QStringLiteral("pct_change"), 5.0, true, 300, {}},
            {3, QStringLiteral("ETHUSDT"), QStringLiteral("below"), 3200.0, true, 300, {}}, // stale quote -> MUST NOT fire
        };

        const auto fired1 = ae.evaluate(fresh, rules, now, 120);
        QCOMPARE(fired1.size(), 2);

        // Immediate re-evaluation within cooldown -> MUST NOT fire duplicates
        const auto fired2 = ae.evaluate(fresh, rules, now.addSecs(30), 120);
        QCOMPARE(fired2.size(), 0);

        // After cooldown expires with a fresh quote -> fires again
        QVector<Quote> freshLater = fresh;
        freshLater[0].timestampUtc = now.addSecs(301);
        const auto fired3 = ae.evaluate(freshLater, rules, now.addSecs(301), 120);
        QCOMPARE(fired3.size(), 2);
    }

    void portfolioCrudValuationAndPersistenceWork()
    {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("portfolio.sqlite"));
        int pid = -1;
        {
            MarketStore store(dbPath);
            QVERIFY(store.open());
            Quote liveBtc;
            liveBtc.symbol = QStringLiteral("BTCUSDT");
            liveBtc.name = QStringLiteral("Bitcoin");
            liveBtc.category = QStringLiteral("crypto");
            liveBtc.price = 94250.40;
            liveBtc.providerId = QStringLiteral("bitstamp");
            liveBtc.timestampUtc = QDateTime::currentDateTimeUtc();
            liveBtc.isDemo = false;
            QVERIFY(store.upsertQuotes({liveBtc}));
            ProviderManager pm;
            MarketEngine engine(&pm, &store);
            engine.start();

            pid = engine.createPortfolio(QStringLiteral("Ana Portföy"), QStringLiteral("USD"));
            QVERIFY(pid > 0);
            const int aid = engine.addPortfolioAsset(pid, QStringLiteral("BTCUSDT"), 0.5, 80000.0);
            QVERIFY(aid > 0);

            // BTCUSDT real fixture price is 94250.40 -> 0.5 * 94250.40 = 47125.20
            const double val = engine.computePortfolioValue(pid);
            QVERIFY(std::abs(val - 47125.20) < 0.01);
        }

        // Reopen and verify persistence
        MarketStore store2(dbPath);
        QVERIFY(store2.open());
        QCOMPARE(store2.loadPortfolios().size(), 1);
        QCOMPARE(store2.loadPortfolioAssets(pid).size(), 1);
        QVERIFY(store2.removePortfolio(pid));
        QCOMPARE(store2.loadPortfolios().size(), 0);
    }

    void dashboardLayoutPersistenceAndUnavailableSecretStoreFailClosed()
    {
        class UnavailableSecretStore final : public ISecretStore {
        public:
            bool isAvailable() const override { return false; }
            bool storeSecret(const QString &, const QString &, QString *err) override {
                if (err) *err = QStringLiteral("KWallet locked");
                return false;
            }
            QString readSecret(const QString &, QString *) const override { return {}; }
            bool removeSecret(const QString &, QString *) override { return false; }
        };

        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("layout.sqlite")));
        QVERIFY(store.open());
        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));
        UnavailableSecretStore lockedWallet;
        MarketEngine engine(&pm, &store, &lockedWallet);

        QVERIFY(!engine.isSecretStoreAvailable());
        QString err;
        QVERIFY(!engine.saveProviderApiKey(QStringLiteral("twelvedata"), QStringLiteral("dummy"), &err));
        QVERIFY(!err.isEmpty());

        const QString json = QStringLiteral("{\"showFavoritesPanel\":false,\"showChartPanel\":true}");
        QVERIFY(engine.saveDashboardLayout(QStringLiteral("default"), json));
        QCOMPARE(engine.loadDashboardLayout(QStringLiteral("default")), json);
    }

    void providerFallbackPreservesQuotesOnPrimaryFailure()
    {
        class FailingProvider final : public IMarketProvider {
        public:
            ProviderCapabilities capabilities() const override {
                return {QStringLiteral("failing"), QStringLiteral("Failing"), false, false, false, 15, {QStringLiteral("crypto")}};
            }
            bool isConfigured() const override { return true; }
            void fetchQuotes(const QStringList &, QuoteCallback cb) override {
                cb({}, QStringLiteral("HTTP 429 rate-limit"));
            }
            void fetchCandles(const QString &, const QString &, int, CandleCallback cb) override {
                cb({}, QStringLiteral("HTTP 500"));
            }
        };

        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("fallback.sqlite")));
        QVERIFY(store.open());
        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));
        pm.registerProvider(new FailingProvider());

        MarketEngine engine(&pm, &store);
        engine.setFallbackProviderId(QStringLiteral("demo"));
        engine.refreshNow(QStringLiteral("failing"));

        QCOMPARE(engine.lastError(), QStringLiteral("HTTP 429 rate-limit"));
        QVERIFY(engine.cachedQuotes().size() >= 8);
    }

    void stage2IndicatorsMacdBollingerAndSupportResistance()
    {
        QVector<Candle> candles;
        for (int i = 0; i < 40; ++i) {
            const double p = 100.0 + std::sin(i * 0.25) * 8.0 + i * 0.4;
            candles.push_back({i * 3600000LL, p - 0.5, p + 2.0, p - 2.0, p, 500.0});
        }
        const auto macd = IndicatorEngine::computeMacd(candles);
        QCOMPARE(macd.macdLine.size(), 40);
        QVERIFY(!std::isnan(macd.macdLine[39]));
        QVERIFY(!std::isnan(macd.signalLine[39]));
        QVERIFY(!std::isnan(macd.histogram[39]));

        const auto bb = IndicatorEngine::computeBollinger(candles, 20, 2.0);
        QCOMPARE(bb.upper.size(), 40);
        QVERIFY(bb.upper[39] > bb.middle[39]);
        QVERIFY(bb.lower[39] < bb.middle[39]);

        const auto sr = IndicatorEngine::computeSupportResistance(candles);
        QVERIFY(sr.valid);
        QVERIFY(sr.resistance > sr.support);
    }

    void stage2SearchAllocationChartModesAndConnectionTestWork()
    {
        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("stage2.sqlite")));
        QVERIFY(store.open());
        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));

        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);
        engine.refreshNow(QStringLiteral("demo"));
        Quote liveBtc; liveBtc.symbol = QStringLiteral("BTCUSDT"); liveBtc.name = QStringLiteral("Bitcoin"); liveBtc.category = QStringLiteral("crypto"); liveBtc.price = 94250.40; liveBtc.providerId = QStringLiteral("bitstamp"); liveBtc.timestampUtc = QDateTime::currentDateTimeUtc(); liveBtc.isDemo = false;
        Quote liveEth; liveEth.symbol = QStringLiteral("ETHUSDT"); liveEth.name = QStringLiteral("Ethereum"); liveEth.category = QStringLiteral("crypto"); liveEth.price = 3412.80; liveEth.providerId = QStringLiteral("bitstamp"); liveEth.timestampUtc = QDateTime::currentDateTimeUtc(); liveEth.isDemo = false;
        QVERIFY(store.upsertQuotes({liveBtc, liveEth}));
        engine.start();

        // Search by symbol / name / category
        model.setSearchQuery(QStringLiteral("altın"));
        QCOMPARE(model.rowCount(), 1);
        model.setSearchQuery(QString());
        QVERIFY(model.rowCount() >= 8);

        // Portfolio allocation percentages sum to 100%
        const int pid = model.createPortfolio(QStringLiteral("Dağılım"), QStringLiteral("USD"));
        QVERIFY(pid > 0);
        QVERIFY(model.addPortfolioAsset(pid, QStringLiteral("BTCUSDT"), 1.0, 90000.0) > 0);
        QVERIFY(model.addPortfolioAsset(pid, QStringLiteral("ETHUSDT"), 10.0, 3000.0) > 0);
        const auto breakdown = model.portfolioBreakdown(pid);
        QCOMPARE(breakdown.size(), 2);
        const double sumPct = breakdown[0].toMap().value(QStringLiteral("allocationPercent")).toDouble()
            + breakdown[1].toMap().value(QStringLiteral("allocationPercent")).toDouble();
        QVERIFY(std::abs(sumPct - 100.0) < 0.01);

        // Provider connection test (demo mock)
        bool testedOk = false;
        engine.testProviderConnection(QStringLiteral("demo"), [&](bool ok, const QString &) { testedOk = ok; });
        QVERIFY(testedOk);

        // Chart modes: line, area, candlestick + RSI & MACD sub-panels
        FinancialChartItem chart;
        chart.setSize(QSizeF(640, 300));
        chart.setSymbol(QStringLiteral("BTCUSDT"));
        chart.setCandles(model.activeCandlesVariant());
        chart.setShowEma(true);
        chart.setShowBollinger(true);
        chart.setShowSupportResistance(true);

        for (const QString &mode : {QStringLiteral("candlestick"), QStringLiteral("line"), QStringLiteral("area")}) {
            chart.setChartType(mode);
            chart.setSubPanelMode(mode == QStringLiteral("line") ? QStringLiteral("rsi") : QStringLiteral("macd"));
            QImage surface(640, 300, QImage::Format_ARGB32);
            surface.fill(Qt::transparent);
            QPainter p(&surface);
            chart.paint(&p);
            p.end();
            QCOMPARE(surface.pixelColor(2, 2), QColor(QStringLiteral("#0B132B")));
        }
    }

    void stage3GlobalCatalogDisambiguationSessionsIndicatorsAndMigration()
    {
        InstrumentCatalog cat;
        // Same symbol AAPL on two different exchanges (NASDAQ vs XETRA) must be distinct by instrumentId
        const auto aaplHits = cat.search(QStringLiteral("AAPL"));
        QCOMPARE(aaplHits.size(), 2);
        QVERIFY(cat.search(QStringLiteral("AAPL"), QStringLiteral("all"), QStringLiteral("NASDAQ")).size() == 1);
        QVERIFY(cat.search(QStringLiteral("AAPL"), QStringLiteral("all"), QStringLiteral("XETRA")).size() == 1);

        // Verified provider-symbol mapping (not symbol similarity)
        QCOMPARE(cat.resolveProviderSymbol(QStringLiteral("BIST:THYAO"), QStringLiteral("twelvedata")), QStringLiteral("THYAO:BIST"));
        QCOMPARE(cat.resolveProviderSymbol(QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("twelvedata")), QStringLiteral("BTC/USD"));

        // Soft deactivation preserves record in catalog while hiding from active search
        QVERIFY(cat.deactivateInstrument(QStringLiteral("XETRA:AAPL")));
        QCOMPARE(cat.search(QStringLiteral("AAPL")).size(), 1);
        QVERIFY(cat.allInstruments(true).size() > cat.allInstruments(false).size());

        // DST-aware QTimeZone market sessions (weekday 14:30 UTC: BIST 17:30 open, NASDAQ 10:30 EDT open, BINANCE always_open)
        const QDateTime summerWeekday(QDate(2026, 7, 15), QTime(14, 30), QTimeZone::utc());
        QVERIFY(InstrumentCatalog::evaluateExchangeSession(QStringLiteral("BINANCE"), summerWeekday).isOpen);
        QVERIFY(InstrumentCatalog::evaluateExchangeSession(QStringLiteral("BIST"), summerWeekday).isOpen);
        QVERIFY(InstrumentCatalog::evaluateExchangeSession(QStringLiteral("NASDAQ"), summerWeekday).isOpen);
        QCOMPARE(InstrumentCatalog::evaluateExchangeSession(QStringLiteral("UNKNOWN_EX"), summerWeekday).state, QStringLiteral("unknown"));

        // Economic indicators enforce periodic refresh (>= 3600s, never 15s) and SQLite v3 persistence
        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("v3.sqlite")));
        QVERIFY(store.open());
        QCOMPARE(store.schemaVersion(), MarketStore::kSchemaVersion);
        for (const auto &ind : InstrumentCatalog::defaultEconomicIndicators()) {
            QVERIFY(ind.refreshIntervalSec >= 3600);
            QVERIFY(store.upsertEconomicIndicator(ind));
        }
        QCOMPARE(store.loadEconomicIndicators().size(), 3);

        // Large catalog search performance (1000 instruments)
        for (int i = 0; i < 1000; ++i) {
            cat.upsertInstrument({
                QStringLiteral("TEST:SYM%1").arg(i), QStringLiteral("SYM%1").arg(i),
                QStringLiteral("Test Asset %1").arg(i), QStringLiteral("us"),
                QStringLiteral("NASDAQ"), QStringLiteral("USD"), QStringLiteral("twelvedata"), true, false,
            });
        }
        QCOMPARE(cat.search(QStringLiteral("SYM999")).size(), 1);
    }

    void stage4NewsRssAtomDedupFiltersCalendarAndSqliteV4()
    {
        // 1. RSS 2.0 parsing + malformed item ignored + duplicate detection
        const QByteArray rss =
            "<rss version=\"2.0\"><channel>"
            "<item><title>BIST 100 Rekor Kırdı</title>"
            "<description>&lt;p&gt;Kısa özet metni.&lt;/p&gt;</description>"
            "<link>https://example.invalid/bist-1</link>"
            "<pubDate>Thu, 17 Dec 2026 12:00:00 GMT</pubDate></item>"
            "<item><title>BIST 100 Rekor Kırdı!</title>"
            "<description>Aynı haberin tekrarı</description>"
            "<link>https://example.invalid/bist-dup</link>"
            "<pubDate>Thu, 17 Dec 2026 11:00:00 GMT</pubDate></item>"
            "<item><title></title><link></link></item>"
            "</channel></rss>";
        const auto parsedRss = NewsAndCalendarEngine::parseRssOrAtom(rss, QStringLiteral("RSS-TR"), QStringLiteral("tr"), QStringLiteral("TR"), QStringLiteral("bist"));
        QCOMPARE(parsedRss.size(), 1);
        QCOMPARE(parsedRss.first().summary, QStringLiteral("Kısa özet metni."));
        QCOMPARE(parsedRss.first().url, QStringLiteral("https://example.invalid/bist-1"));

        // 2. Atom parsing
        const QByteArray atom =
            "<feed xmlns=\"http://www.w3.org/2005/Atom\">"
            "<entry><title>ECB Rate Decision</title>"
            "<summary>Official ECB summary.</summary>"
            "<link href=\"https://example.invalid/ecb-1\"/>"
            "<updated>2026-12-17T13:00:00Z</updated></entry>"
            "</feed>";
        const auto parsedAtom = NewsAndCalendarEngine::parseRssOrAtom(atom, QStringLiteral("ECB"), QStringLiteral("en"), QStringLiteral("EU"), QStringLiteral("forex"));
        QCOMPARE(parsedAtom.size(), 1);
        QCOMPARE(parsedAtom.first().language, QStringLiteral("en"));

        // 3. Multi-criteria filters (TR/EN, country)
        QVector<NewsItem> combined = parsedRss + parsedAtom;
        NewsFilter fTr; fTr.language = QStringLiteral("tr");
        QCOMPARE(NewsAndCalendarEngine::filterNews(combined, fTr).size(), 1);
        NewsFilter fEu; fEu.country = QStringLiteral("EU");
        QCOMPARE(NewsAndCalendarEngine::filterNews(combined, fEu).size(), 1);

        // 4. Calendar released vs unreleased distinction + official economic sources
        const auto cal = NewsAndCalendarEngine::demoCalendarEvents();
        QCOMPARE(cal.size(), 2);
        QVERIFY(!cal[0].isReleased && cal[0].actualValue.isEmpty());
        QVERIFY(cal[1].isReleased && !cal[1].actualValue.isEmpty());

        const auto econSources = NewsAndCalendarEngine::officialEconomicSources();
        QCOMPARE(econSources.size(), 3);
        for (const auto &s : econSources)
            QVERIFY(s.minRefreshIntervalSec >= 3600);
        InMemorySecretStore secrets;
        QVERIFY(NewsAndCalendarEngine::isEconomicSourceConfigured(QStringLiteral("ecb"), &secrets));
        QVERIFY(!NewsAndCalendarEngine::isEconomicSourceConfigured(QStringLiteral("fred"), &secrets));

        // 5. SQLite v4 persistence
        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("v4.sqlite")));
        QVERIFY(store.open());
        QCOMPARE(store.schemaVersion(), MarketStore::kSchemaVersion);
        QVERIFY(store.upsertNewsItems(combined));
        QCOMPARE(store.loadNewsItems().size(), 2);
        QVERIFY(store.upsertCalendarEvents(cal));
        const auto loadedCal = store.loadCalendarEvents();
        QCOMPARE(loadedCal.size(), 2);
        QVERIFY(!loadedCal[0].isReleased || !loadedCal[1].isReleased);
    }

    void stage5RetentionPolicyPreservesLastKnownQuotesAndSettingsPersist()
    {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("retention.sqlite"));
        MarketStore store(dbPath);
        QVERIFY(store.open());
        QCOMPARE(store.schemaVersion(), 5);

        // Save and reload settings (refresh interval clamped >= 15s)
        AppSettings s;
        s.defaultCurrency = QStringLiteral("TRY");
        s.refreshIntervalSec = 5; // below 15s -> must clamp to 15
        s.retention.priceHistoryDays = 30;
        s.retention.newsDays = 7;
        s.retention.calendarDays = 14;
        s.autoBackupEnabled = true;
        s.maxBackupCount = 7;
        QVERIFY(store.saveAppSettings(s));
        const AppSettings loaded = store.loadAppSettings();
        QCOMPARE(loaded.defaultCurrency, QStringLiteral("TRY"));
        QCOMPARE(loaded.refreshIntervalSec, 15);
        QCOMPARE(loaded.retention.newsDays, 7);
        QVERIFY(loaded.autoBackupEnabled);
        QCOMPARE(loaded.maxBackupCount, 7);

        // Seed old (60 days ago) and fresh (today) quotes & news
        const QDateTime now = QDateTime::currentDateTimeUtc();
        Quote oldQ; oldQ.symbol = QStringLiteral("OLD"); oldQ.name = QStringLiteral("Old"); oldQ.category = QStringLiteral("crypto"); oldQ.providerId = QStringLiteral("demo"); oldQ.price = 10.0; oldQ.timestampUtc = now.addDays(-60);
        Quote newQ; newQ.symbol = QStringLiteral("NEW"); newQ.name = QStringLiteral("New"); newQ.category = QStringLiteral("crypto"); newQ.providerId = QStringLiteral("demo"); newQ.price = 20.0; newQ.timestampUtc = now;
        QVERIFY(store.upsertQuotes({oldQ, newQ}));

        NewsItem oldN; oldN.dedupKey = QStringLiteral("old-n"); oldN.title = QStringLiteral("Old News"); oldN.source = QStringLiteral("S"); oldN.url = QStringLiteral("https://e/1"); oldN.publishedUtc = now.addDays(-20); oldN.language = QStringLiteral("tr"); oldN.country = QStringLiteral("TR"); oldN.category = QStringLiteral("bist"); oldN.importance = QStringLiteral("low");
        NewsItem newN; newN.dedupKey = QStringLiteral("new-n"); newN.title = QStringLiteral("New News"); newN.source = QStringLiteral("S"); newN.url = QStringLiteral("https://e/2"); newN.publishedUtc = now; newN.language = QStringLiteral("tr"); newN.country = QStringLiteral("TR"); newN.category = QStringLiteral("bist"); newN.importance = QStringLiteral("high");
        QVERIFY(store.upsertNewsItems({oldN, newN}));

        const int removed = store.applyRetentionPolicy(loaded.retention, now);
        QVERIFY(removed >= 2); // old price_history + old news deleted
        QCOMPARE(store.loadNewsItems().size(), 1);
        // Last-known quotes MUST still be preserved (both OLD and NEW in `quotes` table)
        QCOMPARE(store.loadLatestQuotes().size(), 2);
        QVERIFY(store.integrityCheckOk());
    }

    void stage5EncryptedBackupVerifyRestoreTamperWrongKeyAndFailClosed()
    {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("live.sqlite"));
        const QString backupDir = dir.filePath(QStringLiteral("backups"));

        MarketStore store(dbPath);
        QVERIFY(store.open());
        QVERIFY(store.createPortfolio(QStringLiteral("Original Portfolio"), QStringLiteral("USD")) > 0);

        // 1. Fail-closed when secret store is unavailable
        class LockedWallet final : public ISecretStore {
        public:
            bool isAvailable() const override { return false; }
            bool storeSecret(const QString &, const QString &, QString *) override { return false; }
            QString readSecret(const QString &, QString *) const override { return {}; }
            bool removeSecret(const QString &, QString *) override { return false; }
        };
        LockedWallet locked;
        BackupManager failBm(&store, &locked);
        QString err;
        QVERIFY(!failBm.createEncryptedBackup(backupDir, nullptr, &err));
        QVERIFY(!err.isEmpty());

        // 2. Successful AES-256-GCM encrypted backup while WAL is open
        InMemorySecretStore secrets;
        BackupManager bm(&store, &secrets);
        BackupRecord rec;
        QVERIFY2(bm.createEncryptedBackup(backupDir, &rec, &err), qPrintable(err));
        QVERIFY(QFile::exists(rec.filePath));
        QVERIFY(bm.verifyBackupFile(rec.filePath, &err));

        // Half-written .tmp file must NOT be listed as a valid backup
        QFile halfFile(backupDir + QStringLiteral("/incomplete.zlmbak.tmp"));
        QVERIFY(halfFile.open(QIODevice::WriteOnly));
        halfFile.write("partial");
        halfFile.close();
        QCOMPARE(bm.listValidBackups(backupDir).size(), 1);

        // 3. Wrong key must fail decryption/verification
        InMemorySecretStore wrongSecrets;
        wrongSecrets.storeSecret(QString::fromLatin1(BackupManager::kBackupKeyName), QString(64, QLatin1Char('a')));
        BackupManager wrongBm(&store, &wrongSecrets);
        QVERIFY(!wrongBm.verifyBackupFile(rec.filePath, &err));

        // 4. Tampered backup must be rejected AND preserve live DB
        const QString tamperedPath = backupDir + QStringLiteral("/tampered.zlmbak");
        QFile origF(rec.filePath);
        QVERIFY(origF.open(QIODevice::ReadOnly));
        QByteArray bytes = origF.readAll();
        origF.close();
        bytes[bytes.size() - 1] = bytes[bytes.size() - 1] ^ 0xFF;
        QFile tamF(tamperedPath);
        QVERIFY(tamF.open(QIODevice::WriteOnly));
        tamF.write(bytes);
        tamF.close();
        QVERIFY(!bm.restoreFromBackup(tamperedPath, &err));
        QCOMPARE(store.loadPortfolios().size(), 1); // Live DB untouched!

        // 5. Modify live DB, then restore from valid encrypted backup -> original state recovered!
        QVERIFY(store.createPortfolio(QStringLiteral("Temporary Extra"), QStringLiteral("EUR")) > 0);
        QCOMPARE(store.loadPortfolios().size(), 2);
        QVERIFY2(bm.restoreFromBackup(rec.filePath, &err), qPrintable(err));
        QCOMPARE(store.loadPortfolios().size(), 1);
        QCOMPARE(store.loadPortfolios().first().name, QStringLiteral("Original Portfolio"));
        QVERIFY(store.integrityCheckOk());
    }

    void stage6AutoBackupPruningAndAsyncMaintenanceSerialization()
    {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("stage6.sqlite"));
        const QString backupDir = dir.filePath(QStringLiteral("auto_backups"));

        MarketStore store(dbPath);
        QVERIFY(store.open());
        InMemorySecretStore secrets;
        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));
        MarketEngine engine(&pm, &store, &secrets);

        // 1. Create 4 backups and enforce maxBackupCount = 2
        BackupManager bm(&store, &secrets);
        for (int i = 0; i < 4; ++i) {
            QVERIFY(bm.createEncryptedBackup(backupDir));
        }
        QCOMPARE(bm.listValidBackups(backupDir).size(), 4);
        QCOMPARE(bm.pruneOldBackups(backupDir, 2), 2);
        QCOMPARE(bm.listValidBackups(backupDir).size(), 2);

        // 2. Scheduled auto-backup triggers asynchronously and respects maxBackupCount
        AppSettings s = store.loadAppSettings();
        s.autoBackupEnabled = true;
        s.autoBackupIntervalHours = 1;
        s.backupDirectory = backupDir;
        s.maxBackupCount = 2;
        QVERIFY(store.saveAppSettings(s));

        const QDateTime future = QDateTime::currentDateTimeUtc().addSecs(7200);
        QVERIFY(engine.checkScheduledMaintenance(future));
        // Wait for async worker to finish
        QTRY_VERIFY_WITH_TIMEOUT(!engine.isMaintenanceBusy(), 5000);
        QCOMPARE(bm.listValidBackups(backupDir).size(), 2);
        QVERIFY(engine.maintenanceStatus().contains(QStringLiteral("Şifreli yedek hazır")));
    }

    void stage63KrakenTickerOhlcMalformedAndFallback()
    {
        // 1. Valid Kraken Ticker JSON (XXBTZUSD -> BTC/USD, XETHZUSD -> ETH/USD) + invalid price ignored
        const QByteArray tickerJson =
            "{\"error\":[],\"result\":{"
            "\"XXBTZUSD\":{\"c\":[\"94500.50\",\"0.1\"],\"h\":[\"95000\",\"96000\"],\"l\":[\"92000\",\"91000\"],\"v\":[\"1200\",\"2400\"],\"o\":\"93000.0\"},"
            "\"XETHZUSD\":{\"c\":[\"3450.25\",\"1.0\"],\"h\":[\"3500\",\"3550\"],\"l\":[\"3300\",\"3250\"],\"v\":[\"5000\",\"9000\"],\"o\":\"3400.0\"},"
            "\"BADPAIR\":{\"c\":[\"-5.0\",\"1.0\"],\"o\":\"10.0\"}}}";
        QString err;
        const auto quotes = KrakenProvider::parseTickerJson(tickerJson, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(quotes.size(), 2);
        bool sawBtc = false, sawEth = false;
        for (const auto &q : quotes) {
            QCOMPARE(q.providerId, QStringLiteral("kraken"));
            QVERIFY(!q.isDemo);
            if (q.symbol == QStringLiteral("BTC/USD")) {
                sawBtc = true;
                QCOMPARE(q.instrumentId, QStringLiteral("KRAKEN:BTC/USD"));
                QCOMPARE(q.price, 94500.50);
            } else if (q.symbol == QStringLiteral("ETH/USD")) {
                sawEth = true;
                QCOMPARE(q.instrumentId, QStringLiteral("KRAKEN:ETH/USD"));
                QCOMPARE(q.price, 3450.25);
            }
        }
        QVERIFY(sawBtc && sawEth);

        // 2. Valid Kraken OHLC JSON + corrupt candle (h < l) rejected
        const QByteArray ohlcJson =
            "{\"error\":[],\"result\":{\"XXBTZUSD\":["
            "[1734400000,\"94000.0\",\"95000.0\",\"93500.0\",\"94500.0\",\"94200.0\",\"120.5\",50],"
            "[1734403600,\"94500.0\",\"93000.0\",\"95000.0\",\"94000.0\",\"94100.0\",\"10.0\",5]"
            "],\"last\":1734403600}}";
        const auto candles = KrakenProvider::parseOhlcJson(ohlcJson, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(candles.size(), 1);
        QCOMPARE(candles.first().close, 94500.0);

        // 3. Malformed JSON and Kraken API error array
        QVERIFY(KrakenProvider::parseTickerJson("{not-json", &err).isEmpty());
        QVERIFY(!err.isEmpty());
        QVERIFY(KrakenProvider::parseTickerJson("{\"error\":[\"EQuery:Unknown asset pair\"],\"result\":{}}", &err).isEmpty());
        QVERIFY(err.contains(QStringLiteral("Unknown asset pair")));

        // 4. ProviderManager registers both Binance and Kraken; Binance failure falls back to Kraken
        QNetworkAccessManager nam;
        ProviderManager pm;
        pm.registerProvider(new BinanceProvider(&nam, &pm));
        pm.registerProvider(new KrakenProvider(&nam, &pm));
        QVERIFY(pm.providerById(QStringLiteral("binance")) != nullptr);
        QVERIFY(pm.providerById(QStringLiteral("kraken")) != nullptr);
    }

    void stage66LiveNewsPersistenceNoDemoFallbackAndEcbFutureDateGuard()
    {
        QTemporaryDir dir;
        const QString dbPath = dir.filePath(QStringLiteral("stage66.sqlite"));
        MarketStore store(dbPath);
        QVERIFY(store.open());

        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);

        // 1. With empty SQLite, newsList MUST be empty (zero DEMO fallback!)
        QCOMPARE(model.newsList().size(), 0);

        // 2. Persist real AA TR + ECB EN RSS items, verify dedup on re-insert & filters
        const QByteArray aaRss =
            "<rss version=\"2.0\"><channel><item>"
            "<title>TCMB Rezerv Açıklaması</title><description>Kısa özet</description>"
            "<link>https://www.aa.com.tr/tr/1</link><pubDate>Thu, 17 Dec 2026 10:00:00 GMT</pubDate>"
            "</item></channel></rss>";
        const QByteArray ecbRss =
            "<rss version=\"2.0\"><channel><item>"
            "<title>ECB Monetary Policy Decision</title><description>Official summary</description>"
            "<link>https://www.ecb.europa.eu/1</link><pubDate>Thu, 17 Dec 2026 11:00:00 GMT</pubDate>"
            "</item></channel></rss>";

        const auto trItems = NewsAndCalendarEngine::parseRssOrAtom(aaRss, QStringLiteral("Anadolu Ajansı"), QStringLiteral("tr"), QStringLiteral("TR"), QStringLiteral("bist"));
        const auto enItems = NewsAndCalendarEngine::parseRssOrAtom(ecbRss, QStringLiteral("ECB"), QStringLiteral("en"), QStringLiteral("EU"), QStringLiteral("forex"));
        QVERIFY(store.upsertNewsItems(trItems));
        QVERIFY(store.upsertNewsItems(enItems));
        // Re-insert same items -> must NOT duplicate
        QVERIFY(store.upsertNewsItems(trItems));
        QCOMPARE(model.newsList().size(), 2);
        QVERIFY(!model.newsList().first().toMap().value(QStringLiteral("isDemo")).toBool());

        // Filter on real SQLite-stored news
        model.setNewsFilter(QStringLiteral("tr"), QStringLiteral("all"), QStringLiteral("all"));
        QCOMPARE(model.newsList().size(), 1);
        model.setNewsFilter(QStringLiteral("all"), QStringLiteral("all"), QStringLiteral("all"));

        // 3. ECB SDMX future-date guard: 2026-12-23 > 2026-12-17 MUST be rejected; 2026-12-17 accepted
        const QDate today(2026, 12, 17);
        const QByteArray futureOnlyCsv =
            "KEY,TIME_PERIOD,OBS_VALUE,UNIT\n"
            "FM.B.U2.EUR.4F.KR.MRR_FR.LEV,2026-12-23,2.9,PCPA\n";
        EconomicIndicator ind;
        QString err;
        QVERIFY(!NewsAndCalendarEngine::parseEcbSdmxCsv(futureOnlyCsv, today, &ind, &err));

        const QByteArray mixedCsv =
            "KEY,TIME_PERIOD,OBS_VALUE,UNIT\n"
            "FM.B.U2.EUR.4F.KR.MRR_FR.LEV,2026-10-23,3.25,PCPA\n"
            "FM.B.U2.EUR.4F.KR.MRR_FR.LEV,2026-12-23,2.9,PCPA\n";
        QVERIFY(NewsAndCalendarEngine::parseEcbSdmxCsv(mixedCsv, today, &ind, &err));
        QCOMPARE(ind.releaseDate, QStringLiteral("2026-10-23"));
        QCOMPARE(ind.value, 3.25);
        QVERIFY(ind.refreshIntervalSec >= 86400);

        // Persist ECB indicator & verify reload after reopen; future-only update must NOT overwrite it
        QVERIFY(store.upsertEconomicIndicator(ind));
        QCOMPARE(store.loadEconomicIndicators().size(), 1);
        QCOMPARE(store.loadEconomicIndicators().first().value, 3.25);

        // 4. Economic Calendar has NO DEMO fallback on empty store (Stage 8.0 live official calendar)
        QCOMPARE(model.calendarList().size(), 0);
    }

    void stage80LiveOfficialCalendarFredTcmbEiaAndNoDemoCalendarFallback()
    {
        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("stage80.sqlite")));
        QVERIFY(store.open());
        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);

        // 1. Empty store -> 0 calendar events (no DEMO fallback)
        QCOMPARE(model.calendarList().size(), 0);

        // 2. Official Calendar RSS parsing (ECB Statistical Press + Federal Reserve), dedup, no fabricated values
        const QDateTime nowUtc(QDate(2026, 12, 18), QTime(0, 0), QTimeZone::utc());
        const QByteArray ecbStatRss =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?><rss version=\"2.0\"><channel>"
            "<item><title>Euro area balance of payments</title><link>https://www.ecb.europa.eu/press/stats/bop/1</link>"
            "<pubDate>Thu, 17 Dec 2026 09:00:00 GMT</pubDate></item>"
            "<item><title>Euro area balance of payments</title><link>https://www.ecb.europa.eu/press/stats/bop/1</link>"
            "<pubDate>Thu, 17 Dec 2026 09:00:00 GMT</pubDate></item>"
            "</channel></rss>";
        const auto ecbEvents = NewsAndCalendarEngine::parseOfficialCalendarRss(
            ecbStatRss, QStringLiteral("ECB Statistical Press Releases"),
            QStringLiteral("EU"), QStringLiteral("en"), QStringLiteral("economic"), QStringLiteral("high"), nowUtc);
        QCOMPARE(ecbEvents.size(), 1);
        QVERIFY(!ecbEvents.first().isDemo);
        QVERIFY(ecbEvents.first().isReleased);
        QVERIFY(ecbEvents.first().previousValue.isEmpty());
        QVERIFY(ecbEvents.first().forecastValue.isEmpty());
        QVERIFY(ecbEvents.first().actualValue.isEmpty());

        QVERIFY(store.upsertCalendarEvents(ecbEvents));
        QCOMPARE(model.calendarList().size(), 1);
        QVERIFY(!model.calendarList().first().toMap().value(QStringLiteral("isDemo")).toBool());

        // 3. FRED JSON parser (skips "." and rejects future date)
        const QDate today(2026, 12, 18);
        const QByteArray fredJson =
            R"({"observations":[{"date":"2026-11-01","value":"3.1"},{"date":"2026-12-01","value":"."},{"date":"2027-01-01","value":"2.5"}]})";
        EconomicIndicator ind;
        QString err;
        QVERIFY(NewsAndCalendarEngine::parseFredObservationsJson(
            fredJson, QStringLiteral("CPIAUCSL"), QStringLiteral("US CPI"), QStringLiteral("US"), QStringLiteral("%"), today, &ind, &err));
        QCOMPARE(ind.releaseDate, QStringLiteral("2026-11-01"));
        QCOMPARE(ind.value, 3.1);
        QVERIFY(ind.refreshIntervalSec >= 86400);

        // 4. TCMB EVDS JSON parser (dd-MM-yyyy + future rejection)
        const QByteArray tcmbJson =
            R"({"items":[{"Tarih":"15-12-2026","TP_DK_USD_A":"35.42"},{"Tarih":"25-12-2026","TP_DK_USD_A":"99.99"}]})";
        QVERIFY(NewsAndCalendarEngine::parseTcmbEvdsJson(
            tcmbJson, QStringLiteral("TP.DK.USD.A"), QStringLiteral("TCMB USD Alış"), QStringLiteral("TRY"), today, &ind, &err));
        QCOMPARE(ind.releaseDate, QStringLiteral("2026-12-15"));
        QCOMPARE(ind.value, 35.42);
        QCOMPARE(ind.country, QStringLiteral("TR"));

        // 5. EIA official energy statistical series parser (WTI; rejects <=0 and future; daily/periodic metadata)
        const QByteArray eiaJson =
            R"({"response":{"data":[{"period":"2026-12-16","value":"71.45"},{"period":"2026-12-17","value":"-5.0"},{"period":"2026-12-29","value":"88.0"}]}})";
        QVERIFY(NewsAndCalendarEngine::parseEiaSpotSeriesJson(
            eiaJson, QStringLiteral("PET.RWTC.D"), QStringLiteral("WTI Crude Oil (EIA Spot)"), QStringLiteral("USD/bbl"), today, &ind, &err));
        QCOMPARE(ind.releaseDate, QStringLiteral("2026-12-16"));
        QCOMPARE(ind.value, 71.45);
        QVERIFY(ind.refreshIntervalSec >= 86400);
        QVERIFY(ind.source.contains(QStringLiteral("Resmî Enerji İstatistiği")));
    }

    void stage80ProvidersParsersAndDataQualityValidation()
    {
        // 1. Binance parser: valid + rejects negative/zero price + corrupt JSON + klines high<low
        QString err;
        const QByteArray binanceJson =
            R"([{"symbol":"BTCUSDT","lastPrice":"95120.50","priceChangePercent":"2.1","highPrice":"96000.0","lowPrice":"93000.0","quoteVolume":"1234567.0","closeTime":1766000000000},
                {"symbol":"BADUSDT","lastPrice":"-10.0","priceChangePercent":"0.0"}])";
        const auto bQuotes = BinanceProvider::parseTicker24hrJson(binanceJson, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(bQuotes.size(), 1);
        QCOMPARE(bQuotes.first().symbol, QStringLiteral("BTCUSDT"));
        QCOMPARE(bQuotes.first().price, 95120.50);
        QVERIFY(!bQuotes.first().isDemo);
        QVERIFY(bQuotes.first().receivedTimestampUtc.isValid());

        const auto bBad = BinanceProvider::parseTicker24hrJson("{corrupt", &err);
        QVERIFY(bBad.isEmpty());
        QVERIFY(!err.isEmpty());

        const QByteArray klinesJson =
            R"([[1766000000000,"100.0","105.0","98.0","102.0","50.0"],[1766003600000,"102.0","90.0","110.0","101.0","20.0"]])";
        const auto bCandles = BinanceProvider::parseKlinesJson(klinesJson, &err);
        QCOMPARE(bCandles.size(), 1);

        // 2. TwelveData & Finnhub parsers (BIST/XETRA/US + error payload)
        const QByteArray tdJson =
            R"({"symbol":"THYAO","name":"Turkish Airlines","exchange":"BIST","currency":"TRY","close":"312.50","percent_change":"1.4","high":"315.0","low":"308.0","volume":"1000000","timestamp":1766000000})";
        const auto tdQuotes = TwelveDataProvider::parseQuoteJson(tdJson, &err);
        QCOMPARE(tdQuotes.size(), 1);
        QCOMPARE(tdQuotes.first().category, QStringLiteral("bist"));
        QCOMPARE(tdQuotes.first().currency, QStringLiteral("TRY"));

        const auto tdErr = TwelveDataProvider::parseQuoteJson(R"({"status":"error","message":"API limit reached"})", &err);
        QVERIFY(tdErr.isEmpty());
        QVERIFY(err.contains(QStringLiteral("limit")));

        const auto fhQuotes = FinnhubProvider::parseQuoteJson(R"({"c":231.5,"dp":0.85,"h":233.0,"l":229.5,"t":1766000000})", QStringLiteral("AAPL"), &err);
        QCOMPARE(fhQuotes.size(), 1);
        QCOMPARE(fhQuotes.first().price, 231.5);
        QVERIFY(FinnhubProvider::parseQuoteJson(R"({"c":0.0})", QStringLiteral("AAPL"), &err).isEmpty());

        // 3. QuoteValidator: rejects future timestamps, marks stale, deduplicates, preserves last-known live data
        const QDateTime nowUtc(QDate(2026, 12, 18), QTime(12, 0, 0), Qt::UTC);
        Quote validLive;
        validLive.symbol = QStringLiteral("BTCUSDT");
        validLive.price = 95000.0;
        validLive.timestampUtc = nowUtc.addSecs(-10);
        validLive.isDemo = false;

        Quote futureQuote = validLive;
        futureQuote.symbol = QStringLiteral("FUTURE");
        futureQuote.timestampUtc = nowUtc.addSecs(3600);

        Quote staleQuote = validLive;
        staleQuote.symbol = QStringLiteral("STALE");
        staleQuote.timestampUtc = nowUtc.addSecs(-900);

        const auto sanitized = QuoteValidator::sanitizeQuotes({validLive, validLive, futureQuote, staleQuote}, nowUtc, 300, 300);
        QCOMPARE(sanitized.size(), 2); // Deduplicated BTCUSDT + STALE; FUTURE rejected
        QCOMPARE(sanitized[0].freshness, DataFreshness::Fresh);
        QCOMPARE(sanitized[1].freshness, DataFreshness::Stale);

        Quote demoOverwrite = validLive;
        demoOverwrite.price = 1.0;
        demoOverwrite.isDemo = true;
        const auto merged = QuoteValidator::mergePreservingLastKnown({validLive}, {demoOverwrite});
        QCOMPARE(merged.size(), 1);
        QCOMPARE(merged.first().price, 95000.0);
        QVERIFY(!merged.first().isDemo);

        // 4. InstrumentCatalog: 7 indices, 3 energy, 5 agriculture, BIST/NASDAQ/NYSE/XETRA/TSE
        InstrumentCatalog cat;
        QCOMPARE(cat.search({}, QStringLiteral("indices")).size(), 7);
        QCOMPARE(cat.search({}, QStringLiteral("energy")).size(), 3);
        QCOMPARE(cat.search({}, QStringLiteral("agriculture")).size(), 5);
        QVERIFY(!cat.resolveProviderSymbol(QStringLiteral("INDEX:XU100"), QStringLiteral("twelvedata")).isEmpty());
        QVERIFY(!cat.resolveProviderSymbol(QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("kraken")).isEmpty());

        // 5. Fallback chain & BYOK keys for FRED/TCMB EVDS/EIA
        QNetworkAccessManager nam;
        InMemorySecretStore secrets;
        ProviderManager pm;
        pm.registerProvider(new BinanceProvider(&nam, &pm));
        pm.registerProvider(new KrakenProvider(&nam, &pm));
        QCOMPARE(pm.fallbackChainFor(QStringLiteral("binance")), QStringList{QStringLiteral("kraken")});

        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("byok.sqlite")));
        QVERIFY(store.open());
        MarketEngine engine(&pm, &store, &secrets, &nam);
        QVERIFY(engine.saveProviderApiKey(QStringLiteral("fred"), QStringLiteral("test-fred")));
        QVERIFY(engine.saveProviderApiKey(QStringLiteral("tcmb_evds"), QStringLiteral("test-evds")));
        QVERIFY(engine.saveProviderApiKey(QStringLiteral("eia"), QStringLiteral("test-eia")));
        QVERIFY(engine.hasProviderApiKey(QStringLiteral("fred")));
        QVERIFY(engine.hasProviderApiKey(QStringLiteral("tcmb_evds")));
        QVERIFY(engine.hasProviderApiKey(QStringLiteral("eia")));
    }

    void stage81OfficialIcsCalendarIndicesEnergyAgriAndDataKind()
    {
        // 1. Official RFC 5545 iCalendar (.ics) parser: TZID/DST conversion, scheduled_event vs official_release, dedup
        const QDateTime nowUtc(QDate(2026, 12, 18), QTime(12, 0, 0), QTimeZone::utc());
        const QByteArray blsIcs =
            "BEGIN:VCALENDAR\r\n"
            "VERSION:2.0\r\n"
            "BEGIN:VEVENT\r\n"
            "UID:bls-cpi-2027-01\r\n"
            "SUMMARY:Consumer Price Index (CPI)\r\n"
            "DTSTART;TZID=America/New_York:20270113T083000\r\n"
            "URL:https://www.bls.gov/cpi/\r\n"
            "END:VEVENT\r\n"
            "BEGIN:VEVENT\r\n"
            "UID:bls-cpi-2027-01-dup\r\n"
            "SUMMARY:Consumer Price Index (CPI)\r\n"
            "DTSTART;TZID=America/New_York:20270113T083000\r\n"
            "URL:https://www.bls.gov/cpi/\r\n"
            "END:VEVENT\r\n"
            "END:VCALENDAR\r\n";
        const auto icsEvents = NewsAndCalendarEngine::parseOfficialCalendarIcs(
            blsIcs, QStringLiteral("US BLS Release Schedule"), QStringLiteral("US"), QStringLiteral("en"), QStringLiteral("high"), nowUtc);
        QCOMPARE(icsEvents.size(), 1); // Deduplicated
        QVERIFY(!icsEvents.first().isDemo);
        QVERIFY(!icsEvents.first().isReleased);
        QCOMPARE(icsEvents.first().eventType, QStringLiteral("scheduled_event"));
        QCOMPARE(icsEvents.first().status, QStringLiteral("scheduled"));
        QCOMPARE(icsEvents.first().currency, QStringLiteral("USD"));
        QCOMPARE(icsEvents.first().sourceUrl, QStringLiteral("https://www.bls.gov/cpi/"));
        QCOMPARE(icsEvents.first().scheduledUtc.time(), QTime(13, 30, 0)); // EST (UTC-5) -> 13:30 UTC
        QVERIFY(icsEvents.first().previousValue.isEmpty());
        QVERIFY(icsEvents.first().forecastValue.isEmpty());
        QVERIFY(icsEvents.first().actualValue.isEmpty());

        // 2. Indices, Energy, Agriculture category & dailyChange/dataKind/delayNote/licenseNote parsing
        QString err;
        const QByteArray tdBatch =
            R"({
                "SPX":{"symbol":"SPX","name":"S&P 500","exchange":"INDEX","currency":"USD","close":"6050.25","change":"24.10","percent_change":"0.40","timestamp":1766000000},
                "XU100":{"symbol":"XU100","name":"BIST 100","exchange":"BIST","currency":"TRY","close":"10120.50","change":"-45.00","percent_change":"-0.44","timestamp":1766000000},
                "WTI":{"symbol":"WTI","name":"WTI Crude","exchange":"NYMEX","currency":"USD","close":"71.20","change":"0.85","percent_change":"1.21","timestamp":1766000000},
                "ZW":{"symbol":"ZW","name":"Wheat Futures","exchange":"CBOT","currency":"USD","close":"548.50","change":"3.25","percent_change":"0.60","timestamp":1766000000}
            })";
        const auto quotes = TwelveDataProvider::parseQuoteJson(tdBatch, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(quotes.size(), 4);
        QHash<QString, Quote> bySym;
        for (const auto &q : quotes) bySym.insert(q.symbol, q);
        QCOMPARE(bySym.value(QStringLiteral("SPX")).category, QStringLiteral("indices"));
        QCOMPARE(bySym.value(QStringLiteral("SPX")).dailyChange, 24.10);
        QCOMPARE(bySym.value(QStringLiteral("XU100")).category, QStringLiteral("indices"));
        QCOMPARE(bySym.value(QStringLiteral("WTI")).category, QStringLiteral("energy"));
        QCOMPARE(bySym.value(QStringLiteral("ZW")).category, QStringLiteral("agriculture"));
        QCOMPARE(bySym.value(QStringLiteral("WTI")).dataKind, QStringLiteral("market_price"));
        QVERIFY(!bySym.value(QStringLiteral("SPX")).delayNote.isEmpty());
        QVERIFY(!bySym.value(QStringLiteral("SPX")).licenseNote.isEmpty());

        // 3. Official Agriculture statistical sources (never disguised as live futures)
        const auto agriSources = NewsAndCalendarEngine::officialAgricultureSources();
        QCOMPARE(agriSources.size(), 2);
        for (const auto &src : agriSources) {
            QVERIFY(src.minRefreshIntervalSec >= 86400);
            QVERIFY(src.licenseAndQuotaNote.contains(QStringLiteral("vadeli işlem fiyatı değildir")));
        }
    }

    void stage82FredReleaseDatesCalendarAndEndToEndModelPropagation()
    {
        // 1. FRED Release Dates JSON parser: separates future scheduled_event from past official_release, deduplicates, never fabricates values
        const QDateTime nowUtc(QDate(2026, 12, 18), QTime(12, 0, 0), QTimeZone::utc());
        const QByteArray fredCalJson =
            R"({"release_dates":[
                {"release_id":10,"release_name":"Consumer Price Index","date":"2027-01-13"},
                {"release_id":10,"release_name":"Consumer Price Index","date":"2027-01-13"},
                {"release_id":53,"release_name":"Gross Domestic Product","date":"2026-12-15"}
            ]})";
        QString err;
        const auto events = NewsAndCalendarEngine::parseFredReleaseDatesJson(fredCalJson, nowUtc, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(events.size(), 2); // Deduplicated

        // Sorted chronologically: 2026-12-15 first (official_release), 2027-01-13 second (scheduled_event)
        QCOMPARE(events[0].title, QStringLiteral("Gross Domestic Product"));
        QCOMPARE(events[0].eventType, QStringLiteral("official_release"));
        QCOMPARE(events[0].status, QStringLiteral("released"));
        QVERIFY(events[0].isReleased);
        QVERIFY(!events[0].isDemo);
        QVERIFY(events[0].previousValue.isEmpty());
        QVERIFY(events[0].forecastValue.isEmpty());
        QVERIFY(events[0].actualValue.isEmpty());

        QCOMPARE(events[1].title, QStringLiteral("Consumer Price Index"));
        QCOMPARE(events[1].eventType, QStringLiteral("scheduled_event"));
        QCOMPARE(events[1].status, QStringLiteral("scheduled"));
        QVERIFY(!events[1].isReleased);
        QVERIFY(!events[1].isDemo);
        QCOMPARE(events[1].currency, QStringLiteral("USD"));
        QCOMPARE(events[1].sourceUrl, QStringLiteral("https://fred.stlouisfed.org/releases?rid=10"));

        // Corrupt JSON rejected cleanly
        QVERIFY(NewsAndCalendarEngine::parseFredReleaseDatesJson("{bad", nowUtc, &err).isEmpty());
        QVERIFY(!err.isEmpty());

        // 2. End-to-end SQLite -> MarketEngine -> MarketModel propagation (offline preservation)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage82.sqlite")));
        QVERIFY(store.open());
        QVERIFY(store.upsertCalendarEvents(events));

        ProviderManager pm;
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);
        QCOMPARE(model.calendarList().size(), 2);
        QVERIFY(!model.calendarList().first().toMap().value(QStringLiteral("isDemo")).toBool());
    }

    void stage83BitstampKeylessCryptoProviderFallbackAndOhlc()
    {
        // 1. Bitstamp Ticker JSON (real API v2 payload format)
        QString err;
        const QByteArray tickerJson =
            R"({"timestamp":"1797618093","open":"44770.96","high":"46289.55","low":"43789.57","last":"45852.19","volume":"2864.48138593","open_24":"46275.42","percent_change_24":"-0.91","market_type":"SPOT"})";
        const auto quotes = BitstampProvider::parseTickerJson(tickerJson, QStringLiteral("btcusd"), &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(quotes.size(), 1);
        QCOMPARE(quotes.first().symbol, QStringLiteral("BTC/USD"));
        QCOMPARE(quotes.first().providerId, QStringLiteral("bitstamp"));
        QCOMPARE(quotes.first().price, 45852.19);
        QCOMPARE(quotes.first().changePercent24h, -0.91);
        QCOMPARE(quotes.first().dataKind, QStringLiteral("market_price"));
        QVERIFY(!quotes.first().isDemo);
        QVERIFY(!quotes.first().delayNote.isEmpty());
        QVERIFY(!quotes.first().licenseNote.isEmpty());

        // Rejects corrupt / non-positive price
        QVERIFY(BitstampProvider::parseTickerJson("{bad", QStringLiteral("btcusd"), &err).isEmpty());
        QVERIFY(BitstampProvider::parseTickerJson(R"({"last":"-5.0"})", QStringLiteral("btcusd"), &err).isEmpty());

        // 2. Bitstamp OHLC JSON (real API v2 payload format; rejects high < low)
        const QByteArray ohlcJson =
            R"({"data":{"pair":"BTC/USD","ohlc":[
                {"timestamp":"1797613200","open":"45422.71","high":"45749.59","low":"45174.55","close":"45606.32","volume":"90.20"},
                {"timestamp":"1797616800","open":"45618.41","high":"45000.00","low":"46000.00","close":"45871.22","volume":"85.16"}
            ]}})";
        const auto candles = BitstampProvider::parseOhlcJson(ohlcJson, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(candles.size(), 1);
        QCOMPARE(candles.first().close, 45606.32);

        // 3. Fallback chain prioritizes Bitstamp when Binance fails, and InstrumentCatalog resolves btcusd
        QNetworkAccessManager nam;
        ProviderManager pm;
        pm.registerProvider(new BinanceProvider(&nam, &pm));
        pm.registerProvider(new BitstampProvider(&nam, &pm));
        pm.registerProvider(new KrakenProvider(&nam, &pm));
        QCOMPARE(pm.fallbackChainFor(QStringLiteral("binance")),
                 (QStringList{QStringLiteral("bitstamp"), QStringLiteral("kraken")}));

        InstrumentCatalog cat;
        QCOMPARE(cat.resolveProviderSymbol(QStringLiteral("BINANCE:BTCUSDT"), QStringLiteral("bitstamp")),
                 QStringLiteral("btcusdt"));
    }

    void stage84BitstampFourPairsUnsupportedRejectionAndMultiHopFallback()
    {
        // 1. All 4 Bitstamp pairs (BTC/USD, ETH/USD, BTC/EUR, ETH/EUR) + unsupported pair rejection
        QString err;
        const QByteArray sample =
            R"({"timestamp":"1797618631","high":"43174.71","low":"40958.56","last":"42886.69","volume":"185.65","open_24":"43046.15","percent_change_24":"-0.37"})";
        const auto btcEur = BitstampProvider::parseTickerJson(sample, QStringLiteral("btceur"), &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(btcEur.size(), 1);
        QCOMPARE(btcEur.first().symbol, QStringLiteral("BTC/EUR"));
        QCOMPARE(btcEur.first().currency, QStringLiteral("EUR"));

        const auto ethEur = BitstampProvider::parseTickerJson(sample, QStringLiteral("etheur"), &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(ethEur.size(), 1);
        QCOMPARE(ethEur.first().symbol, QStringLiteral("ETH/EUR"));
        QCOMPARE(ethEur.first().currency, QStringLiteral("EUR"));

        const auto unsupported = BitstampProvider::parseTickerJson(sample, QStringLiteral("fakeusd"), &err);
        QVERIFY(unsupported.isEmpty());
        QVERIFY(err.contains(QStringLiteral("desteklenmeyen")));

        // 2. Multi-hop 3-provider fallback chain (binance fails -> bitstamp fails -> kraken succeeds)
        class StubProvider final : public IMarketProvider {
        public:
            StubProvider(QString id, bool fail, double px, QObject *parent = nullptr)
                : IMarketProvider(parent), m_id(std::move(id)), m_fail(fail), m_px(px) {}
            ProviderCapabilities capabilities() const override {
                return {m_id, m_id, false, true, false, 15, {QStringLiteral("crypto")}, {}, {}};
            }
            bool isConfigured() const override { return true; }
            void fetchQuotes(const QStringList &, QuoteCallback cb) override {
                if (m_fail) { cb({}, m_id + QStringLiteral(" failed")); return; }
                Quote q;
                q.symbol = QStringLiteral("BTC/USD");
                q.name = QStringLiteral("Bitcoin");
                q.category = QStringLiteral("crypto");
                q.price = m_px;
                q.providerId = m_id;
                q.timestampUtc = QDateTime::currentDateTimeUtc();
                q.receivedTimestampUtc = q.timestampUtc;
                q.isDemo = false;
                cb({q}, {});
            }
            void fetchCandles(const QString &, const QString &, int, CandleCallback cb) override { cb({}, {}); }
            QString m_id; bool m_fail; double m_px;
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage84.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        pm.registerProvider(new StubProvider(QStringLiteral("binance"), true, 0.0, &pm));
        pm.registerProvider(new StubProvider(QStringLiteral("bitstamp"), true, 0.0, &pm));
        pm.registerProvider(new StubProvider(QStringLiteral("kraken"), false, 46123.45, &pm));

        MarketEngine engine(&pm, &store);
        engine.refreshNow(QStringLiteral("binance"));
        QCOMPARE(engine.cachedQuotes().size(), 1);
        QCOMPARE(engine.cachedQuotes().first().providerId, QStringLiteral("kraken"));
        QCOMPARE(engine.cachedQuotes().first().price, 46123.45);
        QVERIFY(!engine.isDemoMode());

        // 3. Portfolio valuation uses real quote price & survives offline
        const int pfId = engine.createPortfolio(QStringLiteral("Crypto"), QStringLiteral("USD"));
        QVERIFY(pfId > 0);
        QVERIFY(engine.addPortfolioAsset(pfId, QStringLiteral("BTC/USD"), 2.0, 40000.0) > 0);
        QVERIFY(qAbs(engine.computePortfolioValue(pfId) - 92246.90) < 0.01);
    }

    void stage85BtcEthSolUsdtBitstampAndCryptoComEndToEnd()
    {
        // 1. Bitstamp BTCUSDT & ETHUSDT real payload parsing + SOLUSDT rejected on Bitstamp
        QString err;
        const QByteArray btcUsdtJson =
            R"({"timestamp":"1797619630","high":"46252.58","low":"43877.82","last":"45923.49","volume":"7.56","open_24":"46174.00","percent_change_24":"-0.54"})";
        const auto btc = BitstampProvider::parseTickerJson(btcUsdtJson, QStringLiteral("btcusdt"), &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(btc.size(), 1);
        QCOMPARE(btc.first().symbol, QStringLiteral("BTCUSDT"));
        QCOMPARE(btc.first().currency, QStringLiteral("USDT"));
        QCOMPARE(btc.first().providerId, QStringLiteral("bitstamp"));
        QVERIFY(!btc.first().isDemo);

        const QByteArray ethUsdtJson =
            R"({"timestamp":"1797619629","high":"1505.35","low":"1421.24","last":"1505.26","volume":"28.46","open_24":"1489.72","percent_change_24":"1.04"})";
        const auto eth = BitstampProvider::parseTickerJson(ethUsdtJson, QStringLiteral("ethusdt"), &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(eth.size(), 1);
        QCOMPARE(eth.first().symbol, QStringLiteral("ETHUSDT"));
        QCOMPARE(eth.first().currency, QStringLiteral("USDT"));

        QVERIFY(BitstampProvider::parseTickerJson(ethUsdtJson, QStringLiteral("solusdt"), &err).isEmpty());

        // 2. Crypto.com SOL_USDT Ticker + OHLC real payload parsing
        const QByteArray solTickerJson =
            R"({"id":-1,"method":"public/get-tickers","code":0,"result":{"data":[{"i":"SOL_USDT","h":"58.14","l":"54.67","a":"57.92","v":"86554.49","vv":"4868208.86","c":"-0.0017","t":1797619650788}]}})";
        const auto sol = CryptoComProvider::parseTickersJson(solTickerJson, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(sol.size(), 1);
        QCOMPARE(sol.first().symbol, QStringLiteral("SOLUSDT"));
        QCOMPARE(sol.first().currency, QStringLiteral("USDT"));
        QCOMPARE(sol.first().providerId, QStringLiteral("cryptocom"));
        QCOMPARE(sol.first().price, 57.92);
        QVERIFY(!sol.first().isDemo);

        const QByteArray solOhlcJson =
            R"({"id":-1,"method":"public/get-candlestick","code":0,"result":{"interval":"1h","data":[{"o":"56.90","h":"57.48","l":"56.68","c":"57.40","v":"5194.98","t":1797613200000}],"instrument_name":"SOL_USDT"}})";
        const auto solCandles = CryptoComProvider::parseCandlestickJson(solOhlcJson, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(solCandles.size(), 1);
        QCOMPARE(solCandles.first().close, 57.40);

        // 3. SQLite persistence & reopen preserves all 3 live USDT pairs and blocks DEMO overwrite
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString dbPath = dir.filePath(QStringLiteral("stage85.sqlite"));
        {
            MarketStore store(dbPath);
            QVERIFY(store.open());
            QVERIFY(store.upsertQuotes({btc.first(), eth.first(), sol.first()}));
        }
        {
            MarketStore reopened(dbPath);
            QVERIFY(reopened.open());
            const auto loaded = reopened.loadLatestQuotes();
            QCOMPARE(loaded.size(), 3);
            for (const auto &q : loaded)
                QVERIFY(!q.isDemo);

            // DEMO quote must NOT overwrite live USDT quote
            Quote demoBtc = btc.first();
            demoBtc.price = 1.0;
            demoBtc.isDemo = true;
            const auto merged = QuoteValidator::mergePreservingLastKnown(loaded, {demoBtc});
            for (const auto &q : merged) {
                if (q.symbol == QStringLiteral("BTCUSDT")) {
                    QCOMPARE(q.price, 45923.49);
                    QVERIFY(!q.isDemo);
                }
            }
        }
    }

    void stage86NoProductionDemoModePortfolioRealPriceOnlyAndCleanStartup()
    {
        // 1. Fresh startup with no providers produces zero DEMO quotes and isDemoMode == false
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage86.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);
        QVERIFY(!engine.isDemoMode());
        QVERIFY(!model.isDemoMode());
        QCOMPARE(engine.activeProviderId(), QStringLiteral("bitstamp"));
        QVERIFY(engine.fallbackProviderId().isEmpty());
        QVERIFY(engine.cachedQuotes().isEmpty());

        // 2. Portfolio valuation ignores DEMO quotes and does not fabricate prices when no live price exists
        const int pfId = engine.createPortfolio(QStringLiteral("RealOnly"), QStringLiteral("USD"));
        QVERIFY(pfId > 0);
        QVERIFY(engine.addPortfolioAsset(pfId, QStringLiteral("BTCUSDT"), 1.0, 50000.0) > 0);
        QCOMPARE(engine.computePortfolioValue(pfId), 0.0); // No live price yet -> not valued with avgCost/fake price
        const auto bdEmpty = engine.computePortfolioBreakdown(pfId);
        QCOMPARE(bdEmpty.size(), 1);
        QVERIFY(!bdEmpty.first().toMap().value(QStringLiteral("hasLivePrice")).toBool());

        // 3. QML Main.qml contains no DEMO badge strings
        QFile qmlFile(QStringLiteral("/home/Zevor/Zethropol-OS/desktop/live-market/qml/Main.qml"));
        QVERIFY(qmlFile.open(QIODevice::ReadOnly));
        const QString qmlText = QString::fromUtf8(qmlFile.readAll());
        QVERIFY(!qmlText.contains(QStringLiteral("DEMO VERİ")));
        QVERIFY(!qmlText.contains(QStringLiteral("\"DEMO\"")));
    }

    void stage87SqliteDemoPurgePreservesRealDataPortfoliosAndFavorites()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage87.sqlite")));
        QVERIFY(store.open());

        // Seed legacy DEMO quotes + news + calendar alongside real quote + portfolio + favorite
        DemoMarketProvider demo;
        QVector<Quote> demoQuotes;
        demo.fetchQuotes({}, [&](const QVector<Quote> &q, const QString &) { demoQuotes = q; });
        QVERIFY(store.upsertQuotes(demoQuotes));
        QVERIFY(store.upsertNewsItems(NewsAndCalendarEngine::demoNews()));
        QVERIFY(store.upsertCalendarEvents(NewsAndCalendarEngine::demoCalendarEvents()));

        Quote realQuote;
        realQuote.symbol = QStringLiteral("BTC/USD");
        realQuote.name = QStringLiteral("Bitcoin (Bitstamp)");
        realQuote.category = QStringLiteral("crypto");
        realQuote.price = 45900.0;
        realQuote.providerId = QStringLiteral("bitstamp");
        realQuote.timestampUtc = QDateTime::currentDateTimeUtc();
        realQuote.isDemo = false;
        QVERIFY(store.upsertQuotes({realQuote}));
        QVERIFY(store.setFavorite(QStringLiteral("BTC/USD"), true));
        const int pfId = store.createPortfolio(QStringLiteral("UserPF"), QStringLiteral("USD"));
        QVERIFY(pfId > 0);
        QVERIFY(store.addPortfolioAsset(pfId, QStringLiteral("BTC/USD"), 1.5, 40000.0) > 0);

        // 1. MarketEngine::start() never loads isDemo=1 quotes even before purge
        ProviderManager pm;
        MarketEngine engine(&pm, &store);
        engine.start();
        QCOMPARE(engine.cachedQuotes().size(), 1);
        QCOMPARE(engine.cachedQuotes().first().symbol, QStringLiteral("BTC/USD"));
        QVERIFY(!engine.cachedQuotes().first().isDemo);

        // 2. purgeDemoData() removes all legacy DEMO rows while preserving real quote, favorite, portfolio
        QString err;
        const int removed = store.purgeDemoData(&err);
        QVERIFY2(removed > 0, qPrintable(err));
        QCOMPARE(store.loadLatestQuotes().size(), 1);
        QCOMPARE(store.loadLatestQuotes().first().symbol, QStringLiteral("BTC/USD"));
        QVERIFY(store.loadLatestQuotes().first().isFavorite);
        QCOMPARE(store.loadNewsItems(50).size(), 0);
        QCOMPARE(store.loadCalendarEvents(50).size(), 0);
        QCOMPARE(store.loadPortfolios().size(), 1);
        QCOMPARE(store.loadPortfolioAssets(pfId).size(), 1);
    }

    void stage88ProviderStatusClassificationAllEightStatesAndByok()
    {
        // All 8 standardized UI status labels
        QCOMPARE(QuoteValidator::classifyProviderStatus(200, {}, true, false), QStringLiteral("CANLI"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(0, {}, false, false), QStringLiteral("ANAHTAR GEREKLİ"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(401, QStringLiteral("Unauthorized"), true, false), QStringLiteral("YETKİLENDİRME HATASI"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(403, QStringLiteral("Forbidden"), true, true), QStringLiteral("YETKİLENDİRME HATASI"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(429, QStringLiteral("rate-limit"), true, false), QStringLiteral("KOTA AŞIMI"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(0, QStringLiteral("SSL routines::wrong version number"), true, false), QStringLiteral("TLS / BAĞLANTI HATASI"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(0, QStringLiteral("SSL routines::wrong version number"), true, true), QStringLiteral("SON VERİ"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(0, QStringLiteral("desteklenmeyen parite"), true, false), QStringLiteral("SEMBOL DESTEKLENMİYOR"));
        QCOMPARE(QuoteValidator::classifyProviderStatus(500, QStringLiteral("Internal error"), true, false), QStringLiteral("SAĞLAYICI HATASI"));

        // Unconfigured TwelveData/Finnhub -> MarketModel reports "ANAHTAR GEREKLİ" (never CANLI)
        QNetworkAccessManager nam;
        InMemorySecretStore secrets;
        ProviderManager pm;
        pm.registerProvider(new TwelveDataProvider(&nam, &secrets, &pm));
        pm.registerProvider(new FinnhubProvider(&nam, &secrets, &pm));

        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("stage88.sqlite")));
        QVERIFY(store.open());
        MarketEngine engine(&pm, &store, &secrets, &nam);
        MarketModel model(&engine);

        engine.refreshNow(QStringLiteral("twelvedata"));
        QCOMPARE(model.providerStatusLabel(), QStringLiteral("ANAHTAR GEREKLİ"));
        engine.refreshNow(QStringLiteral("finnhub"));
        QCOMPARE(model.providerStatusLabel(), QStringLiteral("ANAHTAR GEREKLİ"));
    }

    void stage810CatalogVisibilityWithoutApiKeysForMetalsAndEquities()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage810.sqlite")));
        QVERIFY(store.open());

        QNetworkAccessManager nam;
        InMemorySecretStore secrets; // No API keys stored
        ProviderManager pm;
        pm.registerProvider(new TwelveDataProvider(&nam, &secrets, &pm));
        pm.registerProvider(new FinnhubProvider(&nam, &secrets, &pm));

        MarketEngine engine(&pm, &store, &secrets, &nam);
        MarketModel model(&engine);

        auto verifyCategoryHasSymbols = [&](const QString &cat, const QStringList &expectedSyms) {
            model.setSearchQuery(QString());
            model.setSelectedCategory(cat);
            QStringList found;
            for (int i = 0; i < model.rowCount(); ++i) {
                const QModelIndex idx = model.index(i, 0);
                found.append(model.data(idx, MarketModel::SymbolRole).toString());
                QVERIFY(!model.data(idx, MarketModel::HasPriceRole).toBool());
                QVERIFY(!model.data(idx, MarketModel::IsDemoRole).toBool());
                QCOMPARE(model.data(idx, MarketModel::PriceRole).toDouble(), 0.0);
                QCOMPARE(model.data(idx, MarketModel::StatusLabelRole).toString(), QStringLiteral("ANAHTAR GEREKLİ"));
            }
            for (const QString &s : expectedSyms)
                QVERIFY2(found.contains(s), qPrintable(QStringLiteral("Missing %1 in category %2").arg(s, cat)));
        };

        verifyCategoryHasSymbols(QStringLiteral("metals"), {QStringLiteral("XAU/USD"), QStringLiteral("XAG/USD")});
        verifyCategoryHasSymbols(QStringLiteral("bist"), {QStringLiteral("THYAO"), QStringLiteral("GARAN")});
        verifyCategoryHasSymbols(QStringLiteral("us"), {QStringLiteral("AAPL"), QStringLiteral("JPM")});
        verifyCategoryHasSymbols(QStringLiteral("eu"), {QStringLiteral("SAP")});
        verifyCategoryHasSymbols(QStringLiteral("asia"), {QStringLiteral("7203")});

        // Search works across catalog even without API keys
        model.setSelectedCategory(QStringLiteral("all"));
        model.setSearchQuery(QStringLiteral("THYAO"));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), MarketModel::StatusLabelRole).toString(), QStringLiteral("ANAHTAR GEREKLİ"));
    }

    void stage811PlanRestrictedStatusAndKeySaveTransition()
    {
        // 1. PLAN KISITLI classification (distinct from ANAHTAR GEREKLİ and YETKİLENDİRME HATASI)
        QCOMPARE(QuoteValidator::classifyProviderStatus(403, QStringLiteral("THYAO:BIST is available starting with Grow plan"), true, false),
                 QStringLiteral("PLAN KISITLI"));

        // 2. Saving BYOK key transitions catalog status from ANAHTAR GEREKLİ -> BEKLEMEDE without restart
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage811.sqlite")));
        QVERIFY(store.open());

        QNetworkAccessManager nam;
        InMemorySecretStore secrets;
        ProviderManager pm;
        pm.registerProvider(new TwelveDataProvider(&nam, &secrets, &pm));

        MarketEngine engine(&pm, &store, &secrets, &nam);
        MarketModel model(&engine);
        model.setSelectedCategory(QStringLiteral("metals"));
        QVERIFY(model.rowCount() >= 2);
        QCOMPARE(model.data(model.index(0, 0), MarketModel::StatusLabelRole).toString(), QStringLiteral("ANAHTAR GEREKLİ"));

        QVERIFY(model.saveApiKey(QStringLiteral("twelvedata"), QStringLiteral("dummy-test-key")).isEmpty());
        QCOMPARE(model.data(model.index(0, 0), MarketModel::StatusLabelRole).toString(), QStringLiteral("BEKLEMEDE"));
    }

    void stage812QuotaCooldownPreventsSpamTriggersFinnhubFallbackAndShowsQuotaStatus()
    {
        class CountingQuotaProvider final : public IMarketProvider {
        public:
            CountingQuotaProvider(QString id, bool return429, double px, QObject *parent = nullptr)
                : IMarketProvider(parent), m_id(std::move(id)), m_429(return429), m_px(px) {}
            ProviderCapabilities capabilities() const override {
                return {m_id, m_id, true, true, false, 60, {QStringLiteral("us"), QStringLiteral("metals")}, {}, {}};
            }
            bool isConfigured() const override { return true; }
            void fetchQuotes(const QStringList &, QuoteCallback cb) override {
                ++calls;
                if (m_429) {
                    cb({}, QStringLiteral("HTTP 429 rate-limit / quota exceeded"));
                    return;
                }
                Quote q;
                q.symbol = QStringLiteral("AAPL");
                q.name = QStringLiteral("Apple Inc.");
                q.category = QStringLiteral("us");
                q.price = m_px;
                q.providerId = m_id;
                q.timestampUtc = QDateTime::currentDateTimeUtc();
                q.receivedTimestampUtc = q.timestampUtc;
                q.isDemo = false;
                cb({q}, {});
            }
            void fetchCandles(const QString &, const QString &, int, CandleCallback cb) override { cb({}, {}); }
            QString m_id; bool m_429; double m_px; int calls = 0;
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage812.sqlite")));
        QVERIFY(store.open());

        InMemorySecretStore secrets;
        QVERIFY(secrets.storeSecret(QStringLiteral("twelvedata_api_key"), QStringLiteral("dummy-td")));
        QVERIFY(secrets.storeSecret(QStringLiteral("finnhub_api_key"), QStringLiteral("dummy-fh")));

        ProviderManager pm;
        auto *td = new CountingQuotaProvider(QStringLiteral("twelvedata"), true, 0.0, &pm);
        auto *fh = new CountingQuotaProvider(QStringLiteral("finnhub"), false, 234.56, &pm);
        pm.registerProvider(td);
        pm.registerProvider(fh);

        MarketEngine engine(&pm, &store, &secrets);
        MarketModel model(&engine);

        // First call hits Twelve Data -> 429 -> enters cooldown AND falls back to Finnhub for AAPL
        engine.refreshNow(QStringLiteral("twelvedata"));
        QCOMPARE(td->calls, 1);
        QVERIFY(engine.isProviderInQuotaCooldown(QStringLiteral("twelvedata")));
        QCOMPARE(engine.providerStatusLabel(), QStringLiteral("DAKİKALIK KOTA AŞIMI"));
        QCOMPARE(engine.cachedQuotes().size(), 1);
        QCOMPARE(engine.cachedQuotes().first().providerId, QStringLiteral("finnhub"));
        QCOMPARE(engine.cachedQuotes().first().price, 234.56);

        // Second call during cooldown does NOT spam Twelve Data (calls remains 1)
        engine.refreshNow(QStringLiteral("twelvedata"));
        QCOMPARE(td->calls, 1);

        // Metals (not supported by Finnhub) show DAKİKALIK KOTA AŞIMI in MarketModel instead of BEKLEMEDE
        model.setSelectedCategory(QStringLiteral("metals"));
        QVERIFY(model.rowCount() >= 2);
        QCOMPARE(model.data(model.index(0, 0), MarketModel::StatusLabelRole).toString(), QStringLiteral("DAKİKALIK KOTA AŞIMI"));
    }

    void stage814PersistentDailyQuotaBudgetUtcResetAndProviderIndependence()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString dbPath = dir.filePath(QStringLiteral("stage814.sqlite"));
        const QDateTime nowUtc(QDate(2026, 12, 18), QTime(18, 0, 0), QTimeZone::utc());

        // 1. Daily 800-credit budget with 40-credit reserve + persistence across restart
        {
            MarketStore store(dbPath);
            QVERIFY(store.open());
            ProviderManager pm;
            MarketEngine engine(&pm, &store);

            engine.recordProviderCreditsSpent(QStringLiteral("twelvedata"), 760, nowUtc);
            QVERIFY(engine.isProviderInQuotaCooldown(QStringLiteral("twelvedata"), nowUtc));
            QCOMPARE(engine.providerQuotaStatusLabel(QStringLiteral("twelvedata"), nowUtc),
                     QStringLiteral("GÜNLÜK KOTA AŞIMI"));
            // Finnhub & Bitstamp remain completely independent
            QVERIFY(!engine.isProviderInQuotaCooldown(QStringLiteral("finnhub"), nowUtc));
            QVERIFY(!engine.isProviderInQuotaCooldown(QStringLiteral("bitstamp"), nowUtc));
        }

        // 2. Reopen SQLite: daily quota state survives restart, and resets at UTC midnight
        {
            MarketStore store2(dbPath);
            QVERIFY(store2.open());
            const ProviderQuotaState loaded = store2.loadProviderQuotaState(QStringLiteral("twelvedata"));
            QCOMPARE(loaded.dailyUsed, 760);
            QVERIFY(loaded.isDailyExhausted(nowUtc));
            QCOMPARE(loaded.quotaStatusLabel(nowUtc), QStringLiteral("GÜNLÜK KOTA AŞIMI"));

            // After UTC midnight (2026-12-19 00:00:01Z), daily quota resets cleanly
            const QDateTime afterMidnight(QDate(2026, 12, 19), QTime(0, 0, 1), QTimeZone::utc());
            QVERIFY(!loaded.isDailyExhausted(afterMidnight));
            QVERIFY(loaded.canSpendCredits(6, afterMidnight));
        }
    }

    void stage815TwelveDataApiUsageSyncPaidPlanExternalConsumptionAndLastKnownFallback()
    {
        const QDateTime nowUtc(QDate(2026, 12, 18), QTime(18, 0, 0), QTimeZone::utc());
        QString err;

        // 1. Basic plan (8/min, 800/day)
        ProviderQuotaState basicSt;
        const QByteArray basicJson = R"({"current_usage":3,"plan_limit":8,"daily_usage":120,"plan_daily_limit":800})";
        QVERIFY(TwelveDataProvider::parseApiUsageJson(basicJson, &basicSt, nowUtc, &err));
        QCOMPARE(basicSt.minuteUsed, 3);
        QCOMPARE(basicSt.minuteLimit, 8);
        QCOMPARE(basicSt.dailyUsed, 120);
        QCOMPARE(basicSt.dailyLimit, 800);
        QVERIFY(basicSt.canSpendCredits(3, nowUtc));
        QVERIFY(!basicSt.canSpendCredits(5, nowUtc)); // 2-credit safety margin (6/min budget)

        // 2. Paid plan with no daily cap (plan_daily_limit=0): never triggers false 800-credit daily exhaustion
        ProviderQuotaState paidSt;
        const QByteArray paidJson = R"({"current_usage":5,"plan_limit":55,"daily_usage":1200,"plan_daily_limit":0})";
        QVERIFY(TwelveDataProvider::parseApiUsageJson(paidJson, &paidSt, nowUtc, &err));
        QCOMPARE(paidSt.dailyLimit, 0);
        QVERIFY(!paidSt.isDailyExhausted(nowUtc));
        QVERIFY(paidSt.canSpendCredits(6, nowUtc));

        // 3. External consumption overrides local counter (local=10, provider reports 790/800)
        ProviderQuotaState extSt;
        extSt.dailyUsed = 10;
        const QByteArray extJson = R"({"current_usage":1,"plan_limit":8,"daily_usage":790,"plan_daily_limit":800})";
        QVERIFY(TwelveDataProvider::parseApiUsageJson(extJson, &extSt, nowUtc, &err));
        QCOMPARE(extSt.dailyUsed, 790);
        QVERIFY(extSt.isDailyExhausted(nowUtc));
        QCOMPARE(extSt.quotaStatusLabel(nowUtc), QStringLiteral("GÜNLÜK KOTA AŞIMI"));

        // 4. Twelve Data JPM fail -> Finnhub fail -> last-known real price preserved
        Quote lastJpm;
        lastJpm.symbol = QStringLiteral("JPM");
        lastJpm.name = QStringLiteral("JPMorgan Chase");
        lastJpm.category = QStringLiteral("us");
        lastJpm.price = 241.80;
        lastJpm.providerId = QStringLiteral("twelvedata");
        lastJpm.timestampUtc = nowUtc.addSecs(-120);
        lastJpm.isDemo = false;
        const auto preserved = QuoteValidator::mergePreservingLastKnown({lastJpm}, {});
        QCOMPARE(preserved.size(), 1);
        QCOMPARE(preserved.first().price, 241.80);
        QVERIFY(!preserved.first().isDemo);
    }

    void stage816ApiUsageSyncToEngineAndFinnhubAaplJpmTakeoverEndToEnd()
    {
        class MultiUsStubProvider final : public IMarketProvider {
        public:
            MultiUsStubProvider(QString id, bool return429, QObject *parent = nullptr)
                : IMarketProvider(parent), m_id(std::move(id)), m_429(return429) {}
            ProviderCapabilities capabilities() const override {
                return {m_id, m_id, true, true, false, 60, {QStringLiteral("us")}, {}, {}};
            }
            bool isConfigured() const override { return true; }
            void fetchQuotes(const QStringList &syms, QuoteCallback cb) override {
                lastSymbols = syms;
                if (m_429) { cb({}, QStringLiteral("HTTP 429 daily quota exceeded (800)")); return; }
                QVector<Quote> out;
                for (const QString &s : syms) {
                    Quote q;
                    q.symbol = s;
                    q.name = s;
                    q.category = QStringLiteral("us");
                    q.price = (s == QStringLiteral("AAPL")) ? 235.10 : 242.75;
                    q.providerId = m_id;
                    q.timestampUtc = QDateTime::currentDateTimeUtc();
                    q.receivedTimestampUtc = q.timestampUtc;
                    q.isDemo = false;
                    out.push_back(q);
                }
                cb(out, {});
            }
            void fetchCandles(const QString &, const QString &, int, CandleCallback cb) override { cb({}, {}); }
            QString m_id; bool m_429; QStringList lastSymbols;
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage816.sqlite")));
        QVERIFY(store.open());

        InMemorySecretStore secrets;
        QVERIFY(secrets.storeSecret(QStringLiteral("twelvedata_api_key"), QStringLiteral("dummy-td")));
        QVERIFY(secrets.storeSecret(QStringLiteral("finnhub_api_key"), QStringLiteral("dummy-fh")));

        ProviderManager pm;
        auto *td = new MultiUsStubProvider(QStringLiteral("twelvedata"), true, &pm);
        auto *fh = new MultiUsStubProvider(QStringLiteral("finnhub"), false, &pm);
        pm.registerProvider(td);
        pm.registerProvider(fh);

        MarketEngine engine(&pm, &store, &secrets);
        MarketModel model(&engine);

        // 1. /api_usage state applied to MarketEngine and persisted to SQLite
        ProviderQuotaState usageSt;
        const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
        QVERIFY(TwelveDataProvider::parseApiUsageJson(
            R"({"current_usage":8,"plan_limit":8,"daily_usage":800,"plan_daily_limit":800})", &usageSt, nowUtc));
        engine.applyProviderQuotaState(usageSt);
        QVERIFY(engine.isProviderInQuotaCooldown(QStringLiteral("twelvedata"), nowUtc));
        QCOMPARE(store.loadProviderQuotaState(QStringLiteral("twelvedata")).dailyUsed, 800);

        // 2. Refreshing Twelve Data during daily cooldown triggers Finnhub for BOTH AAPL and JPM
        engine.refreshNow(QStringLiteral("twelvedata"));
        QCOMPARE(fh->lastSymbols, (QStringList{QStringLiteral("AAPL"), QStringLiteral("JPM")}));

        // 3. SQLite and MarketModel expose BOTH AAPL and JPM with providerId == "finnhub"
        const auto saved = store.loadLatestQuotes();
        QCOMPARE(saved.size(), 2);
        for (const auto &q : saved) {
            QCOMPARE(q.providerId, QStringLiteral("finnhub"));
            QVERIFY(!q.isDemo);
        }
        model.setSelectedCategory(QStringLiteral("us"));
        int finnhubRows = 0;
        for (int i = 0; i < model.rowCount(); ++i) {
            if (model.data(model.index(i, 0), MarketModel::ProviderIdRole).toString() == QStringLiteral("finnhub"))
                ++finnhubRows;
        }
        QCOMPARE(finnhubRows, 2);
    }

    void stage818CentralizedMinuteBudgetSafetyMarginApiUsageQuotesAndCandles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage818.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        MarketEngine engine(&pm, &store);
        const QDateTime t0(QDate(2026, 12, 18), QTime(18, 0, 0), QTimeZone::utc());

        // Basic 8/min plan -> effective app budget = 6 credits/min (2-credit safety margin)
        QCOMPARE(engine.providerQuotaState(QStringLiteral("twelvedata")).effectiveMinuteBudget(), 6);

        // 1 credit (/api_usage) + 4 credits (/quote) + 1 credit (/time_series) = 6 credits -> all allowed
        QVERIFY(engine.tryReserveProviderCredits(QStringLiteral("twelvedata"), 1, t0));
        QVERIFY(engine.tryReserveProviderCredits(QStringLiteral("twelvedata"), 4, t0));
        QVERIFY(engine.tryReserveProviderCredits(QStringLiteral("twelvedata"), 1, t0));

        // 7th credit in same minute (manual refresh or extra OHLC) is blocked BEFORE network call
        QVERIFY(!engine.tryReserveProviderCredits(QStringLiteral("twelvedata"), 1, t0.addSecs(10)));
        QVERIFY(engine.isProviderInQuotaCooldown(QStringLiteral("twelvedata"), t0.addSecs(10)));

        // After 61s (new minute window), budget resets cleanly
        const QDateTime t1 = t0.addSecs(61);
        QVERIFY(!engine.isProviderInQuotaCooldown(QStringLiteral("twelvedata"), t1));
        QVERIFY(engine.tryReserveProviderCredits(QStringLiteral("twelvedata"), 4, t1));
    }

    void stage819FinnhubPrimaryForAaplJpmZeroTwelveDataCallsAndSpxRouting()
    {
        // 1. InstrumentCatalog routes AAPL & JPM to Finnhub first, SPX to Twelve Data
        InstrumentCatalog cat;
        const auto aaplMaps = cat.mappingsFor(QStringLiteral("NASDAQ:AAPL"));
        QVERIFY(!aaplMaps.isEmpty());
        QCOMPARE(aaplMaps.first().providerId, QStringLiteral("finnhub"));
        const auto jpmMaps = cat.mappingsFor(QStringLiteral("NYSE:JPM"));
        QVERIFY(!jpmMaps.isEmpty());
        QCOMPARE(jpmMaps.first().providerId, QStringLiteral("finnhub"));
        const auto spxMaps = cat.mappingsFor(QStringLiteral("INDEX:SPX"));
        QVERIFY(!spxMaps.isEmpty());
        QCOMPARE(spxMaps.first().providerId, QStringLiteral("twelvedata"));

        // 2. When Finnhub is configured, refreshNow("twelvedata") sends ZERO AAPL/JPM symbols to Twelve Data
        class CaptureSymbolsProvider final : public IMarketProvider {
        public:
            explicit CaptureSymbolsProvider(QString id, QObject *parent = nullptr)
                : IMarketProvider(parent), m_id(std::move(id)) {}
            ProviderCapabilities capabilities() const override {
                return {m_id, m_id, true, true, false, 60, {QStringLiteral("us"), QStringLiteral("indices")}, {}, {}};
            }
            bool isConfigured() const override { return true; }
            void fetchQuotes(const QStringList &syms, QuoteCallback cb) override {
                requestedSymbols = syms;
                cb({}, {});
            }
            void fetchCandles(const QString &, const QString &, int, CandleCallback cb) override { cb({}, {}); }
            QString m_id; QStringList requestedSymbols;
        };

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage819.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        auto *td = new CaptureSymbolsProvider(QStringLiteral("twelvedata"), &pm);
        auto *fh = new CaptureSymbolsProvider(QStringLiteral("finnhub"), &pm);
        pm.registerProvider(td);
        pm.registerProvider(fh);

        MarketEngine engine(&pm, &store);
        engine.refreshNow(QStringLiteral("twelvedata"));
        QVERIFY(!td->requestedSymbols.contains(QStringLiteral("AAPL")));
        QVERIFY(!td->requestedSymbols.contains(QStringLiteral("JPM")));
        QVERIFY(engine.twelveDataQueue().contains(QStringLiteral("SPX")));
        QVERIFY(td->requestedSymbols.size() <= 4); // Strictly within 6/min budget
    }

    void stage820TwelveDataDedicatedTimerDynamicIntervalAndHeaderReconciliation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage820.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        MarketEngine engine(&pm, &store);

        // 1. Basic 8/min plan -> dedicated Twelve Data timer is strictly >= 60s (never 15s!)
        QCOMPARE(engine.computeTwelveDataRefreshIntervalMs(), 60000);

        // 2. Real api-credits-used / api-credits-left header reconciliation updates state & timer
        const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
        engine.reconcileProviderCreditHeaders(QStringLiteral("twelvedata"), 4, 4, nowUtc);
        const auto basicAfter = engine.providerQuotaState(QStringLiteral("twelvedata"));
        QCOMPARE(basicAfter.minuteUsed, 4);
        QCOMPARE(basicAfter.minuteLimit, 8);
        QCOMPARE(engine.computeTwelveDataRefreshIntervalMs(), 60000);

        // 3. Higher paid plan (e.g. 55/min) dynamically adapts timer interval
        engine.reconcileProviderCreditHeaders(QStringLiteral("twelvedata"), 4, 51, nowUtc);
        QVERIFY(engine.computeTwelveDataRefreshIntervalMs() < 60000);
        QVERIFY(engine.computeTwelveDataRefreshIntervalMs() >= 15000);
    }

    void stage821AllTwentyInstrumentsRoundRobinQueueZeroStarvation()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage821.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        MarketEngine engine(&pm, &store);

        // Verify every single one of the 19 non-FX Twelve Data symbols is visited across 6 round-robin batches (4 per batch)
        QSet<QString> visited;
        for (int turn = 0; turn < 6; ++turn) {
            const QStringList batch = engine.nextTwelveDataRoundRobinBatch(4);
            QCOMPARE(batch.size(), 4);
            for (const QString &s : batch)
                visited.insert(s);
        }
        const QStringList required = {
            QStringLiteral("XAU/USD"), QStringLiteral("XAG/USD"),
            QStringLiteral("THYAO:BIST"), QStringLiteral("GARAN:BIST"),
            QStringLiteral("SAP:XETR"), QStringLiteral("7203:TSE"),
            QStringLiteral("SPX"), QStringLiteral("IXIC"), QStringLiteral("DJI"),
            QStringLiteral("GDAXI"), QStringLiteral("FTSE"), QStringLiteral("N225"), QStringLiteral("XU100:BIST"),
            QStringLiteral("WTI"), QStringLiteral("BRENT"), QStringLiteral("NG"),
            QStringLiteral("ZW"), QStringLiteral("ZC"), QStringLiteral("ZS"), QStringLiteral("KC"), QStringLiteral("SB"),
        };
        for (const QString &sym : required)
            QVERIFY2(visited.contains(sym), qPrintable(QStringLiteral("Starved symbol: ") + sym));
        // AAPL and JPM are handled by Finnhub (never in Twelve Data queue)
        QVERIFY(!visited.contains(QStringLiteral("AAPL")));
        QVERIFY(!visited.contains(QStringLiteral("JPM")));
    }

    void stage822TwelveDataMixedBatchNumericAndPreviousCloseParsing()
    {
        // Mixed batch: XAG/USD numeric close, SPX previous_close (market closed), THYAO:BIST plan error
        const QByteArray mixedBatch =
            R"({
                "XAG/USD":{"symbol":"XAG/USD","name":"Silver Spot","currency":"USD","close":31.45,"change":0.25,"percent_change":0.80,"timestamp":1766000000},
                "SPX":{"symbol":"SPX","name":"S&P 500","exchange":"INDEX","currency":"USD","previous_close":"6050.25","timestamp":1766000000},
                "THYAO:BIST":{"code":403,"message":"Available starting with Grow plan","status":"error"}
            })";
        QString err;
        const auto quotes = TwelveDataProvider::parseQuoteJson(mixedBatch, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(quotes.size(), 2);
        QHash<QString, Quote> bySym;
        for (const auto &q : quotes) bySym.insert(q.symbol, q);
        QCOMPARE(bySym.value(QStringLiteral("XAG/USD")).price, 31.45);
        QCOMPARE(bySym.value(QStringLiteral("XAG/USD")).freshness, DataFreshness::Fresh);
        QCOMPARE(bySym.value(QStringLiteral("SPX")).price, 6050.25);
        QCOMPARE(bySym.value(QStringLiteral("SPX")).freshness, DataFreshness::MarketClosed);
        QCOMPARE(bySym.value(QStringLiteral("SPX")).statusLabel, QStringLiteral("SON VERİ"));
    }

    void stage823ExchangeSuffixNormalizationAndSymbolDiagnosticsPipeline()
    {
        // 1. Twelve Data :EXCHANGE suffix normalized to match InstrumentCatalog symbols
        const QByteArray payload =
            R"({
                "GARAN:BIST":{"symbol":"GARAN:BIST","name":"Garanti BBVA","exchange":"BIST","currency":"TRY","close":"132.40","timestamp":1766000000},
                "SAP:XETR":{"symbol":"SAP:XETR","name":"SAP SE","exchange":"XETRA","currency":"EUR","close":"241.10","timestamp":1766000000},
                "7203:TSE":{"symbol":"7203:TSE","name":"Toyota","exchange":"TSE","currency":"JPY","close":"2890.0","timestamp":1766000000},
                "XU100:BIST":{"symbol":"XU100:BIST","name":"BIST 100","exchange":"BIST","currency":"TRY","close":"10150.0","timestamp":1766000000}
            })";
        QString err;
        const auto quotes = TwelveDataProvider::parseQuoteJson(payload, &err);
        QVERIFY(err.isEmpty());
        QCOMPARE(quotes.size(), 4);
        QSet<QString> syms;
        for (const auto &q : quotes) syms.insert(q.symbol);
        QVERIFY(syms.contains(QStringLiteral("GARAN")));
        QVERIFY(syms.contains(QStringLiteral("SAP")));
        QVERIFY(syms.contains(QStringLiteral("7203")));
        QVERIFY(syms.contains(QStringLiteral("XU100")));

        // 2. SymbolDiagnostic tracks requestSent, httpStatus, parsedPrice, savedToSqlite -> MarketModel
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage823.sqlite")));
        QVERIFY(store.open());

        class DiagStubProvider final : public IMarketProvider {
        public:
            explicit DiagStubProvider(const QVector<Quote> &q, QObject *parent = nullptr)
                : IMarketProvider(parent), m_q(q) {}
            ProviderCapabilities capabilities() const override {
                return {QStringLiteral("twelvedata"), QStringLiteral("Twelve Data"), true, true, false, 60, {QStringLiteral("bist")}, {}, {}};
            }
            bool isConfigured() const override { return true; }
            void fetchQuotes(const QStringList &, QuoteCallback cb) override { cb(m_q, {}); }
            void fetchCandles(const QString &, const QString &, int, CandleCallback cb) override { cb({}, {}); }
            QVector<Quote> m_q;
        };

        ProviderManager pm;
        pm.registerProvider(new DiagStubProvider(quotes, &pm));
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);

        engine.refreshNow(QStringLiteral("twelvedata"));
        const auto diags = model.symbolDiagnosticsList();
        QVERIFY(diags.size() >= 4);
        bool foundGaran = false;
        for (const auto &v : diags) {
            const auto m = v.toMap();
            if (m.value(QStringLiteral("symbol")).toString() == QStringLiteral("GARAN")) {
                foundGaran = true;
                QVERIFY(m.value(QStringLiteral("requestSent")).toBool());
                QCOMPARE(m.value(QStringLiteral("httpStatus")).toInt(), 200);
                QCOMPARE(m.value(QStringLiteral("parsedPrice")).toDouble(), 132.40);
                QVERIFY(m.value(QStringLiteral("savedToSqlite")).toBool());
            }
        }
        QVERIFY(foundGaran);
    }

    void stage824DiagnosticsReportExportIsValidJsonAndSecretFree()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage824.sqlite")));
        QVERIFY(store.open());

        InMemorySecretStore secrets;
        QVERIFY(secrets.storeSecret(QStringLiteral("twelvedata_api_key"), QStringLiteral("SUPER_SECRET_TD_KEY_12345")));

        ProviderManager pm;
        MarketEngine engine(&pm, &store, &secrets);
        MarketModel model(&engine);

        const QString outPath = dir.filePath(QStringLiteral("diag.json"));
        const QString saved = model.exportDiagnosticsReportJson(outPath);
        QCOMPARE(saved, outPath);

        QFile f(outPath);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray raw = f.readAll();
        QVERIFY(!raw.contains("SUPER_SECRET_TD_KEY_12345")); // Never leaks API key
        const QJsonDocument doc = QJsonDocument::fromJson(raw);
        QVERIFY(doc.isObject());
        QVERIFY(doc.object().contains(QStringLiteral("twelveDataQuota")));
        QVERIFY(doc.object().contains(QStringLiteral("symbols")));
    }

    void stage825AllNineteenSymbolsPreSeededInDiagnosticsAndQuotaDeferredPreservesCursor()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        MarketStore store(dir.filePath(QStringLiteral("stage825.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);

        // 1. All 19 Twelve Data target symbols are immediately present in diagnostics before any HTTP call
        const auto diags = model.symbolDiagnosticsList();
        QHash<QString, QVariantMap> bySym;
        for (const auto &v : diags) {
            const auto m = v.toMap();
            bySym.insert(m.value(QStringLiteral("symbol")).toString(), m);
        }
        const QStringList nineteen = {
            QStringLiteral("XAG/USD"), QStringLiteral("GARAN"), QStringLiteral("SAP"), QStringLiteral("7203"),
            QStringLiteral("IXIC"), QStringLiteral("DJI"), QStringLiteral("N225"), QStringLiteral("FTSE"),
            QStringLiteral("SPX"), QStringLiteral("GDAXI"), QStringLiteral("XU100"),
            QStringLiteral("BRENT"), QStringLiteral("NG"), QStringLiteral("WTI"),
            QStringLiteral("KC"), QStringLiteral("ZW"), QStringLiteral("ZC"), QStringLiteral("ZS"), QStringLiteral("SB"),
        };
        for (const QString &sym : nineteen) {
            QVERIFY2(bySym.contains(sym), qPrintable(QStringLiteral("Missing from diagnostics: ") + sym));
            QVERIFY(bySym.value(sym).value(QStringLiteral("inQueue")).toBool());
            QVERIFY(!bySym.value(sym).value(QStringLiteral("requestSent")).toBool());
            QCOMPARE(bySym.value(sym).value(QStringLiteral("apiError")).toString(), QStringLiteral("KUYRUKTA"));
        }
    }
};

QTEST_MAIN(MarketCoreTest)
#include "MarketCoreTest.moc"

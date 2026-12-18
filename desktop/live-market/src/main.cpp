#include "FinancialChartItem.h"
#include "KWalletSecretStore.h"
#include "MarketEngine.h"
#include "MarketModel.h"
#include "MarketStore.h"
#include "ProviderManager.h"
#include "Providers.h"

#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QNetworkAccessManager>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>

using namespace Zethropol::LiveMarket;

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("zethropol-live-market"));
    app.setApplicationDisplayName(QStringLiteral("Zethropol Canlı Piyasa Değerleri"));
    app.setApplicationVersion(QStringLiteral("0.1.0"));
    app.setOrganizationName(QStringLiteral("Zethropol"));
    app.setDesktopFileName(QStringLiteral("org.zethropol.livemarket"));
    app.setWindowIcon(QIcon(QStringLiteral(":/live-market/data/zethropol-live-market.png")));

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    MarketStore store(dataDir + QStringLiteral("/live-market.sqlite"));
    if (store.open()) {
        // Stage 8.7: Purge any legacy DEMO records from prior versions while preserving all real data & user settings/portfolios.
        store.purgeDemoData();
    }

    QNetworkAccessManager nam;
    KWalletSecretStore secretStore;
    ProviderManager providerManager;
    // Stage 8.6: Production uses strictly real providers — DemoMarketProvider is never registered in production.
    providerManager.registerProvider(new BitstampProvider(&nam, &providerManager));
    providerManager.registerProvider(new CryptoComProvider(&nam, &providerManager));
    providerManager.registerProvider(new FrankfurterProvider(&nam, &providerManager));
    providerManager.registerProvider(new YahooFinanceProvider(&nam, &providerManager));
    providerManager.registerProvider(new BinanceProvider(&nam, &providerManager));
    providerManager.registerProvider(new KrakenProvider(&nam, &providerManager));
    providerManager.registerProvider(new TwelveDataProvider(&nam, &secretStore, &providerManager));
    providerManager.registerProvider(new FinnhubProvider(&nam, &secretStore, &providerManager));

    MarketEngine engine(&providerManager, &store, &secretStore, &nam);
    MarketModel model(&engine);
    engine.start();

    qmlRegisterType<FinancialChartItem>("Zethropol.LiveMarket", 1, 0, "FinancialChartItem");

    QQmlApplicationEngine qmlEngine;
    qmlEngine.rootContext()->setContextProperty(QStringLiteral("MarketModel"), &model);
    qmlEngine.loadFromModule(QStringLiteral("Zethropol.LiveMarket"), QStringLiteral("Main"));
    if (qmlEngine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}

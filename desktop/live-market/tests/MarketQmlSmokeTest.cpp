#include "FinancialChartItem.h"
#include "MarketEngine.h"
#include "MarketModel.h"
#include "MarketStore.h"
#include "ProviderManager.h"
#include "Providers.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace Zethropol::LiveMarket;

class MarketQmlSmokeTest : public QObject {
    Q_OBJECT
private slots:
    void mainDashboardLoadsWithoutErrors()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
        QCoreApplication::setOrganizationDomain(QStringLiteral("zethropol.org"));
        QCoreApplication::setApplicationName(QStringLiteral("ZethropolLiveMarket"));

        QTemporaryDir dir;
        MarketStore store(dir.filePath(QStringLiteral("smoke.sqlite")));
        QVERIFY(store.open());

        ProviderManager pm;
        pm.registerProvider(new DemoMarketProvider(&pm));
        MarketEngine engine(&pm, &store);
        MarketModel model(&engine);
        engine.start();

        qmlRegisterType<FinancialChartItem>("Zethropol.LiveMarket", 1, 0, "FinancialChartItem");

        QQmlApplicationEngine qml;
        qml.rootContext()->setContextProperty(QStringLiteral("MarketModel"), &model);
        qml.loadFromModule(QStringLiteral("Zethropol.LiveMarket"), QStringLiteral("Main"));

        QVERIFY2(!qml.rootObjects().isEmpty(), "Main.qml failed to load");
        QObject *root = qml.rootObjects().first();
        QCOMPARE(root->property("title").toString(), QStringLiteral("Zethropol Canlı Piyasa Değerleri"));

        // Test every sidebar category navigation item
        const QStringList categories = {
            QStringLiteral("crypto"), QStringLiteral("forex"), QStringLiteral("metals"),
            QStringLiteral("bist"), QStringLiteral("us"), QStringLiteral("eu"),
            QStringLiteral("asia"), QStringLiteral("indices"), QStringLiteral("energy"),
            QStringLiteral("agriculture"), QStringLiteral("economic"), QStringLiteral("all"),
        };

        // Start from a non-dashboard view ("alerts") to verify sidebar switches viewMode back!
        root->setProperty("viewMode", QStringLiteral("alerts"));
        auto *win = qobject_cast<QQuickWindow *>(root);
        QVERIFY(win != nullptr);
        std::function<QQuickItem *(QQuickItem *, const QString &)> findQuickItem =
            [&](QQuickItem *node, const QString &name) -> QQuickItem * {
            if (!node) return nullptr;
            if (node->objectName() == name) return node;
            for (QQuickItem *child : node->childItems()) {
                if (auto *hit = findQuickItem(child, name))
                    return hit;
            }
            return nullptr;
        };
        for (const QString &cat : categories) {
            QQuickItem *item = findQuickItem(win->contentItem(), QStringLiteral("sidebarCategory_") + cat);
            QVERIFY2(item != nullptr, qPrintable(QStringLiteral("Missing sidebar item: ") + cat));
            QVERIFY(QMetaObject::invokeMethod(item, "activateCategory"));
            QCOMPARE(model.selectedCategory(), cat);
            if (cat == QStringLiteral("economic")) {
                QCOMPARE(root->property("viewMode").toString(), QStringLiteral("calendar"));
            } else {
                QCOMPARE(root->property("viewMode").toString(), QStringLiteral("dashboard"));
            }
            QVERIFY(item->property("active").toBool());
        }

        // Verify top toolbar buttons stay on a SINGLE HORIZONTAL ROW and never overflow at 960, 1150, 1280, 1600, 1920px
        QQuickItem *dashBtn = findQuickItem(win->contentItem(), QStringLiteral("navDashboardButton"));
        QQuickItem *refreshBtn = findQuickItem(win->contentItem(), QStringLiteral("refreshButton"));
        QQuickItem *marketStatusPanel = findQuickItem(win->contentItem(), QStringLiteral("marketStatusPanel"));
        QQuickItem *marketStatusFlickable = findQuickItem(win->contentItem(), QStringLiteral("marketStatusFlickable"));
        QVERIFY2(dashBtn != nullptr && refreshBtn != nullptr, "Missing toolbar buttons");
        QVERIFY2(marketStatusPanel != nullptr && marketStatusFlickable != nullptr, "Missing market status panel");
        QVERIFY(marketStatusPanel->clip());
        QVERIFY(marketStatusFlickable->clip());

        // Seed long Turkish (AA) and English (ECB) news items in SQLite to test real multi-line news cards & scrolling
        QVector<NewsItem> seedNews;
        for (int i = 0; i < 8; ++i) {
            NewsItem trItem;
            trItem.dedupKey = QStringLiteral("smoke-tr-%1").arg(i);
            trItem.title = QStringLiteral("Türkiye Cumhuriyet Merkez Bankası ve Borsa İstanbul küresel piyasalardaki dalgalanmalar karşısında yeni likidite düzenlemesini açıkladı (%1)").arg(i + 1);
            trItem.summary = QStringLiteral("Anadolu Ajansı Ekonomi servisinden alınan kapsamlı değerlendirmeye göre bankacılık sektörü ve ihracat odaklı sanayi hisselerinde işlem hacmi belirgin biçimde arttı.");
            trItem.source = QStringLiteral("Anadolu Ajansı Ekonomi Servisi");
            trItem.url = QStringLiteral("https://www.aa.com.tr/tr/ekonomi/test-%1").arg(i);
            trItem.publishedUtc = QDateTime::currentDateTimeUtc().addSecs(-i * 300);
            trItem.language = QStringLiteral("tr");
            trItem.country = QStringLiteral("TR");
            trItem.category = QStringLiteral("economy");
            trItem.importance = QStringLiteral("high");
            trItem.isDemo = false;
            seedNews.append(trItem);

            NewsItem enItem;
            enItem.dedupKey = QStringLiteral("smoke-en-%1").arg(i);
            enItem.title = QStringLiteral("European Central Bank Governing Council monetary policy decision and macroeconomic projections for the euro area (%1)").arg(i + 1);
            enItem.summary = QStringLiteral("The Governing Council decided to keep key ECB interest rates unchanged while continuing to monitor inflation dynamics, wage growth, and financial transmission conditions.");
            enItem.source = QStringLiteral("ECB Press Releases Official Feed");
            enItem.url = QStringLiteral("https://www.ecb.europa.eu/press/pr/test-%1").arg(i);
            enItem.publishedUtc = QDateTime::currentDateTimeUtc().addSecs(-(i * 300 + 120));
            enItem.language = QStringLiteral("en");
            enItem.country = QStringLiteral("EU");
            enItem.category = QStringLiteral("economy");
            enItem.importance = QStringLiteral("medium");
            enItem.isDemo = false;
            seedNews.append(enItem);
        }
        QVERIFY(store.upsertNewsItems(seedNews));
        model.setNewsFilter(QStringLiteral("all"), QStringLiteral("all"), QStringLiteral("all"));
        QVERIFY(model.newsList().size() >= 16);

        root->setProperty("viewMode", QStringLiteral("news"));
        QQuickItem *newsCenterPanel = findQuickItem(win->contentItem(), QStringLiteral("newsCenterPanel"));
        QQuickItem *newsFilterRow = findQuickItem(win->contentItem(), QStringLiteral("newsFilterRow"));
        QQuickItem *newsListView = findQuickItem(win->contentItem(), QStringLiteral("newsListView"));
        QVERIFY2(newsCenterPanel != nullptr && newsFilterRow != nullptr && newsListView != nullptr, "Missing News Center components");
        QVERIFY(newsCenterPanel->clip());
        QVERIFY(newsListView->clip());

        for (int testW : {960, 1150, 1280, 1600, 1920}) {
            const int testH = (testW == 1920) ? 1080 : 820;
            win->resize(testW, testH);
            QCoreApplication::processEvents();

            // 1. Top toolbar single-row check
            const QPointF dashPos = dashBtn->mapToScene(QPointF(0, 0));
            const QPointF refreshPos = refreshBtn->mapToScene(QPointF(0, 0));
            const QPointF refreshRight = refreshBtn->mapToScene(QPointF(refreshBtn->width(), 0));
            QVERIFY2(std::abs(dashPos.y() - refreshPos.y()) < 2.0,
                     qPrintable(QStringLiteral("Toolbar wrapped vertically at width %1: dashY=%2 refreshY=%3")
                                    .arg(testW).arg(dashPos.y()).arg(refreshPos.y())));
            QVERIFY2(refreshRight.x() <= testW + 1.0,
                     qPrintable(QStringLiteral("refreshButton overflowed at width %1: right=%2").arg(testW).arg(refreshRight.x())));
            QVERIFY(refreshBtn->isVisible());
            QVERIFY(refreshBtn->isEnabled());

            // 2. Bottom-left Piyasa Durumu panel containment check
            const QPointF statusRight = marketStatusPanel->mapToScene(QPointF(marketStatusPanel->width(), 0));
            QQuickItem *sessionItem = findQuickItem(marketStatusPanel, QStringLiteral("marketSessionItem"));
            QVERIFY2(sessionItem != nullptr, "Missing marketSessionItem");
            const QPointF sessionRight = sessionItem->mapToScene(QPointF(sessionItem->width(), 0));
            QVERIFY2(sessionRight.x() <= statusRight.x() + 1.0,
                     qPrintable(QStringLiteral("marketSessionItem overflowed at width %1: itemRight=%2 panelRight=%3")
                                    .arg(testW).arg(sessionRight.x()).arg(statusRight.x())));

            // 3. News Center panel & scrollable ListView containment check
            const QPointF filterBottom = newsFilterRow->mapToScene(QPointF(0, newsFilterRow->height()));
            const QPointF listTop = newsListView->mapToScene(QPointF(0, 0));
            const QPointF listRight = newsListView->mapToScene(QPointF(newsListView->width(), 0));
            QVERIFY2(filterBottom.y() <= listTop.y() + 1.0,
                     qPrintable(QStringLiteral("newsFilterRow overlapped newsListView at width %1").arg(testW)));
            QVERIFY2(listRight.x() <= testW + 1.0,
                     qPrintable(QStringLiteral("newsListView overflowed window at width %1: right=%2").arg(testW).arg(listRight.x())));
            QVERIFY2(newsListView->height() >= 300.0,
                     qPrintable(QStringLiteral("newsListView height too small at width %1: h=%2").arg(testW).arg(newsListView->height())));
            QVERIFY2(newsListView->property("contentHeight").toDouble() > newsListView->height(),
                     "newsListView should be vertically scrollable for 16 multi-line news items");

            QQuickItem *firstCard = findQuickItem(newsListView, QStringLiteral("newsCardItem"));
            QVERIFY2(firstCard != nullptr, "Missing newsCardItem delegate");
            QVERIFY2(firstCard->width() <= newsListView->width() + 1.0,
                     qPrintable(QStringLiteral("newsCardItem overflowed list width at %1").arg(testW)));
            QVERIFY2(firstCard->height() >= 60.0,
                     qPrintable(QStringLiteral("newsCardItem did not expand for multi-line content: h=%1").arg(firstCard->height())));
        }

        // 4. Verify news filter still works
        model.setNewsFilter(QStringLiteral("tr"), QStringLiteral("TR"), QStringLiteral("all"));
        QCoreApplication::processEvents();
        QCOMPARE(model.newsList().size(), 8);
    }
};

QTEST_MAIN(MarketQmlSmokeTest)
#include "MarketQmlSmokeTest.moc"

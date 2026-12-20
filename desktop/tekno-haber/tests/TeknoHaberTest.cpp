#include "NewsFilter.h"
#include "RssParser.h"

#include <QtTest/QtTest>

using namespace zethropol::teknohaber;

class TeknoHaberTest : public QObject {
    Q_OBJECT

private slots:
    void testPromoBlacklistExcludesConsumerNoise() {
        QVERIFY(NewsFilter::isPromotionalOrConsumerNoise(
            "Yeni Akıllı Telefon İnceleme ve Kutu Açılışı", "Fiyatı belli oldu"));
        QVERIFY(NewsFilter::isPromotionalOrConsumerNoise(
            "Best Laptops Buying Guide 2026", "Top deals and discounts"));
        QVERIFY(!NewsFilter::isPromotionalOrConsumerNoise(
            "Linux Kernel 7.0 Introduces Major Scheduler Architecture Breakthrough",
            "Open source developers merged new real-time scheduling improvements."));
    }

    void testRelevanceAndCategory() {
        const QString title = "New Quantum Cryptography Breakthrough Published";
        const QString sum = "Researchers demonstrate post-quantum security protocol.";
        QVERIFY(NewsFilter::computeRelevanceScore(title, sum) > 15);
        QCOMPARE(NewsFilter::inferCategory(title, sum), QString("Güvenlik"));
    }

    void testRssParserFiltersNoiseAndKeepsSignal() {
        const QByteArray sampleRss = R"(<?xml version="1.0" encoding="UTF-8"?>
<rss version="2.0"><channel>
  <item>
    <title>Best Phones Buying Guide 2026</title>
    <link>https://example.com/promo</link>
    <description>Top discounts and phone deals.</description>
  </item>
  <item>
    <title>Open Source Rust Compiler Achieves 40% Faster Builds</title>
    <link>https://example.com/rust-compiler</link>
    <description>&lt;p&gt;New parallel frontend for Linux and x86-64.&lt;/p&gt;</description>
    <pubDate>Sun, 20 Dec 2026 20:00:00 GMT</pubDate>
  </item>
</channel></rss>)";

        const auto items = RssParser::parseFeed(sampleRss, "Ars Technica", "en");
        QCOMPARE(items.size(), 1);
        QCOMPARE(items[0].sourceName, QString("Ars Technica"));
        QCOMPARE(items[0].sourceLang, QString("en"));
        QCOMPARE(items[0].url, QString("https://example.com/rust-compiler"));
        QVERIFY(!items[0].summary.contains("<p>"));
    }
};

QTEST_MAIN(TeknoHaberTest)
#include "TeknoHaberTest.moc"

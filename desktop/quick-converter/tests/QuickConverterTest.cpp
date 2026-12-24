#include "ConversionEngine.h"
#include "ConverterStrip.h"
#include "CurrencyProvider.h"

#include <QDate>
#include <QTimeZone>
#include <QtTest/QtTest>

using namespace zethropol::converter;

class QuickConverterTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_currency.setOfflineOnly(true);
        m_currency.setCustomRates({
            {QStringLiteral("USD"), 1.0},
            {QStringLiteral("TRY"), 35.0},
            {QStringLiteral("EUR"), 0.90},
            {QStringLiteral("GBP"), 0.80},
        }, QStringLiteral("Test kuru"));

        m_engine.setCurrencyProvider(&m_currency);
        m_engine.setDefaultCurrency(QStringLiteral("TRY"));
        m_engine.setLocalTimeZone(QTimeZone("Europe/Istanbul"));
        m_engine.setReferenceDate(QDate(2026, 12, 24));
    }

    void testCurrencyConversions() {
        const auto r1 = m_engine.evaluate(QStringLiteral("15 usd"));
        QVERIFY(r1.ok);
        QCOMPARE(r1.category, ConversionCategory::Currency);
        QCOMPARE(r1.primary.copyValue, QStringLiteral("525 TRY"));
        QCOMPARE(r1.primary.displayText, QStringLiteral("525 ₺"));

        const auto r2 = m_engine.evaluate(QStringLiteral("$10"));
        QVERIFY(r2.ok);
        QCOMPARE(r2.primary.copyValue, QStringLiteral("350 TRY"));

        const auto r3 = m_engine.evaluate(QStringLiteral("90 euro kaç usd"));
        QVERIFY(r3.ok);
        QCOMPARE(r3.primary.copyValue, QStringLiteral("100 USD"));

        const auto r4 = m_engine.evaluate(QStringLiteral("2,5 usd"));
        QVERIFY(r4.ok);
        QCOMPARE(r4.primary.copyValue, QStringLiteral("87.5 TRY"));
    }

    void testDataSizeAndBandwidth() {
        const auto r1 = m_engine.evaluate(QStringLiteral("2.5 gb"));
        QVERIFY(r1.ok);
        QCOMPARE(r1.category, ConversionCategory::DataSize);
        QCOMPARE(r1.primary.copyValue, QStringLiteral("2500 MB"));
        QVERIFY(r1.alternatives.size() >= 2);
        QVERIFY(r1.alternatives.at(0).displayText.contains(QStringLiteral("MiB")));

        const auto r2 = m_engine.evaluate(QStringLiteral("2,5 gb to mib"));
        QVERIFY(r2.ok);
        QVERIFY(r2.primary.copyValue.startsWith(QStringLiteral("2384.18")));

        const auto r3 = m_engine.evaluate(QStringLiteral("100 mbps"));
        QVERIFY(r3.ok);
        QCOMPARE(r3.primary.copyValue, QStringLiteral("12.5 MB/s"));

        const auto r4 = m_engine.evaluate(QStringLiteral("12.5 MB/s"));
        QVERIFY(r4.ok);
        QCOMPARE(r4.primary.copyValue, QStringLiteral("100 Mbps"));
    }

    void testTimeZoneConversions() {
        const auto r1 = m_engine.evaluate(QStringLiteral("1800 utc"));
        QVERIFY(r1.ok);
        QCOMPARE(r1.category, ConversionCategory::TimeZone);
        QCOMPARE(r1.primary.copyValue, QStringLiteral("21:00"));

        const auto r2 = m_engine.evaluate(QStringLiteral("18:00 utc to est"));
        QVERIFY(r2.ok);
        QCOMPARE(r2.primary.copyValue, QStringLiteral("13:00"));

        const auto r3 = m_engine.evaluate(QStringLiteral("6pm utc"));
        QVERIFY(r3.ok);
        QCOMPARE(r3.primary.copyValue, QStringLiteral("21:00"));
    }

    void testLengthMassVolumeTempSpeed() {
        const auto inch = m_engine.evaluate(QStringLiteral("14.5 inch"));
        QVERIFY(inch.ok);
        QCOMPARE(inch.category, ConversionCategory::Length);
        QCOMPARE(inch.primary.copyValue, QStringLiteral("36.83 cm"));

        const auto inchTr = m_engine.evaluate(QStringLiteral("14,5 inç"));
        QVERIFY(inchTr.ok);
        QCOMPARE(inchTr.primary.copyValue, QStringLiteral("36.83 cm"));

        const auto temp = m_engine.evaluate(QStringLiteral("100 c to f"));
        QVERIFY(temp.ok);
        QCOMPARE(temp.category, ConversionCategory::Temperature);
        QCOMPARE(temp.primary.copyValue, QStringLiteral("212 °F"));

        const auto mass = m_engine.evaluate(QStringLiteral("10 kg to g"));
        QVERIFY(mass.ok);
        QCOMPARE(mass.primary.copyValue, QStringLiteral("10000 g"));

        const auto vol = m_engine.evaluate(QStringLiteral("250 ml to l"));
        QVERIFY(vol.ok);
        QCOMPARE(vol.primary.copyValue, QStringLiteral("0.25 L"));

        const auto spd = m_engine.evaluate(QStringLiteral("36 km/h to m/s"));
        QVERIFY(spd.ok);
        QCOMPARE(spd.primary.copyValue, QStringLiteral("10 m/s"));
    }

    void testNumberBaseAndScreen() {
        const auto hex = m_engine.evaluate(QStringLiteral("0xff"));
        QVERIFY(hex.ok);
        QCOMPARE(hex.category, ConversionCategory::NumberBase);
        QCOMPARE(hex.primary.copyValue, QStringLiteral("255"));

        const auto toHex = m_engine.evaluate(QStringLiteral("255 to hex"));
        QVERIFY(toHex.ok);
        QCOMPARE(toHex.primary.copyValue, QStringLiteral("0xFF"));

        const auto screen = m_engine.evaluate(QStringLiteral("1920x1080"));
        QVERIFY(screen.ok);
        QCOMPARE(screen.category, ConversionCategory::Screen);
        QCOMPARE(screen.primary.copyValue, QStringLiteral("16:9"));
        QVERIFY(screen.primary.displayText.contains(QStringLiteral("Full HD")));
    }

    void testMathAndPercentages() {
        const auto m1 = m_engine.evaluate(QStringLiteral("(15 + 25) * 3"));
        QVERIFY(m1.ok);
        QCOMPARE(m1.category, ConversionCategory::Math);
        QCOMPARE(m1.primary.copyValue, QStringLiteral("120"));

        const auto m2 = m_engine.evaluate(QStringLiteral("2^10"));
        QVERIFY(m2.ok);
        QCOMPARE(m2.primary.copyValue, QStringLiteral("1024"));

        const auto m3 = m_engine.evaluate(QStringLiteral("sqrt(144)"));
        QVERIFY(m3.ok);
        QCOMPARE(m3.primary.copyValue, QStringLiteral("12"));

        const auto m4 = m_engine.evaluate(QStringLiteral("15% of 2400"));
        QVERIFY(m4.ok);
        QCOMPARE(m4.primary.copyValue, QStringLiteral("360"));

        const auto m5 = m_engine.evaluate(QStringLiteral("2400 + 18%"));
        QVERIFY(m5.ok);
        QCOMPARE(m5.primary.copyValue, QStringLiteral("2832"));
    }

    void testEmptyAndStripPosition() {
        const auto empty = m_engine.evaluate(QStringLiteral("   "));
        QVERIFY(!empty.ok);
        QCOMPARE(empty.category, ConversionCategory::Empty);

        const QPoint pos = ConverterStrip::computeCenteredPosition(QSize(640, 60), QRect(0, 0, 1920, 1080));
        QCOMPARE(pos.x(), 640);
        QCOMPARE(pos.y(), 259);
    }

private:
    CurrencyProvider m_currency;
    ConversionEngine m_engine;
};

QTEST_MAIN(QuickConverterTest)
#include "QuickConverterTest.moc"

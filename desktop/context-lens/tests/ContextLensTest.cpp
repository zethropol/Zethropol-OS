#include "ContextAnalyzer.h"
#include "HybridResolver.h"
#include "LensPopup.h"

#include <QSignalSpy>
#include <QtTest/QtTest>

using namespace zethropol::lens;

class ContextLensTest : public QObject {
    Q_OBJECT

private slots:
    void testQrUrlAndWifi() {
        const auto urlQr = ContextAnalyzer::analyzeQrPayload(QStringLiteral("https://zethropol.org/docs"));
        QVERIFY(urlQr.has_value());
        QCOMPARE(urlQr->kind, ContextKind::QrCode);
        QCOMPARE(urlQr->actionUrl, QStringLiteral("https://zethropol.org/docs"));
        QVERIFY(urlQr->title.contains(QStringLiteral("zethropol.org")));

        const auto wifiQr = ContextAnalyzer::analyzeQrPayload(QStringLiteral("WIFI:T:WPA;S:ZethNet;P:Secret123;;"));
        QVERIFY(wifiQr.has_value());
        QCOMPARE(wifiQr->kind, ContextKind::QrCode);
        QVERIFY(wifiQr->actionUrl.isEmpty());
        QVERIFY(wifiQr->body.contains(QStringLiteral("ZethNet")));
    }

    void testLocalGlossaryAndDictionary() {
        const auto ebpf = ContextAnalyzer::analyzeLocalInstant(QStringLiteral("eBPF"));
        QVERIFY(ebpf.has_value());
        QCOMPARE(ebpf->kind, ContextKind::Definition);
        QCOMPARE(ebpf->source, ResolveSource::Local);
        QVERIFY(ebpf->body.contains(QStringLiteral("Linux")));

        const auto word = ContextAnalyzer::analyzeLocalInstant(QStringLiteral("privacy"));
        QVERIFY(word.has_value());
        QCOMPARE(word->kind, ContextKind::Translation);
        QCOMPARE(word->body, QStringLiteral("gizlilik"));
    }

    void testColorAndTimestamp() {
        const auto color = ContextAnalyzer::analyzeLocalInstant(QStringLiteral("#3b82f6"));
        QVERIFY(color.has_value());
        QCOMPARE(color->kind, ContextKind::ColorCode);
        QVERIFY(color->body.contains(QStringLiteral("RGB(59, 130, 246)")));

        const auto ts = ContextAnalyzer::analyzeLocalInstant(QStringLiteral("1735050000"));
        QVERIFY(ts.has_value());
        QCOMPARE(ts->kind, ContextKind::Timestamp);
        QVERIFY(ts->body.contains(QStringLiteral("2024-12-24")));
    }

    void testOfflineHybridFallback() {
        HybridResolver resolver;
        resolver.setOfflineOnly(true);
        QSignalSpy spy(&resolver, &HybridResolver::resolved);

        resolver.resolveText(QStringLiteral("Unrecognized custom sentence for offline test"), false);
        QCOMPARE(spy.count(), 1);
        const auto res = spy.takeFirst().at(0).value<LensResult>();
        QCOMPARE(res.kind, ContextKind::PlainText);
        QCOMPARE(res.source, ResolveSource::HybridFallback);
    }

    void testPopupClampingAndRender() {
        const QRect bounds(0, 0, 1920, 1080);
        const QSize size(360, 200);
        const QPoint nearEdge = LensPopup::computeClampedPosition(QPoint(1900, 1060), size, bounds);
        QVERIFY(nearEdge.x() + size.width() <= bounds.right());
        QVERIFY(nearEdge.y() + size.height() <= bounds.bottom());

        LensPopup popup;
        LensResult res;
        res.badge = QStringLiteral("TANIM");
        res.sourceLabel = QStringLiteral("Yerel");
        res.title = QStringLiteral("MVP");
        res.body = QStringLiteral("Minimum Viable Product");
        res.copyText = res.body;
        popup.setResult(res);
        popup.showNearCursor(QPoint(400, 300));
        QVERIFY(popup.isVisible());
        popup.close();
    }
};

QTEST_MAIN(ContextLensTest)
#include "ContextLensTest.moc"

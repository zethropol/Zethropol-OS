#include "ChannelManager.h"
#include "EpgManager.h"
#include "MpvItem.h"
#include "StreamResolver.h"

#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtQml>
#include <QtTest>

#include <clocale>

using namespace zethropol::tv;

namespace {

QQuickItem *findVisualItemByObjectName(QQuickItem *root, const QString &name)
{
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    const QList<QQuickItem *> children = root->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = findVisualItemByObjectName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

class TvQmlSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        std::setlocale(LC_NUMERIC, "C");
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        qmlRegisterType<MpvItem>("Zethropol.TV", 1, 0, "MpvItem");
    }

    void mainQmlLoadsWithPointingHandCursorSingleClickSwitchAndEpgFallback()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ChannelManager channels(tempDir.path());
        EpgManager epg(true);
        StreamResolver resolver;

        QQmlApplicationEngine engine;
        QList<QQmlError> warnings;
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [&warnings](const QList<QQmlError> &errs) { warnings.append(errs); });

        engine.rootContext()->setContextProperty(QStringLiteral("ChannelBridge"), &channels);
        engine.rootContext()->setContextProperty(QStringLiteral("EpgBridge"), &epg);
        engine.rootContext()->setContextProperty(QStringLiteral("StreamResolverBridge"), &resolver);

        engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Zethropol/TV/qml/Main.qml")));
        QVERIFY2(!engine.rootObjects().isEmpty(), "Main.qml failed to instantiate");
        QVERIFY2(warnings.isEmpty(), qPrintable(QStringLiteral("Unexpected QML warnings count: %1").arg(warnings.count())));

        auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(win, 5000));
        QCoreApplication::processEvents();

        auto *sidebar = findVisualItemByObjectName(win->contentItem(), QStringLiteral("channelSidebar"));
        auto *epgBar = findVisualItemByObjectName(win->contentItem(), QStringLiteral("epgTimelineBar"));
        auto *osdBar = findVisualItemByObjectName(win->contentItem(), QStringLiteral("videoOsdBar"));
        auto *mpv = qobject_cast<MpvItem *>(findVisualItemByObjectName(win->contentItem(), QStringLiteral("tvMpvPlayer")));
        QVERIFY(sidebar != nullptr);
        QVERIFY(epgBar != nullptr);
        QVERIFY(osdBar != nullptr);
        QVERIFY(mpv != nullptr);
        QCOMPARE(mpv->mirrorVertically(), false);
        QCOMPARE(mpv->configuredAudioOutput(), QStringLiteral("pipewire,pulse,alsa"));
        QCOMPARE(mpv->configuredAudioClientName(), QStringLiteral("Zethropol TV"));
        QVERIFY(mpv->volume() > 0);
        QCOMPARE(mpv->muted(), false);
        QVERIFY(!mpv->audioStatus().isEmpty());

        // Verify horizontal category chips bar exists and stays overflow-safe
        auto *catFlick = findVisualItemByObjectName(sidebar, QStringLiteral("categoryChipsFlickable"));
        QVERIFY(catFlick != nullptr);
        QCOMPARE(catFlick->clip(), true);

        // Verify channel row delegate MouseArea has hoverEnabled=true and Qt.PointingHandCursor
        QQuickItem *row0Mouse = nullptr;
        QQuickItem *row1Mouse = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (row0Mouse = findVisualItemByObjectName(sidebar, QStringLiteral("channelRowMouseArea_0"))) != nullptr
                && (row1Mouse = findVisualItemByObjectName(sidebar, QStringLiteral("channelRowMouseArea_1"))) != nullptr,
            3000);
        QCOMPARE(row0Mouse->property("hoverEnabled").toBool(), true);
        QCOMPARE(row0Mouse->cursor().shape(), Qt::PointingHandCursor);
        QCOMPARE(row1Mouse->cursor().shape(), Qt::PointingHandCursor);

        // Single-click channel row 0 (TRT 1, has Turkish EPG) -> switches immediately and shows live EPG
        QSignalSpy selectSpy(&channels, &ChannelManager::channelSelected);
        const QPointF p0 = row0Mouse->mapToScene(QPointF(row0Mouse->width() * 0.35, row0Mouse->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, p0.toPoint());
        QCoreApplication::processEvents();

        QCOMPARE(selectSpy.count(), 1);
        QCOMPARE(channels.currentChannelNumber(), 1);
        QCOMPARE(channels.currentChannelName(), QStringLiteral("TRT 1"));
        QVERIFY(epg.hasEpgData());
        QVERIFY(epg.hasCurrentProgram());

        // Single-click channel row 1 (ATV, has Turkish EPG) -> switches immediately and shows live EPG
        const QPointF p1 = row1Mouse->mapToScene(QPointF(row1Mouse->width() * 0.35, row1Mouse->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, p1.toPoint());
        QCoreApplication::processEvents();

        QCOMPARE(selectSpy.count(), 2);
        QCOMPARE(channels.currentChannelNumber(), 2);
        QCOMPARE(channels.currentChannelName(), QStringLiteral("ATV"));
        QVERIFY(epg.hasEpgData());
        QVERIFY(epg.hasCurrentProgram());
        // Verify channel switching never locks volume to 0 or muted=true
        QVERIFY(mpv->volume() > 0);
        QCOMPARE(mpv->muted(), false);

        // Custom channel without EPG -> falls back gracefully with Turkish status message
        QVERIFY(channels.addSingleChannel(QStringLiteral("EPG Olmayan Kanal"),
                                          QStringLiteral("https://example.org/custom-noepg.m3u8"),
                                          QStringLiteral("Özel")));
        QCoreApplication::processEvents();

        QCOMPARE(selectSpy.count(), 3);
        QVERIFY(!epg.hasEpgData());

        auto *fallbackLbl = findVisualItemByObjectName(epgBar, QStringLiteral("epgFallbackLabel"));
        QVERIFY(fallbackLbl != nullptr);
        QCOMPARE(fallbackLbl->property("text").toString(), QStringLiteral("Yayın akışı bilgisi bekleniyor"));

        // Verify channelListView exposes all >40 channels without any hardcoded 40-item cap
        QObject *channelListView = sidebar->findChild<QObject *>(QStringLiteral("channelListView"));
        QVERIFY(channelListView != nullptr);
        QVERIFY(channelListView->property("count").toInt() > 40);
        QCOMPARE(channelListView->property("count").toInt(), channels.filteredChannelCount());

        // Verify channel remove button opens confirmation dialog instead of deleting immediately
        const int beforeRemoveCount = channels.totalChannelCount();
        QQuickItem *removeBtn0 = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (removeBtn0 = findVisualItemByObjectName(sidebar, QStringLiteral("channelRemoveMouseArea_0"))) != nullptr,
            3000);
        const QPointF remPt = removeBtn0->mapToScene(QPointF(removeBtn0->width() * 0.5, removeBtn0->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, remPt.toPoint());
        QCoreApplication::processEvents();

        QObject *confirmDialog = win->findChild<QObject *>(QStringLiteral("removeChannelConfirmDialog"));
        QVERIFY(confirmDialog != nullptr);
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);
        // Channel must NOT be removed before confirmation
        QCOMPARE(channels.totalChannelCount(), beforeRemoveCount);
        QCOMPARE(channels.hiddenChannelCount(), 0);

        QQuickItem *confirmMsg = findVisualItemByObjectName(win->contentItem(), QStringLiteral("removeChannelConfirmMessage"));
        QVERIFY(confirmMsg != nullptr);
        QVERIFY(confirmMsg->property("text").toString().contains(QStringLiteral("TRT 1")));

        // Clicking Cancel closes the dialog and preserves all channels
        QQuickItem *cancelMouse = findVisualItemByObjectName(win->contentItem(), QStringLiteral("removeChannelCancelMouseArea"));
        QVERIFY(cancelMouse != nullptr);
        const QPointF cancelPt = cancelMouse->mapToScene(QPointF(cancelMouse->width() * 0.5, cancelMouse->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, cancelPt.toPoint());
        QCoreApplication::processEvents();
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(channels.totalChannelCount(), beforeRemoveCount);
        QCOMPARE(channels.hiddenChannelCount(), 0);

        // Re-open confirmation dialog and click Confirm -> channel is removed and persisted
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, remPt.toPoint());
        QCoreApplication::processEvents();
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), true, 2000);

        QQuickItem *confirmMouse = findVisualItemByObjectName(win->contentItem(), QStringLiteral("removeChannelConfirmMouseArea"));
        QVERIFY(confirmMouse != nullptr);
        const QPointF confirmPt = confirmMouse->mapToScene(QPointF(confirmMouse->width() * 0.5, confirmMouse->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, confirmPt.toPoint());
        QCoreApplication::processEvents();
        QTRY_COMPARE_WITH_TIMEOUT(confirmDialog->property("opened").toBool(), false, 2000);
        QCOMPARE(channels.totalChannelCount(), beforeRemoveCount - 1);
        QCOMPARE(channels.hiddenChannelCount(), 1);

        // Switch media type filter to Radio and verify 11 radio stations (incl. Pal Nostalji) + Mini Mode controls
        QQuickItem *radioTab = findVisualItemByObjectName(sidebar, QStringLiteral("mediaTypeTabMouseArea_radio"));
        QVERIFY(radioTab != nullptr);
        const QPointF radioTabPt = radioTab->mapToScene(QPointF(radioTab->width() * 0.5, radioTab->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, radioTabPt.toPoint());
        QCoreApplication::processEvents();
        QCOMPARE(channels.selectedMediaType(), QStringLiteral("radio"));
        QCOMPARE(channels.filteredChannelCount(), 31);

        // Verify windowed-mode OSD stays within bounds without right-edge overflow
        QCOMPARE(osdBar->clip(), true);
        QQuickItem *osdFsBtn = findVisualItemByObjectName(osdBar, QStringLiteral("osdFullscreenButton"));
        QVERIFY(osdFsBtn != nullptr);
        const QPointF fsRight = osdFsBtn->mapToItem(osdBar, QPointF(osdFsBtn->width(), 0.0));
        QVERIFY2(fsRight.x() <= osdBar->width() + 1.0,
                 qPrintable(QStringLiteral("OSD overflowed in windowed mode: right=%1 > osdWidth=%2")
                                .arg(fsRight.x())
                                .arg(osdBar->width())));

        QQuickItem *radioRow0 = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(
            (radioRow0 = findVisualItemByObjectName(sidebar, QStringLiteral("channelRowMouseArea_0"))) != nullptr,
            3000);
        const QPointF radioRowPt = radioRow0->mapToScene(QPointF(radioRow0->width() * 0.35, radioRow0->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, radioRowPt.toPoint());
        QCoreApplication::processEvents();
        QCOMPARE(channels.currentChannelName(), QStringLiteral("Joy Türk"));
        QCOMPARE(channels.currentChannelIsRadio(), true);
        QCOMPARE(mpv->radioMode(), true);
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("vid")), QStringLiteral("no"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("pipewire-buffer")), QStringLiteral("native"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("audio-stream-silence")), QStringLiteral("no"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("audio-buffer")), QStringLiteral("0.200000"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("cache-pause-initial")), QStringLiteral("yes"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("audio-pitch-correction")), QStringLiteral("no"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("initial-audio-sync")), QStringLiteral("no"));
        QCOMPARE(mpv->mpvPropertyString(QStringLiteral("stream-lavf-o")), QString());

        // Verify audio log classification: decoder warnings and AO warnings are non-fatal,
        // while AO error/fatal messages are surfaced as genuine audio output errors.
        QCOMPARE(MpvItem::isFatalAudioOutputLog(QStringLiteral("ad"), MPV_LOG_LEVEL_WARN, QStringLiteral("AAC SBR reconfig")), false);
        QCOMPARE(MpvItem::isFatalAudioOutputLog(QStringLiteral("ad"), MPV_LOG_LEVEL_ERROR, QStringLiteral("Error decoding audio frame")), false);
        QCOMPARE(MpvItem::isFatalAudioOutputLog(QStringLiteral("ao/pipewire"), MPV_LOG_LEVEL_WARN, QStringLiteral("buffer underrun")), false);
        QCOMPARE(MpvItem::isFatalAudioOutputLog(QStringLiteral("ao/pipewire"), MPV_LOG_LEVEL_ERROR, QStringLiteral("Failed to connect to PipeWire")), true);
        QCOMPARE(MpvItem::isFatalAudioOutputLog(QStringLiteral("ao"), MPV_LOG_LEVEL_FATAL, QStringLiteral("Could not open/initialize audio device")), true);

        // Enter Mini Mode via topMiniModeMouseArea
        QQuickItem *topMiniMouse = findVisualItemByObjectName(win->contentItem(), QStringLiteral("topMiniModeMouseArea"));
        QVERIFY(topMiniMouse != nullptr);
        const QPointF miniEnterPt = topMiniMouse->mapToScene(QPointF(topMiniMouse->width() * 0.5, topMiniMouse->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, miniEnterPt.toPoint());
        QCoreApplication::processEvents();

        QCOMPARE(win->property("miniMode").toBool(), true);
        QQuickItem *miniView = findVisualItemByObjectName(win->contentItem(), QStringLiteral("miniPlayerView"));
        QVERIFY(miniView != nullptr);
        QCOMPARE(miniView->isVisible(), true);

        QQuickItem *miniTitle = findVisualItemByObjectName(miniView, QStringLiteral("miniModeChannelTitle"));
        QVERIFY(miniTitle != nullptr);
        QCOMPARE(miniTitle->property("text").toString(), QStringLiteral("Joy Türk"));

        // Click Next in Mini Mode -> cycles to Süper FM
        QQuickItem *miniNext = findVisualItemByObjectName(miniView, QStringLiteral("miniModeNextMouseArea"));
        QVERIFY(miniNext != nullptr);
        const QPointF nextPt = miniNext->mapToScene(QPointF(miniNext->width() * 0.5, miniNext->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, nextPt.toPoint());
        QCoreApplication::processEvents();
        QCOMPARE(channels.currentChannelName(), QStringLiteral("Süper FM"));
        QCOMPARE(miniTitle->property("text").toString(), QStringLiteral("Süper FM"));

        // Exit Mini Mode via miniModeExpandMouseArea -> returns to full TV view
        QQuickItem *miniExpand = findVisualItemByObjectName(miniView, QStringLiteral("miniModeExpandMouseArea"));
        QVERIFY(miniExpand != nullptr);
        const QPointF expPt = miniExpand->mapToScene(QPointF(miniExpand->width() * 0.5, miniExpand->height() * 0.5));
        QTest::mouseClick(win, Qt::LeftButton, Qt::NoModifier, expPt.toPoint());
        QCoreApplication::processEvents();
        QCOMPARE(win->property("miniMode").toBool(), false);
        QCOMPARE(miniView->isVisible(), false);
        QVERIFY(mpv->volume() > 0);
        QCOMPARE(mpv->muted(), false);

        resolver.cancel();
        mpv->stop();
    }
};

QTEST_MAIN(TvQmlSmokeTest)
#include "TvQmlSmokeTest.moc"

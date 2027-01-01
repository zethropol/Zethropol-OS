#include "ChannelManager.h"
#include "MpvItem.h"
#include "StreamSecurity.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::tv;

class M3uSecurityTest : public QObject
{
    Q_OBJECT

private slots:
    void urlSchemeAllowlistRejectsDangerousSchemesAndInjections()
    {
        // Allowed http/https URLs
        QVERIFY(StreamSecurity::isAllowedMediaUrl(QStringLiteral("https://example.org/live/stream.m3u8")));
        QVERIFY(StreamSecurity::isAllowedMediaUrl(QStringLiteral("http://streams.example.org:8080/ch1/index.m3u8?token=abc")));

        // Forbidden schemes and injection vectors
        const QStringList forbidden = {
            QStringLiteral("file:///etc/passwd"),
            QStringLiteral("FILE:///home/user/.ssh/id_rsa"),
            QStringLiteral("exec://sh -c id"),
            QStringLiteral("lua://os.execute('id')"),
            QStringLiteral("edl://%12%/etc/passwd"),
            QStringLiteral("av://lavfi:testsrc"),
            QStringLiteral("avdevice://v4l2:/dev/video0"),
            QStringLiteral("fd://0"),
            QStringLiteral("memory://payload"),
            QStringLiteral("mpv://script"),
            QStringLiteral("data:text/plain;base64,SGVsbG8="),
            QStringLiteral("javascript:alert(1)"),
            QStringLiteral("pipe:0"),
            QStringLiteral("/etc/passwd"),
            QStringLiteral("../local.m3u8"),
            QStringLiteral("--script=/opt/evil.lua"),
            QStringLiteral("https://example.org/a.m3u8\n--script=/opt/x.lua"),
            QStringLiteral("https://example.org/a%00.m3u8"),
            QStringLiteral("https://user:pass@example.org/live.m3u8"),
            QStringLiteral("https://"),
            QStringLiteral(""),
        };

        for (const QString &bad : forbidden) {
            QString reason;
            QVERIFY2(!StreamSecurity::isAllowedMediaUrl(bad, &reason),
                     qPrintable(QStringLiteral("Expected rejection for: %1").arg(bad)));
            QVERIFY(!reason.isEmpty());
        }
    }

    void m3uParserDropsForbiddenStreamsSanitizesLogosAndEnforcesSizeCap()
    {
        const QByteArray sampleM3u = QByteArrayLiteral(
            "#EXTM3U\n"
            "#EXTINF:-1 tvg-id=\"ch.safe1\" tvg-logo=\"https://cdn.example.org/logo1.png\" group-title=\"Haber\",Güvenli Kanal 1\n"
            "https://live.example.org/ch1/master.m3u8\n"
            "#EXTVLCOPT:http-user-agent=evil\n"
            "#EXTINF:-1 tvg-id=\"ch.file\" tvg-logo=\"file:///etc/hostname\" group-title=\"Zararlı\",Yerel Dosya Saldırısı\n"
            "file:///etc/passwd\n"
            "#EXTINF:-1 tvg-id=\"ch.exec\" group-title=\"Zararlı\",Komut Çalıştırma\n"
            "exec://sh\n"
            "#EXTINF:-1 tvg-id=\"ch.lua\" group-title=\"Zararlı\",Lua Enjeksiyonu\n"
            "lua://exploit\n"
            "#EXTINF:-1 tvg-id=\"ch.safe2\" tvg-logo=\"file:///etc/shadow\" group-title=\"Belgesel\",Güvenli Kanal 2\n"
            "http://live.example.org/ch2/stream.m3u8\n");

        const M3uParseResult parsed = ChannelManager::parseM3uContent(sampleM3u);
        QVERIFY(parsed.errorMessage.isEmpty());
        QCOMPARE(parsed.channels.size(), 2);
        QCOMPARE(parsed.rejectedCount, 3);

        QCOMPARE(parsed.channels[0].name, QStringLiteral("Güvenli Kanal 1"));
        QCOMPARE(parsed.channels[0].group, QStringLiteral("Haber"));
        QCOMPARE(parsed.channels[0].logoUrl, QStringLiteral("https://cdn.example.org/logo1.png"));
        QCOMPARE(parsed.channels[0].streamUrl, QStringLiteral("https://live.example.org/ch1/master.m3u8"));

        // Safe channel 2 keeps its http stream, but its `file://` logo MUST be stripped.
        QCOMPARE(parsed.channels[1].name, QStringLiteral("Güvenli Kanal 2"));
        QCOMPARE(parsed.channels[1].logoUrl, QString());

        // Enforce 4 MiB hard cap.
        const QByteArray oversized(StreamSecurity::kMaxM3uBytes + 16, 'A');
        const M3uParseResult tooBig = ChannelManager::parseM3uContent(oversized);
        QVERIFY(!tooBig.errorMessage.isEmpty());
        QVERIFY(tooBig.channels.isEmpty());
    }

    void channelSelectionFavoritesFilteringAndPersistenceWorkInIsolatedConfig()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString m3uFile = tempDir.filePath(QStringLiteral("test.m3u8"));
        {
            QFile f(m3uFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("#EXTM3U\n"
                    "#EXTINF:-1 tvg-id=\"alpha\" group-title=\"Haber\",Alpha TV\n"
                    "https://stream.example.org/alpha.m3u8\n"
                    "#EXTINF:-1 tvg-id=\"beta\" group-title=\"Spor\",Beta Spor\n"
                    "https://stream.example.org/beta.m3u8\n"
                    "#EXTINF:-1 tvg-id=\"evil\" group-title=\"Spor\",Kötü Akış\n"
                    "file:///etc/passwd\n");
        }

        QString betaId;
        {
            ChannelManager mgr(tempDir.path());
            QVERIFY(mgr.importM3uFromFile(m3uFile, true));
            QCOMPARE(mgr.totalChannelCount(), 2);
            QCOMPARE(mgr.lastRejectedUrlCount(), 1);

            QSignalSpy selectSpy(&mgr, &ChannelManager::channelSelected);
            QVERIFY(mgr.selectChannel(0));
            QCOMPARE(selectSpy.count(), 1);
            QCOMPARE(mgr.currentChannelName(), QStringLiteral("Alpha TV"));

            // Next channel switches immediately to Beta Spor
            QVERIFY(mgr.nextChannel());
            QCOMPARE(mgr.currentChannelName(), QStringLiteral("Beta Spor"));
            betaId = mgr.currentChannelId();

            // Favorite toggle + category filter
            mgr.toggleFavorite(betaId);
            QVERIFY(mgr.currentChannelFavorite());
            mgr.setSelectedCategory(QStringLiteral("Favoriler"));
            QCOMPARE(mgr.filteredChannelCount(), 1);

            // Search filter
            mgr.setSelectedCategory(QStringLiteral("Tümü"));
            mgr.setSearchQuery(QStringLiteral("alpha"));
            QCOMPARE(mgr.filteredChannelCount(), 1);
        }

        // Reload from isolated config dir: channels, favorite, and lastChannelId persist
        {
            ChannelManager reloaded(tempDir.path());
            QCOMPARE(reloaded.totalChannelCount(), 2);
            QCOMPARE(reloaded.currentChannelId(), betaId);
            QVERIFY(reloaded.currentChannelFavorite());
        }
    }

    void mpvItemRejectsUnsafeSchemesBeforePlayback()
    {
        MpvItem player;
        QVERIFY(!player.playUrl(QStringLiteral("file:///etc/passwd")));
        QCOMPARE(player.playbackState(), QStringLiteral("error"));
        QVERIFY(player.errorMessage().contains(QStringLiteral("Güvenlik")));

        QVERIFY(!player.playUrl(QStringLiteral("exec://id")));
        QCOMPARE(player.playbackState(), QStringLiteral("error"));

        QVERIFY(!player.playUrl(QStringLiteral("lua://os.exit()")));
        QCOMPARE(player.playbackState(), QStringLiteral("error"));

        // MpvItem must also reject unresolved resolve:// URIs directly.
        QVERIFY(!player.playUrl(QStringLiteral("resolve://https://www.trtizle.com/canli/tv/trt-1")));
        QCOMPARE(player.playbackState(), QStringLiteral("error"));
    }

    void resolveSchemeParsingSingleChannelAndPhase1StateMigrationWorkSafely()
    {
        // M3U with resolve:// valid https page vs forbidden resolve://file://
        const QByteArray resolveM3u = QByteArrayLiteral(
            "#EXTM3U\n"
            "#EXTINF:-1 tvg-id=\"TRT1.tr\" group-title=\"Ulusal\",TRT 1 Sayfa\n"
            "resolve://https://www.trtizle.com/canli/tv/trt-1\n"
            "#EXTINF:-1 tvg-id=\"evil.res\" group-title=\"Zararlı\",Kötü Çözücü\n"
            "resolve://file:///etc/passwd\n");
        const M3uParseResult parsed = ChannelManager::parseM3uContent(resolveM3u);
        QVERIFY(parsed.errorMessage.isEmpty());
        QCOMPARE(parsed.channels.size(), 1);
        QCOMPARE(parsed.rejectedCount, 1);
        QVERIFY(parsed.channels[0].streamUrl.isEmpty());
        QCOMPARE(parsed.channels[0].sourcePageUrl, QStringLiteral("https://www.trtizle.com/canli/tv/trt-1"));

        // Single-channel official page add + security rejection
        QTemporaryDir singleDir;
        QVERIFY(singleDir.isValid());
        {
            ChannelManager mgr(singleDir.path());
            QVERIFY(!mgr.addSingleChannel(QStringLiteral("Yasak"), QStringLiteral("exec://id")));
            QVERIFY(mgr.addSingleChannel(QStringLiteral("Özel Canlı"),
                                         QStringLiteral("https://yayinci.example.org/canli"),
                                         QStringLiteral("Haber")));
            QCOMPARE(mgr.currentChannelName(), QStringLiteral("Özel Canlı"));
            QVERIFY(mgr.currentChannelStreamUrl().isEmpty());
            QCOMPARE(mgr.currentChannelSourcePageUrl(), QStringLiteral("https://yayinci.example.org/canli"));
        }

        // Phase 1 demo-only state.json (version: 1) auto-migrates to v6 41-channel lineup
        QTemporaryDir migrateDir;
        QVERIFY(migrateDir.isValid());
        {
            QFile oldState(migrateDir.filePath(QStringLiteral("state.json")));
            QVERIFY(oldState.open(QIODevice::WriteOnly));
            oldState.write(
                "{\"version\":1,\"favorites\":[\"custom-fav\"],\"lastChannelId\":\"old\",\"channels\":["
                "{\"id\":\"old\",\"name\":\"Blender Sinema\",\"group\":\"Açık Kaynak Yayın\","
                "\"streamUrl\":\"https://demo.unified-streaming.com/test.m3u8\",\"tvgId\":\"zethropol.demo.tears\"}"
                "]}");
        }
        {
            ChannelManager migrated(migrateDir.path());
            QCOMPARE(migrated.totalChannelCount(), 116);
            QVERIFY(migrated.selectChannel(0));
            QCOMPARE(migrated.currentChannelName(), QStringLiteral("TRT 1"));
            QCOMPARE(migrated.currentChannelTvgId(), QStringLiteral("TRT1.tr"));
            QVERIFY(!migrated.currentChannelSourcePageUrl().isEmpty());

            QFile upgradedFile(migrated.stateFilePath());
            QVERIFY(upgradedFile.open(QIODevice::ReadOnly));
            const QJsonObject upgradedObj = QJsonDocument::fromJson(upgradedFile.readAll()).object();
            QCOMPARE(upgradedObj.value(QStringLiteral("version")).toInt(), 23);
        }
    }

    void defaultLineupOrderCategoriesRemovedChannelsAndHttpsSecurity()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ChannelManager mgr(tempDir.path());
        QCOMPARE(mgr.totalChannelCount(), 116);
        QCOMPARE(mgr.tvChannelCount(), 69);
        QCOMPARE(mgr.radioChannelCount(), 47);
        QCOMPARE(mgr.filteredChannelCount(), 116);

        struct ExpectedChannel {
            int number;
            const char *name;
            const char *group;
            const char *tvgId;
        };
        static const ExpectedChannel kExpected[116] = {
            {1, "TRT 1", "Ulusal", "TRT1.tr"},
            {2, "ATV", "Ulusal", "ATV.tr"},
            {3, "Show TV", "Ulusal", "ShowTV.tr"},
            {4, "Star TV", "Ulusal", "StarTV.tr"},
            {5, "Kanal D", "Ulusal", "KanalD.tr"},
            {6, "NOW", "Ulusal", "NOW.tr"},
            {7, "TV8", "Ulusal", "TV8.tr"},
            {8, "Kanal 7", "Ulusal", "Kanal7.tr"},
            {9, "Beyaz TV", "Ulusal", "BeyazTV.tr"},
            {10, "TV8.5", "Ulusal", "TV85.tr"},
            {11, "a2 TV", "Ulusal", "A2.tr"},
            {12, "TRT Haber", "Haber", "TRTHaber.tr"},
            {13, "NTV", "Haber", "NTV.tr"},
            {14, "CNN Türk", "Haber", "CNNTurk.tr"},
            {15, "Habertürk", "Haber", "Haberturk.tr"},
            {16, "Halk TV", "Haber", "HalkTV.tr"},
            {17, "A Haber", "Haber", "AHaber.tr"},
            {18, "Haber Global", "Haber", "HaberGlobal.tr"},
            {19, "TGRT Haber", "Haber", "TGRTHaber.tr"},
            {20, "Ülke TV", "Haber", "UlkeTV.tr"},
            {21, "Kanal 24", "Haber", "24TV.tr"},
            {22, "TV100", "Haber", "TV100.tr"},
            {23, "TRT Spor", "Spor", "TRTSpor.tr"},
            {24, "TRT Spor Yıldız", "Spor", "TRTSpor2.tr"},
            {25, "Red Bull TV", "Spor", "RedBullTV.int"},
            {26, "FIFA+", "Spor", "FIFAPlus.int"},
            {27, "GS TV", "Spor", "GSTV.tr"},
            {28, "FB TV", "Spor", "FBTV.tr"},
            {29, "BJK TV", "Spor", "BJKTV.tr"},
            {30, "Tay TV", "Spor", "TayTV.tr"},
            {31, "Sıfır TV", "Spor", "SifirTV.tr"},
            {32, "Bi Kanal", "Ulusal", "BiKanal.tr"},
            {33, "DW Planet A", "Bilim ve Teknoloji", "DWPlanetA.de"},
            {34, "TeknoSeyir", "Bilim ve Teknoloji", "TeknoSeyir.tr"},
            {35, "Hardware Plus (HWP)", "Bilim ve Teknoloji", "HardwarePlus.tr"},
            {36, "DonanımHaber", "Bilim ve Teknoloji", "DonanimHaber.tr"},
            {37, "TRT Belgesel", "Belgesel", "TRTBelgesel.tr"},
            {38, "DMAX", "Belgesel", "DMAX.tr"},
            {39, "TRT Çocuk", "Çocuk", "TRTCocuk.tr"},
            {40, "MinikaGO", "Çocuk", "MinikaGO.tr"},
            {41, "MinikaÇOCUK", "Çocuk", "MinikaCocuk.tr"},
            {42, "PowerTürk TV", "Müzik", "PowerTurkTV.tr"},
            {43, "Power TV", "Müzik", "PowerTV.tr"},
            {44, "Kral Pop TV", "Müzik", "KralPopTV.tr"},
            {45, "Number1 Türk TV", "Müzik", "Number1TurkTV.tr"},
            {46, "Number1 TV", "Müzik", "Number1TV.tr"},
            {47, "TRT 2", "Kültür", "TRT2.tr"},
            {48, "TRT Müzik", "Müzik", "TRTMuzik.tr"},
            {49, "TRT Türk", "Ulusal", "TRTTurk.tr"},
            {50, "TRT Avaz", "Kültür", "TRTAvaz.tr"},
            {51, "TRT World", "Haber", "TRTWorld.tr"},
            {52, "TRT EBA", "Kültür", "TRTEBA.tr"},
            {53, "A Spor", "Spor", "ASpor.tr"},
            {54, "A Para", "Haber", "APara.tr"},
            {55, "A News", "Haber", "ANews.tr"},
            {56, "TLC", "Belgesel", "TLC.tr"},
            {57, "Euro Star", "Ulusal", "EuroStar.tr"},
            {58, "Teve2", "Ulusal", "Teve2.tr"},
            {59, "Dream Türk", "Müzik", "DreamTurk.tr"},
            {60, "Bloomberg HT", "Haber", "BloombergHT.tr"},
            {61, "360 TV", "Ulusal", "360TV.tr"},
            {62, "TGRT Belgesel", "Belgesel", "TGRTBelgesel.tr"},
            {63, "Euro D", "Ulusal", "EuroD.tr"},
            {64, "HT Spor", "Spor", "HTSpor.tr"},
            {65, "Show Türk", "Ulusal", "ShowTurk.tr"},
            {66, "Show Max", "Ulusal", "ShowMax.tr"},
            {67, "ATV Avrupa", "Ulusal", "ATVAvrupa.tr"},
            {68, "VAV TV", "Kültür", "VAVTV.tr"},
            {69, "TV4", "Ulusal", "TV4.tr"},
            {70, "Joy Türk", "Radyo", "JoyTurk.tr"},
            {71, "Süper FM", "Radyo", "SuperFM.tr"},
            {72, "Pop TR", "Radyo", "PopTR.tr"},
            {73, "Mydonose Türk", "Radyo", "MydonoseTurk.tr"},
            {74, "Radio Mydonose", "Radyo", "RadioMydonose.tr"},
            {75, "Dance Hits", "Radyo", "DanceHits.tr"},
            {76, "Alem FM", "Radyo", "AlemFM.tr"},
            {77, "Radyo Viva", "Radyo", "RadyoViva.tr"},
            {78, "Pal Station", "Radyo", "PalStation.tr"},
            {79, "Pal FM", "Radyo", "PalFM.tr"},
            {80, "Pal Nostalji", "Radyo", "PalNostalji.tr"},
            {81, "Metro FM", "Radyo", "MetroFM.tr"},
            {82, "Virgin Radio Türkiye", "Radyo", "VirginRadioTR.tr"},
            {83, "Joy FM", "Radyo", "JoyFM.tr"},
            {84, "Joy Türk Akustik", "Radyo", "JoyTurkAkustik.tr"},
            {85, "Joy Türk Rock", "Radyo", "JoyTurkRock.tr"},
            {86, "Pal Doğa", "Radyo", "PalDoga.tr"},
            {87, "Pal Slow", "Radyo", "PalSlow.tr"},
            {88, "Lig Radyo", "Radyo", "LigRadyo.tr"},
            {89, "TRT FM", "Radyo", "TRTFM.tr"},
            {90, "TRT Radyo 1", "Radyo", "TRTRadyo1.tr"},
            {91, "TRT Radyo 3", "Radyo", "TRTRadyo3.tr"},
            {92, "TRT Nağme", "Radyo", "TRTNagme.tr"},
            {93, "TRT Türkü", "Radyo", "TRTTurku.tr"},
            {94, "Kral FM", "Radyo", "KralFM.tr"},
            {95, "Kral Pop Radyo", "Radyo", "KralPopRadyo.tr"},
            {96, "NTV Radyo", "Radyo", "NTVRadyo.tr"},
            {97, "Radyo Eksen", "Radyo", "RadyoEksen.tr"},
            {98, "Radyo Voyage", "Radyo", "RadyoVoyage.tr"},
            {99, "Radyo D", "Radyo", "RadyoD.tr"},
            {100, "CNN Türk Radyo", "Radyo", "CNNTurkRadyo.tr"},
            {101, "Habertürk Radyo", "Radyo", "HaberturkRadyo.tr"},
            {102, "Bloomberg HT Radyo", "Radyo", "BloombergHTRadyo.tr"},
            {103, "Radyo Turkuvaz", "Radyo", "RadyoTurkuvaz.tr"},
            {104, "A Haber Radyo", "Radyo", "AHaberRadyo.tr"},
            {105, "A Spor Radyo", "Radyo", "ASporRadyo.tr"},
            {106, "A Para Radyo", "Radyo", "AParaRadyo.tr"},
            {107, "A News Radio", "Radyo", "ANewsRadio.tr"},
            {108, "VAV Radyo", "Radyo", "VAVRadyo.tr"},
            {109, "Turkuvaz Romantik", "Radyo", "TurkuvazRomantik.tr"},
            {110, "Turkuvaz Nostalji", "Radyo", "TurkuvazNostalji.tr"},
            {111, "Turkuvaz Efsane", "Radyo", "TurkuvazEfsane.tr"},
            {112, "Turkuvaz Anadolu", "Radyo", "TurkuvazAnadolu.tr"},
            {113, "Turkuvaz Musiki", "Radyo", "TurkuvazMusiki.tr"},
            {114, "Radyo Enerji", "Radyo", "RadyoEnerji.tr"},
            {115, "Radyo Soft", "Radyo", "RadyoSoft.tr"},
            {116, "24 Radyo", "Radyo", "24Radyo.tr"},
        };

        const QStringList removedChannels = {
                        QStringLiteral("Al Jazeera English"),
            QStringLiteral("France 24 English"),
            QStringLiteral("NHK World-Japan"),
            QStringLiteral("Sözcü TV"),
            QStringLiteral("Tele1"),
            QStringLiteral("Cartoon Network Türkiye"),
            QStringLiteral("beIN SPORTS Türkiye"),
            QStringLiteral("NASA TV"),
            QStringLiteral("TJK TV"),
            QStringLiteral("Kral TV"),
        };
        const QStringList removedTvgIds = {
            QStringLiteral("SozcuTV.tr"),
            QStringLiteral("Tele1.tr"),
            QStringLiteral("CartoonNetwork.tr"),
            QStringLiteral("beINSPORTSTurkiye.tr"),
            QStringLiteral("NASATV.us"),
            QStringLiteral("TJKTV.tr"),
            QStringLiteral("KralTV.tr"),
        };

        QHash<QString, int> categoryCounts;
        for (int i = 0; i < 116; ++i) {
            const QModelIndex idx = mgr.index(i, 0);
            const int num = mgr.data(idx, ChannelManager::NumberRole).toInt();
            const QString name = mgr.data(idx, ChannelManager::NameRole).toString();
            const QString group = mgr.data(idx, ChannelManager::GroupRole).toString();
            const QString tvgId = mgr.data(idx, ChannelManager::TvgIdRole).toString();
            const QString streamUrl = mgr.data(idx, ChannelManager::StreamUrlRole).toString();
            const QString sourcePageUrl = mgr.data(idx, ChannelManager::SourcePageUrlRole).toString();
            const QString mediaType = mgr.data(idx, ChannelManager::MediaTypeRole).toString();

            QCOMPARE(num, kExpected[i].number);
            QCOMPARE(name, QString::fromUtf8(kExpected[i].name));
            QCOMPARE(group, QString::fromUtf8(kExpected[i].group));
            QCOMPARE(tvgId, QString::fromUtf8(kExpected[i].tvgId));
            QCOMPARE(mediaType, i >= 69 ? QStringLiteral("radio") : QStringLiteral("tv"));
            QVERIFY2(!removedChannels.contains(name), qPrintable(name));
            QVERIFY2(!removedTvgIds.contains(tvgId), qPrintable(tvgId));
            categoryCounts[group] += 1;

            // Strict security & official HTTPS check on every default channel URL & fallback URL (no raw-IP http://)
            QVERIFY2(StreamSecurity::isAllowedMediaUrl(sourcePageUrl)
                         && sourcePageUrl.startsWith(QStringLiteral("https://")),
                     qPrintable(QStringLiteral("Invalid sourcePageUrl for %1: %2").arg(name, sourcePageUrl)));
            if (!streamUrl.isEmpty()) {
                QVERIFY2(StreamSecurity::isAllowedMediaUrl(streamUrl)
                             && streamUrl.startsWith(QStringLiteral("https://")),
                         qPrintable(QStringLiteral("Invalid streamUrl for %1: %2").arg(name, streamUrl)));
            }
            const QStringList fallbacks = mgr.data(idx, ChannelManager::FallbackUrlsRole).toStringList();
            for (const QString &fb : fallbacks) {
                QVERIFY2(StreamSecurity::isAllowedMediaUrl(fb)
                             && fb.startsWith(QStringLiteral("https://")),
                         qPrintable(QStringLiteral("Invalid fallbackUrl for %1: %2").arg(name, fb)));
            }
        }

        // Exact category distribution across 116 channels (69 TV + 47 Radio)
        QCOMPARE(categoryCounts.value(QStringLiteral("Ulusal")), 21);
        QCOMPARE(categoryCounts.value(QStringLiteral("Haber")), 15);
        QCOMPARE(categoryCounts.value(QStringLiteral("Spor")), 11);
        QCOMPARE(categoryCounts.value(QStringLiteral("Bilim ve Teknoloji")), 4);
        QCOMPARE(categoryCounts.value(QStringLiteral("Belgesel")), 4);
        QCOMPARE(categoryCounts.value(QStringLiteral("Çocuk")), 3);
        QCOMPARE(categoryCounts.value(QStringLiteral("Müzik")), 7);
        QCOMPARE(categoryCounts.value(QStringLiteral("Kültür")), 4);
        QCOMPARE(categoryCounts.value(QStringLiteral("Radyo")), 47);

        const QStringList expectedCategories = {
            QStringLiteral("Tümü"),
            QStringLiteral("Favoriler"),
            QStringLiteral("Ulusal"),
            QStringLiteral("Haber"),
            QStringLiteral("Spor"),
            QStringLiteral("Bilim ve Teknoloji"),
            QStringLiteral("Belgesel"),
            QStringLiteral("Çocuk"),
            QStringLiteral("Müzik"),
            QStringLiteral("Kültür"),
            QStringLiteral("Radyo"),
        };
        QCOMPARE(mgr.categories(), expectedCategories);

        // Category filtering checks for the 3 newly added / expanded categories
        mgr.setSelectedCategory(QStringLiteral("Bilim ve Teknoloji"));
        QCOMPARE(mgr.filteredChannelCount(), 4);
        QCOMPARE(mgr.data(mgr.index(0, 0), ChannelManager::NameRole).toString(), QStringLiteral("DW Planet A"));
        QCOMPARE(mgr.data(mgr.index(3, 0), ChannelManager::NameRole).toString(), QStringLiteral("DonanımHaber"));

        mgr.setSelectedCategory(QStringLiteral("Spor"));
        QCOMPARE(mgr.filteredChannelCount(), 11);
        QCOMPARE(mgr.data(mgr.index(2, 0), ChannelManager::NameRole).toString(), QStringLiteral("Red Bull TV"));
        QCOMPARE(mgr.data(mgr.index(3, 0), ChannelManager::NameRole).toString(), QStringLiteral("FIFA+"));
        QCOMPARE(mgr.data(mgr.index(4, 0), ChannelManager::NameRole).toString(), QStringLiteral("GS TV"));
        QCOMPARE(mgr.data(mgr.index(5, 0), ChannelManager::NameRole).toString(), QStringLiteral("FB TV"));
        QCOMPARE(mgr.data(mgr.index(6, 0), ChannelManager::NameRole).toString(), QStringLiteral("BJK TV"));
        QCOMPARE(mgr.data(mgr.index(7, 0), ChannelManager::NameRole).toString(), QStringLiteral("Tay TV"));
        QCOMPARE(mgr.data(mgr.index(7, 0), ChannelManager::TvgIdRole).toString(), QStringLiteral("TayTV.tr"));
        QCOMPARE(mgr.data(mgr.index(7, 0), ChannelManager::SourcePageUrlRole).toString(),
                 QStringLiteral("https://www.taytv.com/canli-yayin"));
        // FB TV working direct HLS regression check
        QCOMPARE(mgr.data(mgr.index(5, 0), ChannelManager::StreamUrlRole).toString(),
                 QStringLiteral("https://fbtv.fenerbahce.org/fenerbahcetv.stream/playlist.m3u8"));

        // Verify a2 TV appears exactly once across the entire catalog
        mgr.setSelectedCategory(QStringLiteral("Tümü"));
        int a2Count = 0;
        for (int i = 0; i < mgr.filteredChannelCount(); ++i) {
            const QString id = mgr.data(mgr.index(i, 0), ChannelManager::TvgIdRole).toString();
            if (id.compare(QStringLiteral("A2.tr"), Qt::CaseInsensitive) == 0
                || id.compare(QStringLiteral("A2.HD.tr"), Qt::CaseInsensitive) == 0) {
                ++a2Count;
            }
        }
        QCOMPARE(a2Count, 1);

        mgr.setSelectedCategory(QStringLiteral("Haber"));
        QCOMPARE(mgr.filteredChannelCount(), 15);
        QCOMPARE(mgr.data(mgr.index(10, 0), ChannelManager::NameRole).toString(), QStringLiteral("TV100"));

        mgr.setSelectedCategory(QStringLiteral("Müzik"));
        QCOMPARE(mgr.filteredChannelCount(), 7);
        QCOMPARE(mgr.data(mgr.index(0, 0), ChannelManager::NameRole).toString(), QStringLiteral("PowerTürk TV"));
        QCOMPARE(mgr.data(mgr.index(4, 0), ChannelManager::NameRole).toString(), QStringLiteral("Number1 TV"));

        mgr.setSelectedCategory(QStringLiteral("Radyo"));
        QCOMPARE(mgr.filteredChannelCount(), 47);
        QCOMPARE(mgr.data(mgr.index(0, 0), ChannelManager::NameRole).toString(), QStringLiteral("Joy Türk"));
        QCOMPARE(mgr.data(mgr.index(9, 0), ChannelManager::NameRole).toString(), QStringLiteral("Pal FM"));
        QCOMPARE(mgr.data(mgr.index(10, 0), ChannelManager::NameRole).toString(), QStringLiteral("Pal Nostalji"));

        mgr.setSelectedCategory(QStringLiteral("Tümü"));
        QCOMPARE(mgr.filteredChannelCount(), 116);
    }

    void stateJsonV2ToV3MigrationPreservesCustomChannelsAndFavorites()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            QFile v2State(tempDir.filePath(QStringLiteral("state.json")));
            QVERIFY(v2State.open(QIODevice::WriteOnly));
            v2State.write(
                "{\n"
                "  \"version\": 2,\n"
                "  \"favorites\": [\"legacy-trt-haber\", \"legacy-custom-1\", \"legacy-trt-world\"],\n"
                "  \"lastChannelId\": \"legacy-trt-world\",\n"
                "  \"channels\": [\n"
                "    {\"id\":\"legacy-trt1\",\"name\":\"TRT 1\",\"group\":\"Ulusal\","
                "     \"streamUrl\":\"https://tv-trt1.medya.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trtizle.com/canli/tv/trt-1\",\"tvgId\":\"TRT1.tr\"},\n"
                "    {\"id\":\"legacy-trt-haber\",\"name\":\"TRT Haber\",\"group\":\"Haber\","
                "     \"streamUrl\":\"https://tv-trthaber.medya.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trthaber.com/canli-yayin\",\"tvgId\":\"TRTHaber.tr\"},\n"
                "    {\"id\":\"legacy-trt-world\",\"name\":\"TRT World\",\"group\":\"Haber\","
                "     \"streamUrl\":\"https://tv-trtworld.live.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trtizle.com/canli/tv/trt-world\",\"tvgId\":\"TRTWorld.tr\"},\n"
                "    {\"id\":\"legacy-aje\",\"name\":\"Al Jazeera English\",\"group\":\"Haber\","
                "     \"streamUrl\":\"https://live-hls-web-aje-fa.thehlive.com/AJE/index.m3u8\","
                "     \"sourcePageUrl\":\"https://www.aljazeera.com/live\",\"tvgId\":\"AlJazeeraEnglish.qa\"},\n"
                "    {\"id\":\"legacy-f24\",\"name\":\"France 24 English\",\"group\":\"Haber\","
                "     \"streamUrl\":\"https://live.france24.com/hls/live/2037218/F24_EN_HI_HLS/master_5000.m3u8\","
                "     \"sourcePageUrl\":\"https://www.france24.com/en/live\",\"tvgId\":\"France24English.fr\"},\n"
                "    {\"id\":\"legacy-nhk\",\"name\":\"NHK World-Japan\",\"group\":\"Belgesel\","
                "     \"streamUrl\":\"https://nhkwlive-xjp.akamaized.net/hls/live/2003458/nhkwlive-xjp-en/index_4M.m3u8\","
                "     \"sourcePageUrl\":\"https://www3.nhk.or.jp/nhkworld/en/live/\",\"tvgId\":\"NHKWorldJapan.jp\"},\n"
                "    {\"id\":\"legacy-custom-1\",\"name\":\"Özel Yerel TV\",\"group\":\"Özel\","
                "     \"streamUrl\":\"https://ozel.example.org/live/master.m3u8\","
                "     \"sourcePageUrl\":\"\",\"tvgId\":\"OzelYerel.tr\"}\n"
                "  ]\n"
                "}\n");
        }

        ChannelManager upgraded(tempDir.path());
        // 51 v7 defaults (41 TV + 10 Radio) + 1 preserved custom channel = 52
        QCOMPARE(upgraded.totalChannelCount(), 117);
        // Removed foreign channel (TRT World) should not remain dangling as currentChannelId
        QVERIFY(!upgraded.currentChannelId().isEmpty());

        // Check order & favorites preservation
        QCOMPARE(upgraded.data(upgraded.index(0, 0), ChannelManager::NameRole).toString(), QStringLiteral("TRT 1"));
        QCOMPARE(upgraded.data(upgraded.index(1, 0), ChannelManager::NameRole).toString(), QStringLiteral("ATV"));
        QCOMPARE(upgraded.data(upgraded.index(10, 0), ChannelManager::NameRole).toString(), QStringLiteral("a2 TV"));
        QCOMPARE(upgraded.data(upgraded.index(11, 0), ChannelManager::NameRole).toString(), QStringLiteral("TRT Haber"));
        QCOMPARE(upgraded.data(upgraded.index(11, 0), ChannelManager::FavoriteRole).toBool(), true);
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::NameRole).toString(), QStringLiteral("Özel Yerel TV"));
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::NumberRole).toInt(), 117);
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::FavoriteRole).toBool(), true);

        // Ensure zero removed legacy channels survived migration
        for (int i = 0; i < upgraded.rowCount(); ++i) {
            const QString n = upgraded.data(upgraded.index(i, 0), ChannelManager::NameRole).toString();
            QVERIFY(n != QStringLiteral("Al Jazeera English"));
            QVERIFY(n != QStringLiteral("France 24 English"));
            QVERIFY(n != QStringLiteral("NHK World-Japan"));
            QVERIFY(n != QStringLiteral("Sözcü TV"));
            QVERIFY(n != QStringLiteral("Tele1"));
            QVERIFY(n != QStringLiteral("Cartoon Network Türkiye"));
        }

        // Verify state.json on disk is upgraded to version 7
        QFile stateFile(upgraded.stateFilePath());
        QVERIFY(stateFile.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(stateFile.readAll()).object();
        QCOMPARE(root.value(QStringLiteral("version")).toInt(), 23);
    }

    void stateJsonV3ToV4MigrationRepairsEndpointsAndPreservesCustomChannels()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            QFile v3State(tempDir.filePath(QStringLiteral("state.json")));
            QVERIFY(v3State.open(QIODevice::WriteOnly));
            v3State.write(
                "{\n"
                "  \"version\": 3,\n"
                "  \"favorites\": [\"v3-atv-id\", \"v3-custom-id\"],\n"
                "  \"lastChannelId\": \"v3-atv-id\",\n"
                "  \"channels\": [\n"
                "    {\"id\":\"v3-trt1\",\"name\":\"TRT 1\",\"group\":\"Ulusal\","
                "     \"streamUrl\":\"https://tv-trt1.medya.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trtizle.com/canli/tv/trt-1\",\"tvgId\":\"TRT1.tr\"},\n"
                "    {\"id\":\"v3-atv-id\",\"name\":\"ATV\",\"group\":\"Ulusal\","
                "     \"streamUrl\":\"https://trkvz-live.daioncdn.net/atv/atv.m3u8\","
                "     \"sourcePageUrl\":\"https://www.atv.com.tr/canli-yayin\",\"tvgId\":\"ATV.tr\"},\n"
                "    {\"id\":\"v3-show\",\"name\":\"Show TV\",\"group\":\"Ulusal\","
                "     \"streamUrl\":\"https://ciner-live.daioncdn.net/showtv/showtv.m3u8\","
                "     \"sourcePageUrl\":\"https://www.showtv.com.tr/canli-yayin\",\"tvgId\":\"ShowTV.tr\"},\n"
                "    {\"id\":\"v3-custom-id\",\"name\":\"Benim Özel Kanalım\",\"group\":\"Özel\","
                "     \"streamUrl\":\"https://custom.example.org/stream/master.m3u8\","
                "     \"sourcePageUrl\":\"\",\"tvgId\":\"Custom.tr\"}\n"
                "  ]\n"
                "}\n");
        }

        ChannelManager upgraded(tempDir.path());
        // 114 repaired defaults + 1 custom channel = 115
        QCOMPARE(upgraded.totalChannelCount(), 117);

        // ATV (index 1) upgraded from broken 404 daioncdn URL to Turkuvaz official page + token API fallback
        QCOMPARE(upgraded.data(upgraded.index(1, 0), ChannelManager::NameRole).toString(), QStringLiteral("ATV"));
        QVERIFY(upgraded.data(upgraded.index(1, 0), ChannelManager::StreamUrlRole).toString().isEmpty());
        QCOMPARE(upgraded.data(upgraded.index(1, 0), ChannelManager::SourcePageUrlRole).toString(),
                 QStringLiteral("https://www.atv.com.tr/canli-yayin"));
        QVERIFY(upgraded.data(upgraded.index(1, 0), ChannelManager::FallbackUrlsRole).toStringList().size() >= 2);
        QCOMPARE(upgraded.data(upgraded.index(1, 0), ChannelManager::FavoriteRole).toBool(), true);
        // lastChannelId remapped via tvgId to upgraded ATV
        QCOMPARE(upgraded.currentChannelName(), QStringLiteral("ATV"));

        // Show TV (index 2) upgraded to live-verified app-parameterized DaionCDN URL
        QVERIFY(upgraded.data(upgraded.index(2, 0), ChannelManager::StreamUrlRole)
                    .toString()
                    .contains(QStringLiteral("ciner.daioncdn.net/showtv/showtv.m3u8?ce=3&app=")));

        // Custom channel preserved at #115 with its favorite flag intact
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::NameRole).toString(),
                 QStringLiteral("Benim Özel Kanalım"));
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::FavoriteRole).toBool(), true);

        QFile stateFile(upgraded.stateFilePath());
        QVERIFY(stateFile.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(stateFile.readAll()).object();
        QCOMPARE(root.value(QStringLiteral("version")).toInt(), 23);
    }

    void stateJsonV4ToV6MigrationPreservesCustomAndUpgradesCategories()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            QFile v4State(tempDir.filePath(QStringLiteral("state.json")));
            QVERIFY(v4State.open(QIODevice::WriteOnly));
            v4State.write(
                "{\n"
                "  \"version\": 4,\n"
                "  \"favorites\": [\"v4-ntv\", \"v4-custom\"],\n"
                "  \"lastChannelId\": \"v4-ntv\",\n"
                "  \"channels\": [\n"
                "    {\"id\":\"v4-trt1\",\"name\":\"TRT 1\",\"group\":\"Ulusal\","
                "     \"streamUrl\":\"https://tv-trt1.medya.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trtizle.com/canli/tv/trt-1\",\"tvgId\":\"TRT1.tr\"},\n"
                "    {\"id\":\"v4-ntv\",\"name\":\"NTV\",\"group\":\"Haber\","
                "     \"streamUrl\":\"https://dogus.daioncdn.net/ntv/ntv.m3u8?app=ntv_web&ce=3\","
                "     \"sourcePageUrl\":\"https://www.ntv.com.tr/canli-yayin/ntv\",\"tvgId\":\"NTV.tr\"},\n"
                "    {\"id\":\"v4-custom\",\"name\":\"Özel Belgesel\",\"group\":\"Özel\","
                "     \"streamUrl\":\"https://custom.example.org/doc.m3u8\","
                "     \"sourcePageUrl\":\"\",\"tvgId\":\"OzelDoc.tr\"}\n"
                "  ]\n"
                "}\n");
        }

        ChannelManager upgraded(tempDir.path());
        // 116 defaults + 1 preserved custom channel = 115
        QCOMPARE(upgraded.totalChannelCount(), 117);
        QCOMPARE(upgraded.currentChannelName(), QStringLiteral("NTV"));
        QCOMPARE(upgraded.data(upgraded.index(12, 0), ChannelManager::FavoriteRole).toBool(), true);

        QCOMPARE(upgraded.data(upgraded.index(19, 0), ChannelManager::NameRole).toString(), QStringLiteral("Ülke TV"));
        QCOMPARE(upgraded.data(upgraded.index(20, 0), ChannelManager::NameRole).toString(), QStringLiteral("Kanal 24"));
        QCOMPARE(upgraded.data(upgraded.index(37, 0), ChannelManager::NameRole).toString(), QStringLiteral("DMAX"));
        QCOMPARE(upgraded.data(upgraded.index(39, 0), ChannelManager::NameRole).toString(), QStringLiteral("MinikaGO"));
        QCOMPARE(upgraded.data(upgraded.index(40, 0), ChannelManager::NameRole).toString(), QStringLiteral("MinikaÇOCUK"));

        // Custom channel preserved at #115 with favorite intact
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::NameRole).toString(), QStringLiteral("Özel Belgesel"));
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::FavoriteRole).toBool(), true);

        QFile stateFile(upgraded.stateFilePath());
        QVERIFY(stateFile.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(stateFile.readAll()).object();
        QCOMPARE(root.value(QStringLiteral("version")).toInt(), 23);
    }

    void stateJsonV5ToV6MigrationRemovesThreeChannelsAndAddsThirteenNewChannels()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            QFile v5State(tempDir.filePath(QStringLiteral("state.json")));
            QVERIFY(v5State.open(QIODevice::WriteOnly));
            v5State.write(
                "{\n"
                "  \"version\": 5,\n"
                "  \"favorites\": [\"v5-trt1\", \"v5-sozcu\", \"v5-custom\"],\n"
                "  \"lastChannelId\": \"v5-sozcu\",\n"
                "  \"channels\": [\n"
                "    {\"id\":\"v5-trt1\",\"name\":\"TRT 1\",\"group\":\"Ulusal\","
                "     \"streamUrl\":\"https://tv-trt1.medya.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trtizle.com/canli/tv/trt-1\",\"tvgId\":\"TRT1.tr\"},\n"
                "    {\"id\":\"v5-sozcu\",\"name\":\"Sözcü TV\",\"group\":\"Haber\","
                "     \"streamUrl\":\"\",\"sourcePageUrl\":\"https://www.youtube.com/@Sozcutelevizyonu/live\",\"tvgId\":\"SozcuTV.tr\"},\n"
                "    {\"id\":\"v5-tele1\",\"name\":\"Tele1\",\"group\":\"Haber\","
                "     \"streamUrl\":\"\",\"sourcePageUrl\":\"https://www.tele1.com.tr/canli-yayin/\",\"tvgId\":\"Tele1.tr\"},\n"
                "    {\"id\":\"v5-cn\",\"name\":\"Cartoon Network Türkiye\",\"group\":\"Çocuk\","
                "     \"streamUrl\":\"\",\"sourcePageUrl\":\"https://www.cartoonnetwork.com.tr/canli-yayin\",\"tvgId\":\"CartoonNetwork.tr\"},\n"
                "    {\"id\":\"v5-custom\",\"name\":\"Benim Özel Bilim Kanalım\",\"group\":\"Özel\","
                "     \"streamUrl\":\"https://custom.example.org/science.m3u8\","
                "     \"sourcePageUrl\":\"\",\"tvgId\":\"OzelBilim.tr\"}\n"
                "  ]\n"
                "}\n");
        }

        ChannelManager upgraded(tempDir.path());
        // 116 defaults + 1 preserved custom channel = 115
        QCOMPARE(upgraded.totalChannelCount(), 117);
        // Removed channel (Sözcü TV) must not remain dangling as active channel
        QVERIFY(upgraded.currentChannelId().isEmpty());
        // TRT 1 and custom channel favorites preserved
        QCOMPARE(upgraded.data(upgraded.index(0, 0), ChannelManager::FavoriteRole).toBool(), true);
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::NameRole).toString(),
                 QStringLiteral("Benim Özel Bilim Kanalım"));
        QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::FavoriteRole).toBool(), true);

        QSet<QString> names;
        for (int i = 0; i < upgraded.rowCount(); ++i) {
            names.insert(upgraded.data(upgraded.index(i, 0), ChannelManager::NameRole).toString());
        }
        // All 3 removed channels must be completely absent
        QVERIFY(!names.contains(QStringLiteral("Sözcü TV")));
        QVERIFY(!names.contains(QStringLiteral("Tele1")));
        QVERIFY(!names.contains(QStringLiteral("Cartoon Network Türkiye")));

        // All 13 new TV + 10 radio channels must be present
        const QStringList expectedNew = {
            QStringLiteral("DW Planet A"),
            QStringLiteral("TeknoSeyir"),
            QStringLiteral("Hardware Plus (HWP)"),
            QStringLiteral("DonanımHaber"),
            QStringLiteral("Red Bull TV"),
            QStringLiteral("FIFA+"),
            QStringLiteral("TV100"),
            QStringLiteral("a2 TV"),
            QStringLiteral("GS TV"),
            QStringLiteral("FB TV"),
            QStringLiteral("BJK TV"),
            QStringLiteral("Tay TV"),
            QStringLiteral("PowerTürk TV"),
            QStringLiteral("Power TV"),
            QStringLiteral("Kral Pop TV"),
            QStringLiteral("Number1 Türk TV"),
            QStringLiteral("Number1 TV"),
            QStringLiteral("Joy Türk"),
            QStringLiteral("Süper FM"),
            QStringLiteral("Pop TR"),
            QStringLiteral("Mydonose Türk"),
            QStringLiteral("Radio Mydonose"),
            QStringLiteral("Dance Hits"),
            QStringLiteral("Alem FM"),
            QStringLiteral("Radyo Viva"),
            QStringLiteral("Pal Station"),
            QStringLiteral("Pal FM"),
            QStringLiteral("Pal Nostalji"),
        };
        for (const QString &chName : expectedNew) {
            QVERIFY2(names.contains(chName), qPrintable(QStringLiteral("Missing new channel: %1").arg(chName)));
        }

        QFile stateFile(upgraded.stateFilePath());
        QVERIFY(stateFile.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(stateFile.readAll()).object();
        QCOMPARE(root.value(QStringLiteral("version")).toInt(), 23);
    }

    void channelRemovalPersistsForCustomAndDefaultChannelsAndRestoresCleanly()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        QString removedDefaultId;
        QString removedCustomId;
        {
            ChannelManager mgr(tempDir.path());
            QCOMPARE(mgr.totalChannelCount(), 116);
            QCOMPARE(mgr.hiddenChannelCount(), 0);

            // Add a custom channel (automatically becomes current)
            QVERIFY(mgr.addSingleChannel(QStringLiteral("Test Özel Kanal"),
                                         QStringLiteral("https://example.org/test-custom.m3u8"),
                                         QStringLiteral("Özel")));
            QCOMPARE(mgr.totalChannelCount(), 117);
            removedCustomId = mgr.currentChannelId();
            QVERIFY(!removedCustomId.isEmpty());

            // Remove the active custom channel -> currentChannelId cleared, count drops to 114
            QVERIFY(mgr.removeChannel(removedCustomId));
            QCOMPARE(mgr.totalChannelCount(), 116);
            QVERIFY(mgr.currentChannelId().isEmpty());
            QCOMPARE(mgr.hiddenChannelCount(), 0);

            // Remove a built-in default channel (ATV at index 1) -> hiddenChannelCount becomes 1
            removedDefaultId = mgr.data(mgr.index(1, 0), ChannelManager::ChannelIdRole).toString();
            QCOMPARE(mgr.data(mgr.index(1, 0), ChannelManager::NameRole).toString(), QStringLiteral("ATV"));
            QVERIFY(mgr.removeChannel(removedDefaultId));
            QCOMPARE(mgr.totalChannelCount(), 115);
            QCOMPARE(mgr.hiddenChannelCount(), 1);
            QCOMPARE(mgr.data(mgr.index(1, 0), ChannelManager::NameRole).toString(), QStringLiteral("Show TV"));
        }

        // Reload from disk -> both removals must persist
        {
            ChannelManager reloaded(tempDir.path());
            QCOMPARE(reloaded.totalChannelCount(), 115);
            QCOMPARE(reloaded.hiddenChannelCount(), 1);
            for (int i = 0; i < reloaded.rowCount(); ++i) {
                const QString id = reloaded.data(reloaded.index(i, 0), ChannelManager::ChannelIdRole).toString();
                QVERIFY(id != removedCustomId);
                QVERIFY(id != removedDefaultId);
            }

            // Restore hidden default channels -> ATV comes back, hiddenChannelCount returns to 0
            reloaded.restoreHiddenChannels();
            QCOMPARE(reloaded.totalChannelCount(), 116);
            QCOMPARE(reloaded.hiddenChannelCount(), 0);
        }
    }

    void mediaTypeFilterSeparatesTvAndRadioAndCyclesRadioStations()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        ChannelManager mgr(tempDir.path());
        QCOMPARE(mgr.tvChannelCount(), 69);
        QCOMPARE(mgr.radioChannelCount(), 47);

        mgr.setSelectedMediaType(QStringLiteral("tv"));
        QCOMPARE(mgr.filteredChannelCount(), 69);
        QVERIFY(!mgr.categories().contains(QStringLiteral("Radyo")));

        mgr.setSelectedMediaType(QStringLiteral("radio"));
        QCOMPARE(mgr.filteredChannelCount(), 47);
        QCOMPARE(mgr.categories(), QStringList({QStringLiteral("Tümü"), QStringLiteral("Favoriler"), QStringLiteral("Radyo")}));

        QVERIFY(mgr.selectChannel(0));
        QCOMPARE(mgr.currentChannelName(), QStringLiteral("Joy Türk"));
        QCOMPARE(mgr.currentChannelMediaType(), QStringLiteral("radio"));
        QCOMPARE(mgr.currentChannelIsRadio(), true);

        // Next/Previous radio cycling works even if sidebar filter switches back to TV
        mgr.setSelectedMediaType(QStringLiteral("tv"));
        QVERIFY(mgr.nextRadioChannel());
        QCOMPARE(mgr.currentChannelName(), QStringLiteral("Süper FM"));
        QCOMPARE(mgr.currentChannelIsRadio(), true);

        QVERIFY(mgr.previousRadioChannel());
        QCOMPARE(mgr.currentChannelName(), QStringLiteral("Joy Türk"));
        QVERIFY(mgr.previousRadioChannel());
        QCOMPARE(mgr.currentChannelName(), QStringLiteral("24 Radyo"));
    }

    void stateJsonV7ToV8MigrationRepairsKarnavalAndAlemFmRadioUrls()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            QFile v7State(tempDir.filePath(QStringLiteral("state.json")));
            QVERIFY(v7State.open(QIODevice::WriteOnly));
            v7State.write(
                "{\n"
                "  \"version\": 7,\n"
                "  \"favorites\": [],\n"
                "  \"hiddenChannelIds\": [],\n"
                "  \"lastChannelId\": \"\",\n"
                "  \"channels\": [\n"
                "    {\"id\":\"old-pop\",\"name\":\"Pop TR\",\"group\":\"Radyo\",\"mediaType\":\"radio\","
                "     \"streamUrl\":\"https://playerservices.streamtheworld.com/api/livestream-redirect/SC008_SO1AAC.aac\","
                "     \"sourcePageUrl\":\"https://karnaval.com/radyolar/poptr\",\"tvgId\":\"PopTR.tr\"},\n"
                "    {\"id\":\"old-myd-tr\",\"name\":\"Mydonose Türk\",\"group\":\"Radyo\",\"mediaType\":\"radio\","
                "     \"streamUrl\":\"https://playerservices.streamtheworld.com/api/livestream-redirect/SC016_SO1AAC.aac\","
                "     \"sourcePageUrl\":\"https://karnaval.com/radyolar/mydonoseturk\",\"tvgId\":\"MydonoseTurk.tr\"},\n"
                "    {\"id\":\"old-myd\",\"name\":\"Radio Mydonose\",\"group\":\"Radyo\",\"mediaType\":\"radio\","
                "     \"streamUrl\":\"https://playerservices.streamtheworld.com/api/livestream-redirect/SC010_SO1AAC.aac\","
                "     \"sourcePageUrl\":\"https://karnaval.com/radyolar/radiomydonose\",\"tvgId\":\"RadioMydonose.tr\"},\n"
                "    {\"id\":\"old-dance\",\"name\":\"Dance Hits\",\"group\":\"Radyo\",\"mediaType\":\"radio\","
                "     \"streamUrl\":\"https://playerservices.streamtheworld.com/api/livestream-redirect/DANCE_HITS128AAC.aac\","
                "     \"sourcePageUrl\":\"https://karnaval.com/radyolar/dancehits\",\"tvgId\":\"DanceHits.tr\"},\n"
                "    {\"id\":\"old-alem\",\"name\":\"Alem FM\",\"group\":\"Radyo\",\"mediaType\":\"radio\","
                "     \"streamUrl\":\"https://turkmedya.radyotvonline.net/turkmedya/alemfm.stream/playlist.m3u8\","
                "     \"sourcePageUrl\":\"https://www.alemfm.com/canli-dinle\",\"tvgId\":\"AlemFM.tr\"}\n"
                "  ]\n"
                "}\n");
        }

        ChannelManager upgraded(tempDir.path());
        QCOMPARE(upgraded.totalChannelCount(), 116);
        upgraded.setSelectedMediaType(QStringLiteral("radio"));
        QCOMPARE(upgraded.filteredChannelCount(), 47);

        QHash<QString, QString> radioStreams;
        for (int i = 0; i < upgraded.rowCount(); ++i) {
            const QModelIndex idx = upgraded.index(i, 0);
            radioStreams.insert(upgraded.data(idx, ChannelManager::NameRole).toString(),
                                upgraded.data(idx, ChannelManager::StreamUrlRole).toString());
        }
        QCOMPARE(radioStreams.value(QStringLiteral("Pop TR")),
                 QStringLiteral("https://playerservices.streamtheworld.com/api/livestream-redirect/POP_TR128AAC.aac"));
        QCOMPARE(radioStreams.value(QStringLiteral("Mydonose Türk")),
                 QStringLiteral("https://playerservices.streamtheworld.com/api/livestream-redirect/MYDONOSE_TURK128AAC.aac"));
        QCOMPARE(radioStreams.value(QStringLiteral("Radio Mydonose")),
                 QStringLiteral("https://playerservices.streamtheworld.com/api/livestream-redirect/RADIO_MYDONOSE128AAC.aac"));
        QCOMPARE(radioStreams.value(QStringLiteral("Dance Hits")),
                 QStringLiteral("https://playerservices.streamtheworld.com/api/livestream-redirect/SC019_SO1AAC.aac"));
        QCOMPARE(radioStreams.value(QStringLiteral("Alem FM")),
                 QStringLiteral("https://turkmedya.radyotvonline.net/alemfmaac"));

        QFile stateFile(upgraded.stateFilePath());
        QVERIFY(stateFile.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(stateFile.readAll()).object();
        QCOMPARE(root.value(QStringLiteral("version")).toInt(), 23);
    }

    void stateJsonV8ToV9MigrationAddsPalNostaljiAndPreservesUserData()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString statePath = tempDir.filePath(QStringLiteral("state.json"));
        {
            QFile f(statePath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(
                "{\n"
                "  \"version\": 8,\n"
                "  \"lastChannelId\": \"custom-fav-v8\",\n"
                "  \"favorites\": [\"old-palfm\", \"custom-fav-v8\"],\n"
                "  \"channels\": [\n"
                "    {\"id\":\"old-trt1\",\"name\":\"TRT 1\",\"group\":\"Ulusal\",\"mediaType\":\"tv\","
                "     \"streamUrl\":\"https://tv-trt1.medya.trt.com.tr/master.m3u8\","
                "     \"sourcePageUrl\":\"https://www.trtizle.com/canli/tv/trt-1\",\"tvgId\":\"TRT1.tr\"},\n"
                "    {\"id\":\"old-palfm\",\"name\":\"Pal FM\",\"group\":\"Radyo\",\"mediaType\":\"radio\","
                "     \"streamUrl\":\"https://moondigitaledge.radyotvonline.net/palfm/playlist.m3u8\","
                "     \"sourcePageUrl\":\"https://www.palfm.com.tr/\",\"tvgId\":\"PalFM.tr\"},\n"
                "    {\"id\":\"custom-fav-v8\",\"name\":\"Özel V8 Kanalım\",\"group\":\"Özel\",\"mediaType\":\"tv\","
                "     \"streamUrl\":\"https://example.org/v8-custom.m3u8\",\"tvgId\":\"CustomV8.tr\"}\n"
                "  ]\n"
                "}\n");
        }

        // First load: upgrades v8 -> v9, adds Pal Nostalji, preserves custom channel, favorites & selection
        QString persistedSelectedId;
        {
            ChannelManager upgraded(tempDir.path());
            QCOMPARE(upgraded.totalChannelCount(), 117); // 116 defaults + 1 preserved custom
            QCOMPARE(upgraded.radioChannelCount(), 47);
            persistedSelectedId = upgraded.currentChannelId();
            QVERIFY(!persistedSelectedId.isEmpty());
            QCOMPARE(upgraded.currentChannelName(), QStringLiteral("Özel V8 Kanalım"));

            // Verify custom channel and favorite preserved
            QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::NameRole).toString(),
                     QStringLiteral("Özel V8 Kanalım"));
            QCOMPARE(upgraded.data(upgraded.index(116, 0), ChannelManager::FavoriteRole).toBool(), true);

            // Verify Pal Nostalji appears in Radio filter with verified HLS URL
            upgraded.setSelectedMediaType(QStringLiteral("radio"));
            QCOMPARE(upgraded.filteredChannelCount(), 47);
            int palNostaljiCount = 0;
            QString palNostaljiUrl;
            for (int i = 0; i < upgraded.rowCount(); ++i) {
                const QModelIndex idx = upgraded.index(i, 0);
                const QString name = upgraded.data(idx, ChannelManager::NameRole).toString();
                if (name == QStringLiteral("Pal Nostalji")) {
                    ++palNostaljiCount;
                    palNostaljiUrl = upgraded.data(idx, ChannelManager::StreamUrlRole).toString();
                }
            }
            QCOMPARE(palNostaljiCount, 1);
            QCOMPARE(palNostaljiUrl,
                     QStringLiteral("https://moondigitaledge.radyotvonline.net/palnostalji/playlist.m3u8"));

            // Verify persisted schema version bumped to 9
            QFile stateFile(upgraded.stateFilePath());
            QVERIFY(stateFile.open(QIODevice::ReadOnly));
            const QJsonObject root = QJsonDocument::fromJson(stateFile.readAll()).object();
            QCOMPARE(root.value(QStringLiteral("version")).toInt(), 23);
        }

        // Second load: idempotent (no duplicate Pal Nostalji, counts unchanged)
        {
            ChannelManager reloaded(tempDir.path());
            QCOMPARE(reloaded.totalChannelCount(), 117);
            QCOMPARE(reloaded.radioChannelCount(), 47);
            QCOMPARE(reloaded.currentChannelId(), persistedSelectedId);
            QCOMPARE(reloaded.currentChannelName(), QStringLiteral("Özel V8 Kanalım"));
            reloaded.setSelectedMediaType(QStringLiteral("radio"));
            QCOMPARE(reloaded.filteredChannelCount(), 47);
            int palNostaljiCount = 0;
            for (int i = 0; i < reloaded.rowCount(); ++i) {
                if (reloaded.data(reloaded.index(i, 0), ChannelManager::NameRole).toString()
                    == QStringLiteral("Pal Nostalji")) {
                    ++palNostaljiCount;
                }
            }
            QCOMPARE(palNostaljiCount, 1);
        }
    }

    void stateJsonV12ToV13DeduplicatesA2TvAndTv100Idempotently()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            ChannelManager seed(tempDir.path());
            seed.selectChannel(0);
            QFile f(seed.stateFilePath());
            QVERIFY(f.open(QIODevice::ReadOnly));
            QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
            f.close();

            root.insert(QStringLiteral("version"), 12);
            QJsonArray arr = root.value(QStringLiteral("channels")).toArray();

            QJsonObject oldTv100;
            oldTv100.insert(QStringLiteral("id"), QStringLiteral("93c1e258bc60dfd8"));
            oldTv100.insert(QStringLiteral("name"), QStringLiteral("TV100"));
            oldTv100.insert(QStringLiteral("group"), QStringLiteral("Haber"));
            oldTv100.insert(QStringLiteral("mediaType"), QStringLiteral("tv"));
            oldTv100.insert(QStringLiteral("streamUrl"), QString());
            oldTv100.insert(QStringLiteral("sourcePageUrl"), QStringLiteral("https://www.tv100.com/canli-yayin"));
            oldTv100.insert(QStringLiteral("tvgId"), QStringLiteral("TV100.tr"));
            arr.append(oldTv100);

            QJsonObject dupA2;
            dupA2.insert(QStringLiteral("id"), QStringLiteral("9a6f72d657035990"));
            dupA2.insert(QStringLiteral("name"), QStringLiteral("a2 TV"));
            dupA2.insert(QStringLiteral("group"), QStringLiteral("Ulusal"));
            dupA2.insert(QStringLiteral("mediaType"), QStringLiteral("tv"));
            dupA2.insert(QStringLiteral("streamUrl"), QString());
            dupA2.insert(QStringLiteral("sourcePageUrl"), QStringLiteral("https://www.atv.com.tr/(S(w3ia53anisrqi0zawpcegfnk))/a2tv/canli-yayin"));
            dupA2.insert(QStringLiteral("tvgId"), QString());
            arr.append(dupA2);

            root.insert(QStringLiteral("channels"), arr);
            QJsonArray favs = root.value(QStringLiteral("favorites")).toArray();
            favs.append(QStringLiteral("9a6f72d657035990"));
            root.insert(QStringLiteral("favorites"), favs);

            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(QJsonDocument(root).toJson());
        }

        ChannelManager upgraded(tempDir.path());
        QCOMPARE(upgraded.totalChannelCount(), 116);

        int a2Count = 0;
        int tv100Count = 0;
        bool a2Favorited = false;
        for (int i = 0; i < upgraded.filteredChannelCount(); ++i) {
            const QString name = upgraded.data(upgraded.index(i, 0), ChannelManager::NameRole).toString();
            const QString id = upgraded.data(upgraded.index(i, 0), ChannelManager::TvgIdRole).toString();
            if (name == QStringLiteral("a2 TV") || id == QStringLiteral("A2.tr")) {
                ++a2Count;
                a2Favorited = upgraded.data(upgraded.index(i, 0), ChannelManager::FavoriteRole).toBool();
            }
            if (name == QStringLiteral("TV100") || id == QStringLiteral("TV100.tr")) {
                ++tv100Count;
            }
        }
        QCOMPARE(a2Count, 1);
        QCOMPARE(tv100Count, 1);
        QVERIFY(a2Favorited);

        ChannelManager reloaded(tempDir.path());
        QCOMPARE(reloaded.totalChannelCount(), 116);
    }
};

QTEST_MAIN(M3uSecurityTest)
#include "M3uSecurityTest.moc"

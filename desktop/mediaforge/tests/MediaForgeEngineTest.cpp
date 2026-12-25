#include "MediaForgeEngine.h"

#include <QtTest/QtTest>

class MediaForgeEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void detectsTypesBuildsFfmpegArgsAndComparesSizes()
    {
        QCOMPARE(MediaForgeEngine::detectMediaType(QStringLiteral("/tmp/video.mp4")), QStringLiteral("Video"));
        QCOMPARE(MediaForgeEngine::detectMediaType(QStringLiteral("/tmp/song.flac")), QStringLiteral("Audio"));
        QCOMPARE(MediaForgeEngine::detectMediaType(QStringLiteral("/tmp/photo.webp")), QStringLiteral("Image"));

        const QStringList args = MediaForgeEngine::buildFfmpegArgs(
            QStringLiteral("/tmp/in.mkv"),
            QStringLiteral("/tmp/out.mp4"),
            QStringLiteral("mp4"),
            QStringLiteral("small"),
            QStringLiteral("00:00:05"),
            QStringLiteral("00:00:20"),
            QStringLiteral("720p"),
            false);

        QVERIFY(args.contains(QStringLiteral("-ss")));
        QVERIFY(args.contains(QStringLiteral("-to")));
        QVERIFY(args.contains(QStringLiteral("scale=-2:720")));
        QVERIFY(args.contains(QStringLiteral("28")));

        const QStringList audioArgs = MediaForgeEngine::buildFfmpegArgs(
            QStringLiteral("/tmp/in.mp4"),
            QStringLiteral("/tmp/out.mp3"),
            QStringLiteral("mp3"),
            QStringLiteral("high"),
            QString(),
            QString(),
            QStringLiteral("Orijinal"),
            true);
        QVERIFY(audioArgs.contains(QStringLiteral("-vn")));
        QVERIFY(audioArgs.contains(QStringLiteral("320k")));

        const QString cmp = MediaForgeEngine::formatSizeComparison(10 * 1024 * 1024, 5 * 1024 * 1024);
        QVERIFY(cmp.contains(QStringLiteral("50.0")));

        const QStringList mux = MediaForgeEngine::buildMuxArgs(
            QStringLiteral("/tmp/v.mp4"),
            QStringLiteral("/tmp/a.mp3"),
            QStringLiteral("/tmp/merged.mp4"));
        QVERIFY(mux.contains(QStringLiteral("-shortest")));
        QVERIFY(mux.contains(QStringLiteral("copy")));
    }
};

QTEST_MAIN(MediaForgeEngineTest)
#include "MediaForgeEngineTest.moc"

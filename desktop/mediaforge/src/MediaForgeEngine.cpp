#include "MediaForgeEngine.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

MediaForgeEngine::MediaForgeEngine(QObject *parent)
    : QObject(parent)
{
    m_ffmpegAvailable = !QStandardPaths::findExecutable(QStringLiteral("ffmpeg")).isEmpty()
                        && !QStandardPaths::findExecutable(QStringLiteral("ffprobe")).isEmpty();
    m_magickAvailable = !QStandardPaths::findExecutable(QStringLiteral("magick")).isEmpty();
}

QString MediaForgeEngine::normalizePath(const QString &pathOrUrl)
{
    const QString trimmed = pathOrUrl.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

QString MediaForgeEngine::detectMediaType(const QString &filePath)
{
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == QStringLiteral("mp4") || ext == QStringLiteral("mkv") || ext == QStringLiteral("webm")
        || ext == QStringLiteral("mov") || ext == QStringLiteral("avi") || ext == QStringLiteral("flv")) {
        return QStringLiteral("Video");
    }
    if (ext == QStringLiteral("mp3") || ext == QStringLiteral("flac") || ext == QStringLiteral("wav")
        || ext == QStringLiteral("ogg") || ext == QStringLiteral("m4a") || ext == QStringLiteral("opus")) {
        return QStringLiteral("Audio");
    }
    if (ext == QStringLiteral("png") || ext == QStringLiteral("jpg") || ext == QStringLiteral("jpeg")
        || ext == QStringLiteral("webp") || ext == QStringLiteral("avif") || ext == QStringLiteral("bmp")
        || ext == QStringLiteral("tif") || ext == QStringLiteral("tiff")) {
        return QStringLiteral("Image");
    }
    return QStringLiteral("Unknown");
}

QString MediaForgeEngine::formatBytes(quint64 bytes)
{
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;
    if (bytes >= static_cast<quint64>(kGiB)) {
        return QStringLiteral("%1 GiB").arg(bytes / kGiB, 0, 'f', 2);
    }
    if (bytes >= static_cast<quint64>(kMiB)) {
        return QStringLiteral("%1 MiB").arg(bytes / kMiB, 0, 'f', 1);
    }
    if (bytes >= static_cast<quint64>(kKiB)) {
        return QStringLiteral("%1 KiB").arg(bytes / kKiB, 0, 'f', 1);
    }
    return QStringLiteral("%1 B").arg(bytes);
}

QString MediaForgeEngine::formatSizeComparison(quint64 origBytes, quint64 outBytes)
{
    if (origBytes == 0 || outBytes == 0) {
        return QString();
    }
    const double diffPct = ((static_cast<double>(origBytes) - static_cast<double>(outBytes))
                            / static_cast<double>(origBytes))
                           * 100.0;
    if (diffPct >= 0.0) {
        return QStringLiteral("%1 → %2 (%%%3 tasarruf)")
            .arg(formatBytes(origBytes), formatBytes(outBytes))
            .arg(diffPct, 0, 'f', 1);
    }
    return QStringLiteral("%1 → %2 (+%%%3 boyut artışı)")
        .arg(formatBytes(origBytes), formatBytes(outBytes))
        .arg(-diffPct, 0, 'f', 1);
}

void MediaForgeEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}

void MediaForgeEngine::setBusy(bool b)
{
    if (m_busy == b) {
        return;
    }
    m_busy = b;
    emit busyChanged();
}

void MediaForgeEngine::probeMedia(const QString &filePath)
{
    m_codecInfo = QStringLiteral("-");
    m_resolutionInfo = QStringLiteral("-");
    m_durationInfo = QStringLiteral("-");

    if (!m_ffmpegAvailable) {
        return;
    }

    QProcess proc;
    proc.start(QStringLiteral("ffprobe"),
               {QStringLiteral("-v"), QStringLiteral("quiet"),
                QStringLiteral("-print_format"), QStringLiteral("json"),
                QStringLiteral("-show_format"), QStringLiteral("-show_streams"),
                filePath});
    if (!proc.waitForFinished(10000) || proc.exitCode() != 0) {
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(proc.readAllStandardOutput());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject root = doc.object();
    const QJsonObject fmt = root.value(QStringLiteral("format")).toObject();
    const double dur = fmt.value(QStringLiteral("duration")).toString().toDouble();
    if (dur > 0.0) {
        const int totalSec = static_cast<int>(dur);
        m_durationInfo = QStringLiteral("%1:%2")
                             .arg(totalSec / 60, 2, 10, QLatin1Char('0'))
                             .arg(totalSec % 60, 2, 10, QLatin1Char('0'));
    }

    const QJsonArray streams = root.value(QStringLiteral("streams")).toArray();
    for (const QJsonValue &v : streams) {
        const QJsonObject s = v.toObject();
        const QString codecType = s.value(QStringLiteral("codec_type")).toString();
        const QString codecName = s.value(QStringLiteral("codec_name")).toString();
        if (codecType == QStringLiteral("video")) {
            m_codecInfo = codecName;
            const int w = s.value(QStringLiteral("width")).toInt();
            const int h = s.value(QStringLiteral("height")).toInt();
            if (w > 0 && h > 0) {
                m_resolutionInfo = QStringLiteral("%1x%2").arg(w).arg(h);
            }
            break;
        } else if (codecType == QStringLiteral("audio") && m_codecInfo == QStringLiteral("-")) {
            m_codecInfo = codecName;
        }
    }
}

bool MediaForgeEngine::openMedia(const QString &filePathOrUrl)
{
    const QString path = normalizePath(filePathOrUrl);
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) {
        setStatus(QStringLiteral("Dosya bulunamadı: %1").arg(path));
        return false;
    }

    m_sourcePath = fi.absoluteFilePath();
    m_sourceFileName = fi.fileName();
    m_mediaType = detectMediaType(m_sourcePath);
    m_originalSizeBytes = static_cast<quint64>(fi.size());
    m_outputSizeBytes = 0;
    m_comparisonSummary.clear();

    probeMedia(m_sourcePath);
    emit mediaChanged();
    emit conversionChanged();
    setStatus(QStringLiteral("Yüklendi: %1 (%2, %3).")
                  .arg(m_sourceFileName, m_mediaType, originalSizeFormatted()));
    return true;
}

QStringList MediaForgeEngine::buildFfmpegArgs(const QString &inputPath,
                                              const QString &outputPath,
                                              const QString &targetFormat,
                                              const QString &qualityPreset,
                                              const QString &trimStart,
                                              const QString &trimEnd,
                                              const QString &resolutionPreset,
                                              bool extractAudioOnly)
{
    QStringList args;
    args << QStringLiteral("-y");

    if (!trimStart.trimmed().isEmpty()) {
        args << QStringLiteral("-ss") << trimStart.trimmed();
    }
    args << QStringLiteral("-i") << inputPath;
    if (!trimEnd.trimmed().isEmpty()) {
        args << QStringLiteral("-to") << trimEnd.trimmed();
    }

    const QString fmt = targetFormat.trimmed().toLower();
    const QString qual = qualityPreset.trimmed().toLower();
    const bool audioTarget = extractAudioOnly || fmt == QStringLiteral("mp3")
                             || fmt == QStringLiteral("flac") || fmt == QStringLiteral("wav")
                             || fmt == QStringLiteral("ogg");

    if (audioTarget) {
        args << QStringLiteral("-vn");
        if (fmt == QStringLiteral("mp3")) {
            const QString br = (qual == QStringLiteral("high")) ? QStringLiteral("320k")
                               : (qual == QStringLiteral("small")) ? QStringLiteral("128k")
                                                                   : QStringLiteral("192k");
            args << QStringLiteral("-b:a") << br;
        }
    } else {
        if (resolutionPreset == QStringLiteral("1080p")) {
            args << QStringLiteral("-vf") << QStringLiteral("scale=-2:1080");
        } else if (resolutionPreset == QStringLiteral("720p")) {
            args << QStringLiteral("-vf") << QStringLiteral("scale=-2:720");
        } else if (resolutionPreset == QStringLiteral("480p")) {
            args << QStringLiteral("-vf") << QStringLiteral("scale=-2:480");
        }

        if (fmt == QStringLiteral("mp4") || fmt == QStringLiteral("mkv")) {
            const QString crf = (qual == QStringLiteral("high")) ? QStringLiteral("18")
                                : (qual == QStringLiteral("small")) ? QStringLiteral("28")
                                                                    : QStringLiteral("23");
            args << QStringLiteral("-c:v") << QStringLiteral("libx264")
                 << QStringLiteral("-crf") << crf
                 << QStringLiteral("-c:a") << QStringLiteral("aac");
        }
    }

    args << outputPath;
    return args;
}

bool MediaForgeEngine::convertMedia(const QString &targetFormat,
                                    const QString &qualityPreset,
                                    const QString &trimStart,
                                    const QString &trimEnd,
                                    const QString &resolutionPreset,
                                    bool extractAudioOnly,
                                    const QString &outputPathOrUrl)
{
    if (m_sourcePath.isEmpty()) {
        setStatus(QStringLiteral("Önce bir medya dosyası açın."));
        return false;
    }

    QString outPath = normalizePath(outputPathOrUrl);
    const QString fmt = targetFormat.trimmed().toLower();
    if (!outPath.endsWith(QLatin1Char('.') + fmt, Qt::CaseInsensitive)) {
        outPath += QLatin1Char('.') + fmt;
    }

    const bool isImageTarget = (fmt == QStringLiteral("png") || fmt == QStringLiteral("jpg")
                                || fmt == QStringLiteral("webp") || fmt == QStringLiteral("avif")
                                || fmt == QStringLiteral("bmp"));

    setBusy(true);
    QProcess proc;
    if (isImageTarget && m_magickAvailable) {
        QStringList args;
        args << m_sourcePath;
        if (qualityPreset.toLower() == QStringLiteral("high")) {
            args << QStringLiteral("-quality") << QStringLiteral("95");
        } else if (qualityPreset.toLower() == QStringLiteral("small")) {
            args << QStringLiteral("-quality") << QStringLiteral("72");
        } else {
            args << QStringLiteral("-quality") << QStringLiteral("85");
        }
        args << outPath;
        proc.start(QStringLiteral("magick"), args);
    } else if (m_ffmpegAvailable) {
        const QStringList args = buildFfmpegArgs(m_sourcePath, outPath, fmt, qualityPreset,
                                                 trimStart, trimEnd, resolutionPreset, extractAudioOnly);
        proc.start(QStringLiteral("ffmpeg"), args);
    } else {
        setBusy(false);
        setStatus(QStringLiteral("ffmpeg veya magick kurulu değil."));
        return false;
    }

    const bool finished = proc.waitForFinished(120000);
    setBusy(false);

    if (!finished || proc.exitCode() != 0 || !QFileInfo::exists(outPath)) {
        setStatus(QStringLiteral("Dönüştürme başarısız oldu."));
        return false;
    }

    m_outputSizeBytes = static_cast<quint64>(QFileInfo(outPath).size());
    m_lastOutputPath = outPath;
    m_comparisonSummary = formatSizeComparison(m_originalSizeBytes, m_outputSizeBytes);
    emit conversionChanged();
    setStatus(QStringLiteral("Tamamlandı: %1 (%2)").arg(QFileInfo(outPath).fileName(), m_comparisonSummary));
    return true;
}

QStringList MediaForgeEngine::buildMuxArgs(const QString &videoPath,
                                           const QString &audioPath,
                                           const QString &outputPath)
{
    return {
        QStringLiteral("-y"),
        QStringLiteral("-i"), videoPath,
        QStringLiteral("-i"), audioPath,
        QStringLiteral("-c:v"), QStringLiteral("copy"),
        QStringLiteral("-c:a"), QStringLiteral("aac"),
        QStringLiteral("-shortest"),
        outputPath,
    };
}

bool MediaForgeEngine::mergeVideoAndAudio(const QString &videoPathOrUrl,
                                          const QString &audioPathOrUrl,
                                          const QString &outputPathOrUrl)
{
    if (!m_ffmpegAvailable) {
        setStatus(QStringLiteral("Ses + video birleştirme için ffmpeg gereklidir."));
        return false;
    }
    const QString vPath = normalizePath(videoPathOrUrl);
    const QString aPath = normalizePath(audioPathOrUrl);
    QString outPath = normalizePath(outputPathOrUrl);
    if (vPath.isEmpty() || aPath.isEmpty() || outPath.isEmpty()) {
        setStatus(QStringLiteral("Video, ses ve çıktı yolu seçilmelidir."));
        return false;
    }
    if (!outPath.endsWith(QStringLiteral(".mp4"), Qt::CaseInsensitive)
        && !outPath.endsWith(QStringLiteral(".mkv"), Qt::CaseInsensitive)) {
        outPath += QStringLiteral(".mp4");
    }

    setBusy(true);
    QProcess proc;
    proc.start(QStringLiteral("ffmpeg"), buildMuxArgs(vPath, aPath, outPath));
    const bool finished = proc.waitForFinished(120000);
    setBusy(false);

    if (!finished || proc.exitCode() != 0 || !QFileInfo::exists(outPath)) {
        setStatus(QStringLiteral("Ses ve video birleştirme başarısız oldu."));
        return false;
    }

    m_outputSizeBytes = static_cast<quint64>(QFileInfo(outPath).size());
    m_lastOutputPath = outPath;
    emit conversionChanged();
    setStatus(QStringLiteral("Birleştirildi: %1 (%2)")
                  .arg(QFileInfo(outPath).fileName(), formatBytes(m_outputSizeBytes)));
    return true;
}

int MediaForgeEngine::convertFolderBatch(const QString &inputFolderOrUrl,
                                         const QString &outputFolderOrUrl,
                                         const QString &targetFormat,
                                         const QString &qualityPreset)
{
    const QString inPath = normalizePath(inputFolderOrUrl);
    const QString outPath = normalizePath(outputFolderOrUrl);
    QDir inDir(inPath);
    if (!inDir.exists()) {
        setStatus(QStringLiteral("Giriş klasörü bulunamadı: %1").arg(inPath));
        return 0;
    }
    QDir outDir(outPath);
    if (!outDir.exists() && !QDir().mkpath(outPath)) {
        setStatus(QStringLiteral("Çıkış klasörü oluşturulamadı: %1").arg(outPath));
        return 0;
    }

    const QStringList filters = {
        QStringLiteral("*.mp4"), QStringLiteral("*.mkv"), QStringLiteral("*.webm"),
        QStringLiteral("*.mov"), QStringLiteral("*.mp3"), QStringLiteral("*.flac"),
        QStringLiteral("*.wav"), QStringLiteral("*.ogg"), QStringLiteral("*.png"),
        QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.webp")
    };
    const QFileInfoList files = inDir.entryInfoList(filters, QDir::Files, QDir::Name);
    int converted = 0;
    const QString fmt = targetFormat.trimmed().toLower();

    for (const QFileInfo &fi : files) {
        if (openMedia(fi.absoluteFilePath())) {
            const QString target = outDir.filePath(fi.completeBaseName() + QLatin1Char('.') + fmt);
            if (convertMedia(fmt, qualityPreset, QString(), QString(), QStringLiteral("Orijinal"), false, target)) {
                converted++;
            }
        }
    }

    setStatus(QStringLiteral("Toplu dönüştürme tamamlandı: %1 / %2 dosya (%3).")
                  .arg(converted)
                  .arg(files.size())
                  .arg(fmt.toUpper()));
    return converted;
}

bool MediaForgeEngine::openLastOutput() const
{
    if (m_lastOutputPath.isEmpty() || !QFileInfo::exists(m_lastOutputPath)) return false;
    return QProcess::startDetached(QStringLiteral("xdg-open"), {m_lastOutputPath});
}

bool MediaForgeEngine::openLastOutputFolder() const
{
    if (m_lastOutputPath.isEmpty()) return false;
    const QString dir = QFileInfo(m_lastOutputPath).absolutePath();
    if (!QFileInfo::exists(dir)) return false;
    return QProcess::startDetached(QStringLiteral("xdg-open"), {dir});
}

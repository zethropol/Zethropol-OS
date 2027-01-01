#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class MediaForgeEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString sourcePath READ sourcePath NOTIFY mediaChanged)
    Q_PROPERTY(QString sourceFileName READ sourceFileName NOTIFY mediaChanged)
    Q_PROPERTY(QString mediaType READ mediaType NOTIFY mediaChanged)
    Q_PROPERTY(QString codecInfo READ codecInfo NOTIFY mediaChanged)
    Q_PROPERTY(QString resolutionInfo READ resolutionInfo NOTIFY mediaChanged)
    Q_PROPERTY(QString durationInfo READ durationInfo NOTIFY mediaChanged)
    Q_PROPERTY(QString originalSizeFormatted READ originalSizeFormatted NOTIFY mediaChanged)
    Q_PROPERTY(QString outputSizeFormatted READ outputSizeFormatted NOTIFY conversionChanged)
    Q_PROPERTY(QString lastOutputPath READ lastOutputPath NOTIFY conversionChanged)
    Q_PROPERTY(QString comparisonSummary READ comparisonSummary NOTIFY conversionChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool ffmpegAvailable READ ffmpegAvailable CONSTANT)
    Q_PROPERTY(bool magickAvailable READ magickAvailable CONSTANT)

public:
    explicit MediaForgeEngine(QObject *parent = nullptr);

    QString sourcePath() const { return m_sourcePath; }
    QString sourceFileName() const { return m_sourceFileName; }
    QString mediaType() const { return m_mediaType; }
    QString codecInfo() const { return m_codecInfo; }
    QString resolutionInfo() const { return m_resolutionInfo; }
    QString durationInfo() const { return m_durationInfo; }
    QString originalSizeFormatted() const { return formatBytes(m_originalSizeBytes); }
    QString outputSizeFormatted() const { return formatBytes(m_outputSizeBytes); }
    QString lastOutputPath() const { return m_lastOutputPath; }
    QString comparisonSummary() const { return m_comparisonSummary; }
    QString statusMessage() const { return m_statusMessage; }
    bool busy() const { return m_busy; }
    bool ffmpegAvailable() const { return m_ffmpegAvailable; }
    bool magickAvailable() const { return m_magickAvailable; }

    Q_INVOKABLE bool openMedia(const QString &filePathOrUrl);
    Q_INVOKABLE bool convertMedia(const QString &targetFormat,
                                  const QString &qualityPreset,
                                  const QString &trimStart,
                                  const QString &trimEnd,
                                  const QString &resolutionPreset,
                                  bool extractAudioOnly,
                                  const QString &outputPathOrUrl);
    Q_INVOKABLE bool mergeVideoAndAudio(const QString &videoPathOrUrl,
                                        const QString &audioPathOrUrl,
                                        const QString &outputPathOrUrl);
    Q_INVOKABLE int convertFolderBatch(const QString &inputFolderOrUrl,
                                       const QString &outputFolderOrUrl,
                                       const QString &targetFormat,
                                       const QString &qualityPreset);
    Q_INVOKABLE bool openLastOutput() const;
    Q_INVOKABLE bool openLastOutputFolder() const;

    static QString normalizePath(const QString &pathOrUrl);
    static QString detectMediaType(const QString &filePath);
    static QString formatBytes(quint64 bytes);
    static QString formatSizeComparison(quint64 origBytes, quint64 outBytes);
    static QStringList buildMuxArgs(const QString &videoPath,
                                    const QString &audioPath,
                                    const QString &outputPath);
    static QStringList buildFfmpegArgs(const QString &inputPath,
                                       const QString &outputPath,
                                       const QString &targetFormat,
                                       const QString &qualityPreset,
                                       const QString &trimStart,
                                       const QString &trimEnd,
                                       const QString &resolutionPreset,
                                       bool extractAudioOnly);

signals:
    void mediaChanged();
    void conversionChanged();
    void statusMessageChanged();
    void busyChanged();

private:
    void setStatus(const QString &msg);
    void setBusy(bool b);
    void probeMedia(const QString &filePath);

    QString m_sourcePath;
    QString m_sourceFileName;
    QString m_mediaType;
    QString m_codecInfo = QStringLiteral("-");
    QString m_resolutionInfo = QStringLiteral("-");
    QString m_durationInfo = QStringLiteral("-");
    quint64 m_originalSizeBytes = 0;
    quint64 m_outputSizeBytes = 0;
    QString m_lastOutputPath;
    QString m_comparisonSummary;
    QString m_statusMessage = QStringLiteral("Video, ses veya görsel dosyasını sürükleyip bırakın.");
    bool m_busy = false;
    bool m_ffmpegAvailable = false;
    bool m_magickAvailable = false;
};

#pragma once

#include "ZepicaTypes.h"
#include "IZepicaBackend.h"

#include <QImage>
#include <QString>
#include <QVector>

namespace zethropol::zepica {

class ZepicaStore {
public:
    explicit ZepicaStore(const QString &baseDataDir = QString());

    QString baseDataDir() const;
    void setBaseDataDir(const QString &dir);
    QString outputsDir() const;
    QString historyFilePath() const;

    bool saveImageAtomic(const QImage &image,
                         const QString &filePath,
                         QString *sha256Out = nullptr,
                         QString *errorOut = nullptr) const;
    bool savePngBytesAtomic(const QByteArray &pngBytes,
                            const QString &filePath,
                            QString *diskSha256Out = nullptr,
                            QString *errorOut = nullptr) const;
    bool saveMetadataAtomic(const GenerationRecord &record,
                            QString *errorOut = nullptr) const;
    bool saveDiagnosticAtomic(const DiagnosticRecord &record,
                              QString *errorOut = nullptr) const;
    bool deleteDiagnostic(const QString &taskId, QString *errorOut = nullptr) const;
    QString diagnosticPath(const QString &taskId) const;
    void setDiagnosticQuotas(qint64 maxFileBytes, qint64 maxTotalBytes);

    bool loadHistory(QVector<GenerationRecord> &outHistory, QString *errorOut = nullptr) const;
    bool saveHistory(const QVector<GenerationRecord> &history, QString *errorOut = nullptr) const;

    static QString defaultBaseDataDir();

private:
    QString m_baseDataDir;
    qint64 m_diagnosticsMaxFileBytes = 4 * 1024 * 1024;
    qint64 m_diagnosticsMaxTotalBytes = 256 * 1024 * 1024;
};

} // namespace zethropol::zepica

#pragma once

#include "ZepicaTypes.h"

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
    bool saveMetadataAtomic(const GenerationRecord &record,
                            QString *errorOut = nullptr) const;

    bool loadHistory(QVector<GenerationRecord> &outHistory, QString *errorOut = nullptr) const;
    bool saveHistory(const QVector<GenerationRecord> &history, QString *errorOut = nullptr) const;

    static QString defaultBaseDataDir();

private:
    QString m_baseDataDir;
};

} // namespace zethropol::zepica

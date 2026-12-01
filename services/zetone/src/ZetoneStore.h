#pragma once

#include "ZetoneTypes.h"

#include <QByteArray>
#include <QString>
#include <QVector>

namespace zethropol::zetone {

class ZetoneStore {
public:
    explicit ZetoneStore(const QString &baseDataDir = QString());

    QString baseDataDir() const;
    void setBaseDataDir(const QString &dir);
    QString outputsDir() const;
    QString historyFilePath() const;

    bool saveBytesAtomic(const QString &filePath,
                         const QByteArray &data,
                         QString *sha256Out = nullptr,
                         QString *errorOut = nullptr) const;
    bool saveMetadataAtomic(const CompositionRecord &record,
                            const LyricsProsodyReport &prosody,
                            QString *errorOut = nullptr) const;

    bool loadHistory(QVector<CompositionRecord> &outHistory, QString *errorOut = nullptr) const;
    bool saveHistory(const QVector<CompositionRecord> &history, QString *errorOut = nullptr) const;

    static QString defaultBaseDataDir();

private:
    QString m_baseDataDir;
};

} // namespace zethropol::zetone

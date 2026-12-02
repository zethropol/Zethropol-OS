#pragma once

#include "ZetoneStore.h"
#include "ZetoneTypes.h"

#include <QByteArray>
#include <QString>

namespace zethropol::zetone {

class ZetoneEngine {
public:
    explicit ZetoneEngine(const QString &baseDataDir = QString());

    ZetoneStore &store();
    const ZetoneStore &store() const;

    bool compose(const CompositionRequest &request,
                 CompositionRecord &outRecord,
                 QString *errorOut = nullptr);

    bool executeAnchaEnvelope(const QJsonObject &envelope,
                              CompositionRecord &outRecord,
                              QJsonObject *anchaResultOut = nullptr,
                              QString *errorOut = nullptr);

    static QString generateTurkishLyrics(const CompositionRequest &request,
                                         const MusicProfile &music,
                                         qint64 resolvedSeed);
    static QByteArray synthesizeLocalDevWav(const CompositionRequest &request,
                                            const MusicProfile &music,
                                            qint64 resolvedSeed);

private:
    ZetoneStore m_store;
};

} // namespace zethropol::zetone

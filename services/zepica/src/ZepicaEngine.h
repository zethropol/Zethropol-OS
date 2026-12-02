#pragma once

#include "ZepicaStore.h"
#include "ZepicaTypes.h"

#include <QImage>
#include <QString>

namespace zethropol::zepica {

class ZepicaEngine {
public:
    explicit ZepicaEngine(const QString &baseDataDir = QString());

    ZepicaStore &store();
    const ZepicaStore &store() const;

    bool generate(const GenerationRequest &request,
                  GenerationRecord &outRecord,
                  QString *errorOut = nullptr);

    bool executeAnchaEnvelope(const QJsonObject &envelope,
                              GenerationRecord &outRecord,
                              QJsonObject *anchaResultOut = nullptr,
                              QString *errorOut = nullptr);

    static QImage renderLocalDevPreview(const GenerationRequest &request,
                                        const StyleProfile &profile,
                                        qint64 resolvedSeed);

private:
    ZepicaStore m_store;
};

} // namespace zethropol::zepica

#pragma once

#include "AnchaTypes.h"

#include <QString>
#include <QVector>

namespace zethropol::ancha {

class AnchaStore {
public:
    explicit AnchaStore(const QString &baseDataDir = QString());

    QString baseDataDir() const;
    void setBaseDataDir(const QString &dir);
    QString stateFilePath() const;

    static constexpr int CurrentStateVersion = 2;

    bool loadState(QVector<AnchaJob> &outJobs,
                   QVector<ModelWorkerInfo> &outModels,
                   ExecutionProfile *outProfile = nullptr,
                   QString *errorOut = nullptr,
                   bool *migratedOut = nullptr) const;
    bool saveState(const QVector<AnchaJob> &jobs,
                   const QVector<ModelWorkerInfo> &models,
                   ExecutionProfile profile = ExecutionProfile::DevPc,
                   QString *errorOut = nullptr) const;

    OllamaRuntimeConfig loadRuntimeConfig() const;
    QString configFilePath() const;

    static QString defaultBaseDataDir();

private:
    QString m_baseDataDir;
};

} // namespace zethropol::ancha

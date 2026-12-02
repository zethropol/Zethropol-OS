#pragma once

#include "WidgetScalingTypes.h"

#include <QString>

namespace zethropol::scaling {

class ScalingStore {
public:
    explicit ScalingStore(const QString &configDir = QString());

    QString configDir() const { return m_configDir; }
    QString configFilePath() const;

    bool load(ScalingConfig *outConfig, QString *errorOut = nullptr) const;
    bool save(const ScalingConfig &config, QString *errorOut = nullptr) const;

    static QString defaultConfigDir();

private:
    QString m_configDir;
};

} // namespace zethropol::scaling

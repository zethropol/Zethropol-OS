#pragma once

#include "WindowGlowTypes.h"

#include <QString>

namespace zethropol::windowglow {

class WindowGlowStore {
public:
    explicit WindowGlowStore(const QString &configDir = QString());

    QString configDir() const { return m_configDir; }
    QString configFilePath() const;

    bool load(WindowGlowConfig *outConfig, QString *errorOut = nullptr) const;
    bool save(const WindowGlowConfig &config, QString *errorOut = nullptr) const;

    static QString defaultConfigDir();

private:
    QString m_configDir;
};

} // namespace zethropol::windowglow

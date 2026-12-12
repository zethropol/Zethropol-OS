#pragma once

#include "tray/TrayTypes.h"

#include <QString>

namespace zethropol::devicecenter {

class TraySettingsStore {
public:
    static constexpr int kSchemaVersion = 1;

    explicit TraySettingsStore(const QString &storageDir = QString());

    [[nodiscard]] QString settingsFilePath() const;
    bool load(TraySettings &outSettings, QString *errorOut = nullptr) const;
    bool save(const TraySettings &settings, QString *errorOut = nullptr) const;

private:
    QString m_storageDir;
};

} // namespace zethropol::devicecenter

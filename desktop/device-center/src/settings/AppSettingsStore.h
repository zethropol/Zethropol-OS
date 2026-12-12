#pragma once

#include "settings/AppSettingsTypes.h"

#include <QString>

namespace zethropol::devicecenter {

struct AppSettingsLoadResult {
    bool ok = true;
    bool fileMissing = false;
    bool corruptOrUnsupported = false;
    QString errorMessage;
};

class AppSettingsStore {
public:
    static constexpr int kSchemaVersion = 1;

    explicit AppSettingsStore(const QString &storageDir = QString());

    [[nodiscard]] QString storageDir() const { return m_storageDir; }
    [[nodiscard]] QString settingsFilePath() const;

    AppSettingsLoadResult load(AppSettings &outSettings);
    bool save(const AppSettings &settings, QString *errorOut = nullptr, bool forceOverwrite = false);

    [[nodiscard]] bool isProtectedDueToError() const noexcept { return m_protected; }
    [[nodiscard]] int writeCount() const noexcept { return m_writeCount; }

private:
    QString m_storageDir;
    bool m_protected = false;
    int m_writeCount = 0;
};

} // namespace zethropol::devicecenter

#pragma once

#include <QString>

namespace zethropol::devicecenter {

/**
 * Stage 14 — XDG Autostart entry manager for Zethropol Device Center.
 * Writes/removes ~/.config/autostart/org.zethropol.device-center.desktop
 * atomically via QSaveFile. Accepts a custom configDir for hermetic unit tests.
 */
class AutostartManager {
public:
    explicit AutostartManager(const QString &xdgConfigHomeOverride = QString());

    QString desktopFilePath() const;
    bool isEnabled() const;
    bool setEnabled(bool enabled, QString *errorOut = nullptr) const;

private:
    QString m_configHome;
};

} // namespace zethropol::devicecenter

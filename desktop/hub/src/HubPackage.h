#pragma once

#include <QString>

namespace zethropol::hub {

enum class PackageCategory {
    Application,
    Widget,
    Theme,
    System
};

enum class InstallState {
    NotInstalled,
    UpToDate,
    UpdateAvailable
};

struct HubPackage {
    QString name;
    QString displayName;
    QString description;
    QString repoVersion;
    QString installedVersion;
    QString packageFilePath;
    QString arch;
    bool fromSyncRepo = false;
    PackageCategory category = PackageCategory::Application;
    InstallState state = InstallState::NotInstalled;
};

} // namespace zethropol::hub

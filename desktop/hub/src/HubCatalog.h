#pragma once

#include "HubPackage.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace zethropol::hub {

class HubCatalog {
public:
    static PackageCategory classifyPackage(const QString &pkgName);
    static QString categoryKey(PackageCategory category);
    static QString formatDisplayName(const QString &pkgName);
    static QString defaultDescription(const QString &pkgName, PackageCategory category);

    // Parses "<name>-<pkgver>-<pkgrel>-<arch>.pkg.tar.zst"
    static bool parsePackageFilename(const QString &fileName,
                                     QString *outName,
                                     QString *outVersion,
                                     QString *outArch);

    // Compares two Arch package versions ("0.1.0-9" vs "0.1.0-10")
    // Returns <0 if a < b, 0 if equal, >0 if a > b.
    static int compareVersions(const QString &a, const QString &b);

    static QString resolveRepoDirectory(const QString &overrideDir = {});
    static QHash<QString, QString> queryInstalledPackages();
    static QHash<QString, QString> querySyncRepoPackages(const QString &repoName = QStringLiteral("zethropol-local"));

    static QList<HubPackage> loadPackages(const QString &repoDir,
                                          const QHash<QString, QString> &installedMap,
                                          const QHash<QString, QString> &syncRepoMap = {});
};

} // namespace zethropol::hub

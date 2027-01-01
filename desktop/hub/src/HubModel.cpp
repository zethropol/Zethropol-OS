#include "HubModel.h"
#include "HubCatalog.h"

#include <QFileInfo>
#include <QProcess>

namespace zethropol::hub {

HubModel::HubModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_repoDir(HubCatalog::resolveRepoDirectory()) {
    refresh();
}

int HubModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return m_filtered.size();
}

QVariant HubModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filtered.size()) {
        return {};
    }
    const HubPackage &pkg = m_filtered.at(index.row());
    switch (role) {
    case NameRole:               return pkg.name;
    case DisplayNameRole:        return pkg.displayName;
    case DescriptionRole:        return pkg.description;
    case RepoVersionRole:        return pkg.repoVersion;
    case InstalledVersionRole:   return pkg.installedVersion;
    case PackageFilePathRole:    return pkg.packageFilePath;
    case ArchRole:               return pkg.arch;
    case CategoryKeyRole:        return HubCatalog::categoryKey(pkg.category);
    case StateKeyRole:
        switch (pkg.state) {
        case InstallState::NotInstalled:    return QStringLiteral("not_installed");
        case InstallState::UpToDate:        return QStringLiteral("up_to_date");
        case InstallState::UpdateAvailable: return QStringLiteral("update_available");
        }
        return QStringLiteral("not_installed");
    case CanInstallOrUpdateRole:
        return pkg.fromSyncRepo || (!pkg.packageFilePath.isEmpty() && QFileInfo::exists(pkg.packageFilePath));
    }
    return {};
}

QHash<int, QByteArray> HubModel::roleNames() const {
    return {
        {NameRole, "pkgName"},
        {DisplayNameRole, "displayName"},
        {DescriptionRole, "description"},
        {RepoVersionRole, "repoVersion"},
        {InstalledVersionRole, "installedVersion"},
        {PackageFilePathRole, "packageFilePath"},
        {ArchRole, "arch"},
        {CategoryKeyRole, "categoryKey"},
        {StateKeyRole, "stateKey"},
        {CanInstallOrUpdateRole, "canInstallOrUpdate"},
    };
}

void HubModel::setActiveCategory(const QString &category) {
    if (m_activeCategory == category) return;
    m_activeCategory = category;
    emit activeCategoryChanged();
    rebuildFiltered();
}

void HubModel::setSearchQuery(const QString &query) {
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    emit searchQueryChanged();
    rebuildFiltered();
}

void HubModel::setStatusFilter(const QString &filter) {
    if (m_statusFilter == filter) return;
    m_statusFilter = filter;
    emit statusFilterChanged();
    rebuildFiltered();
}

void HubModel::refresh() {
    m_repoDir = HubCatalog::resolveRepoDirectory();
    const auto installed = HubCatalog::queryInstalledPackages();
    const auto syncRepo = HubCatalog::querySyncRepoPackages();
    m_allPackages = HubCatalog::loadPackages(m_repoDir, installed, syncRepo);

    m_appsCount = 0;
    m_widgetsCount = 0;
    m_themesCount = 0;
    m_updatesCount = 0;

    for (const HubPackage &pkg : m_allPackages) {
        if (pkg.category == PackageCategory::Application) ++m_appsCount;
        else if (pkg.category == PackageCategory::Widget) ++m_widgetsCount;
        else if (pkg.category == PackageCategory::Theme) ++m_themesCount;

        if (pkg.state == InstallState::UpdateAvailable
            && (pkg.fromSyncRepo || !pkg.packageFilePath.isEmpty())) {
            ++m_updatesCount;
        }
    }

    emit catalogChanged();
    rebuildFiltered();
    setStatusMessage(QStringLiteral("Depo tarandı: %1 paket (%2 güncelleme)")
                         .arg(m_allPackages.size())
                         .arg(m_updatesCount));
}

void HubModel::rebuildFiltered() {
    beginResetModel();
    m_filtered.clear();
    const QString q = m_searchQuery.trimmed().toLower();

    for (const HubPackage &pkg : m_allPackages) {
        if (HubCatalog::categoryKey(pkg.category) != m_activeCategory) {
            continue;
        }
        if (m_statusFilter == QStringLiteral("updates") && pkg.state != InstallState::UpdateAvailable) {
            continue;
        }
        if (m_statusFilter == QStringLiteral("installed") && pkg.state == InstallState::NotInstalled) {
            continue;
        }
        if (m_statusFilter == QStringLiteral("available") && pkg.state != InstallState::NotInstalled) {
            continue;
        }
        if (!q.isEmpty()) {
            const bool match = pkg.name.toLower().contains(q) ||
                               pkg.displayName.toLower().contains(q) ||
                               pkg.description.toLower().contains(q);
            if (!match) continue;
        }
        m_filtered.append(pkg);
    }
    endResetModel();
}

void HubModel::installOrUpdatePackage(const QString &pkgName) {
    if (m_busy) return;
    for (const HubPackage &pkg : m_allPackages) {
        if (pkg.name == pkgName) {
            if (pkg.fromSyncRepo) {
                runPacmanSyncInstall({pkg.name}, pkg.displayName);
                return;
            }
            if (pkg.packageFilePath.isEmpty() || !QFileInfo::exists(pkg.packageFilePath)) {
                setStatusMessage(QStringLiteral("Paket kaynağı bulunamadı: %1").arg(pkgName));
                return;
            }
            runPacmanInstall({pkg.packageFilePath}, pkg.displayName);
            return;
        }
    }
}

void HubModel::updateAllAvailable() {
    if (m_busy) return;
    QStringList syncNames;
    QStringList localFiles;
    for (const HubPackage &pkg : m_allPackages) {
        if (pkg.state != InstallState::UpdateAvailable) {
            continue;
        }
        if (pkg.fromSyncRepo) {
            syncNames.append(pkg.name);
        } else if (!pkg.packageFilePath.isEmpty() && QFileInfo::exists(pkg.packageFilePath)) {
            localFiles.append(pkg.packageFilePath);
        }
    }
    if (!syncNames.isEmpty()) {
        runPacmanSyncInstall(syncNames, QStringLiteral("%1 güncelleme").arg(syncNames.size()));
        return;
    }
    if (localFiles.isEmpty()) {
        setStatusMessage(QStringLiteral("Tüm Zethropol paketleri zaten güncel."));
        return;
    }
    runPacmanInstall(localFiles, QStringLiteral("%1 güncelleme").arg(localFiles.size()));
}

void HubModel::runPacmanSyncInstall(const QStringList &pkgNames, const QString &label) {
    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
    }

    setBusy(true);
    setStatusMessage(QStringLiteral("Depodan güncelleniyor: %1 (PolicyKit yetkilendirmesi bekleniyor)...").arg(label));
    appendLog(QStringLiteral("\n==> pkexec pacman -Sy --needed --noconfirm %1\n").arg(pkgNames.join(QLatin1Char(' '))));

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        if (m_process) {
            appendLog(QString::fromUtf8(m_process->readAllStandardOutput()));
        }
    });

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, label](int exitCode, QProcess::ExitStatus exitStatus) {
        setBusy(false);
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            appendLog(QStringLiteral("==> Tamamlandı: %1\n").arg(label));
            refresh();
            setStatusMessage(QStringLiteral("Başarıyla güncellendi: %1").arg(label));
        } else {
            appendLog(QStringLiteral("==> Hata (çıkış kodu: %1)\n").arg(exitCode));
            setStatusMessage(QStringLiteral("İşlem iptal edildi veya hata oluştu (kod: %1)").arg(exitCode));
        }
    });

    QStringList args;
    args << QStringLiteral("pacman") << QStringLiteral("-Sy")
         << QStringLiteral("--needed") << QStringLiteral("--noconfirm");
    args.append(pkgNames);
    m_process->start(QStringLiteral("pkexec"), args);
}

void HubModel::runPacmanInstall(const QStringList &pkgFiles, const QString &label) {
    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
    }

    setBusy(true);
    setStatusMessage(QStringLiteral("Yükleniyor: %1 (PolicyKit yetkilendirmesi bekleniyor)...").arg(label));
    appendLog(QStringLiteral("\n==> pkexec pacman -U --needed --noconfirm (%1 paket)\n").arg(pkgFiles.size()));

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        if (m_process) {
            appendLog(QString::fromUtf8(m_process->readAllStandardOutput()));
        }
    });

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, label](int exitCode, QProcess::ExitStatus exitStatus) {
        setBusy(false);
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            appendLog(QStringLiteral("==> Tamamlandı: %1\n").arg(label));
            refresh();
            setStatusMessage(QStringLiteral("Başarıyla yüklendi: %1").arg(label));
        } else {
            appendLog(QStringLiteral("==> Hata (çıkış kodu: %1)\n").arg(exitCode));
            setStatusMessage(QStringLiteral("İşlem iptal edildi veya hata oluştu (kod: %1)").arg(exitCode));
        }
    });

    QStringList args;
    args << QStringLiteral("pacman") << QStringLiteral("-U")
         << QStringLiteral("--needed") << QStringLiteral("--noconfirm");
    args.append(pkgFiles);
    m_process->start(QStringLiteral("pkexec"), args);
}

void HubModel::restartPlasma() {
    if (m_busy) return;
    appendLog(QStringLiteral("\n==> systemctl --user restart plasma-plasmashell.service\n"));
    QProcess::startDetached(QStringLiteral("systemctl"),
                            {QStringLiteral("--user"), QStringLiteral("restart"),
                             QStringLiteral("plasma-plasmashell.service")});
    setStatusMessage(QStringLiteral("Plasma masaüstü yenileniyor..."));
}

void HubModel::removePackage(const QString &pkgName) {
    if (m_busy) return;
    if (!pkgName.startsWith(QStringLiteral("zethropol-"))) {
        setStatusMessage(QStringLiteral("Yalnızca Zethropol paketleri kaldırılabilir."));
        return;
    }
    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
    }
    setBusy(true);
    setStatusMessage(QStringLiteral("Kaldırılıyor: %1 (PolicyKit yetkilendirmesi bekleniyor)...").arg(pkgName));
    appendLog(QStringLiteral("\n==> pkexec pacman -R --noconfirm %1\n").arg(pkgName));

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        if (m_process) appendLog(QString::fromUtf8(m_process->readAllStandardOutput()));
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, pkgName](int exitCode, QProcess::ExitStatus exitStatus) {
        setBusy(false);
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            appendLog(QStringLiteral("==> Kaldırıldı: %1\n").arg(pkgName));
            refresh();
            setStatusMessage(QStringLiteral("Başarıyla kaldırıldı: %1").arg(pkgName));
        } else {
            appendLog(QStringLiteral("==> Hata (çıkış kodu: %1)\n").arg(exitCode));
            setStatusMessage(QStringLiteral("Kaldırma iptal edildi veya hata oluştu (kod: %1)").arg(exitCode));
        }
    });
    m_process->start(QStringLiteral("pkexec"),
                     {QStringLiteral("pacman"), QStringLiteral("-R"), QStringLiteral("--noconfirm"), pkgName});
}

void HubModel::launchPackage(const QString &pkgName) {
    if (pkgName.trimmed().isEmpty()) return;
    const bool ok = QProcess::startDetached(pkgName, {});
    if (ok) {
        setStatusMessage(QStringLiteral("Başlatıldı: %1").arg(pkgName));
    } else {
        setStatusMessage(QStringLiteral("Başlatılamadı: %1").arg(pkgName));
    }
}

void HubModel::applyThemePackage(const QString &pkgName) {
    if (m_busy) return;
    QString applyBin;
    QString label;
    if (pkgName == QStringLiteral("zethropol-theme")) {
        applyBin = QStringLiteral("zethropol-apply-theme");
        label = QStringLiteral("Neon Navy");
    } else if (pkgName == QStringLiteral("zethropol-theme-amber")) {
        applyBin = QStringLiteral("zethropol-apply-amber-theme");
        label = QStringLiteral("Amber Night");
    } else if (pkgName == QStringLiteral("zethropol-theme-slate-mist")) {
        applyBin = QStringLiteral("zethropol-apply-slate-mist-theme");
        label = QStringLiteral("Slate Mist");
    } else {
        setStatusMessage(QStringLiteral("Bu tema paketi için otomatik uygulama betiği tanımlı değil."));
        return;
    }

    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
    }
    setBusy(true);
    setStatusMessage(QStringLiteral("Tema uygulanıyor: %1...").arg(label));
    appendLog(QStringLiteral("\n==> %1\n").arg(applyBin));

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        if (m_process) appendLog(QString::fromUtf8(m_process->readAllStandardOutput()));
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, label](int exitCode, QProcess::ExitStatus exitStatus) {
        setBusy(false);
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            appendLog(QStringLiteral("==> Tema uygulandı: %1\n").arg(label));
            setStatusMessage(QStringLiteral("Tema başarıyla uygulandı: %1").arg(label));
        } else {
            appendLog(QStringLiteral("==> Hata (çıkış kodu: %1)\n").arg(exitCode));
            setStatusMessage(QStringLiteral("Tema uygulanırken hata oluştu (kod: %1)").arg(exitCode));
        }
    });
    m_process->start(applyBin, {});
}

void HubModel::clearLog() {
    if (m_logOutput.isEmpty()) return;
    m_logOutput.clear();
    emit logOutputChanged();
}

void HubModel::appendLog(const QString &text) {
    m_logOutput.append(text);
    if (m_logOutput.size() > 32768) {
        m_logOutput = m_logOutput.right(24576);
    }
    emit logOutputChanged();
}

void HubModel::setBusy(bool b) {
    if (m_busy == b) return;
    m_busy = b;
    emit busyChanged();
}

void HubModel::setStatusMessage(const QString &msg) {
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    emit statusMessageChanged();
}

} // namespace zethropol::hub

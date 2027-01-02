#include "HubCatalog.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace zethropol::hub {

namespace {

const QSet<QString> &systemServicePackages() {
    static const QSet<QString> kSystem = {
        QStringLiteral("zethropol-base"),
        QStringLiteral("zethropol-applications"),
        QStringLiteral("zethropol-configuration"),
        QStringLiteral("zethropol-update"),
        QStringLiteral("zethropol-hardware"),
        QStringLiteral("zethropol-monitoring"),
        QStringLiteral("zethropol-security"),
        QStringLiteral("zethropol-services"),
        QStringLiteral("zethropol-power"),
        QStringLiteral("zethropol-performance"),
        QStringLiteral("zethropol-diagnostics"),
        QStringLiteral("zethropol-recovery"),
        QStringLiteral("zethropol-zci-daemon"),
        QStringLiteral("zethropol-zci-runtime"),
        QStringLiteral("zethropol-zci-agent"),
        QStringLiteral("zethropol-zepica-sdcpp"),
    };
    return kSystem;
}

const QSet<QString> &explicitWidgetPackages() {
    static const QSet<QString> kWidgets = {
        QStringLiteral("zethropol-birthday"),
        QStringLiteral("zethropol-briefing"),
        QStringLiteral("zethropol-daily-info"),
        QStringLiteral("zethropol-serendipity"),
        QStringLiteral("zethropol-todo"),
        QStringLiteral("zethropol-translator"),
        QStringLiteral("zethropol-weather"),
    };
    return kWidgets;
}

int compareSegment(const QString &a, const QString &b) {
    bool aOk = false;
    bool bOk = false;
    const qint64 aNum = a.toLongLong(&aOk);
    const qint64 bNum = b.toLongLong(&bOk);
    if (aOk && bOk) {
        if (aNum < bNum) return -1;
        if (aNum > bNum) return 1;
        return 0;
    }
    const int cmp = a.compare(b);
    return cmp < 0 ? -1 : (cmp > 0 ? 1 : 0);
}

} // namespace

PackageCategory HubCatalog::classifyPackage(const QString &pkgName) {
    const QString lower = pkgName.toLower();
    if (lower == QStringLiteral("zethropol-theme") ||
        lower.contains(QStringLiteral("-theme")) ||
        lower.contains(QStringLiteral("-icons")) ||
        lower.contains(QStringLiteral("-cursor")) ||
        lower.contains(QStringLiteral("-wallpaper"))) {
        return PackageCategory::Theme;
    }
    if (lower.endsWith(QStringLiteral("-widget")) ||
        explicitWidgetPackages().contains(lower)) {
        return PackageCategory::Widget;
    }
    if (systemServicePackages().contains(lower)) {
        return PackageCategory::System;
    }
    return PackageCategory::Application;
}

QString HubCatalog::categoryKey(PackageCategory category) {
    switch (category) {
    case PackageCategory::Application: return QStringLiteral("apps");
    case PackageCategory::Widget:      return QStringLiteral("widgets");
    case PackageCategory::Theme:       return QStringLiteral("themes");
    case PackageCategory::System:      return QStringLiteral("system");
    }
    return QStringLiteral("apps");
}

QString HubCatalog::formatDisplayName(const QString &pkgName) {
    if (pkgName == QStringLiteral("zethropol-window-glow")) {
        return QStringLiteral("Zethropol Window Effect");
    }
    QString stripped = pkgName;
    if (stripped.startsWith(QStringLiteral("zethropol-"))) {
        stripped.remove(0, 10);
    }
    const QStringList parts = stripped.split(QLatin1Char('-'), Qt::SkipEmptyParts);
    QStringList formatted;
    for (const QString &part : parts) {
        if (part == QStringLiteral("tv")) {
            formatted << QStringLiteral("TV");
        } else if (part == QStringLiteral("zci")) {
            formatted << QStringLiteral("ZCI");
        } else if (part == QStringLiteral("ancha")) {
            formatted << QStringLiteral("ANCHA");
        } else if (part == QStringLiteral("zepica")) {
            formatted << QStringLiteral("ZEPICA");
        } else if (part == QStringLiteral("zetone")) {
            formatted << QStringLiteral("ZETONE");
        } else if (!part.isEmpty()) {
            QString cap = part;
            cap[0] = cap[0].toUpper();
            formatted << cap;
        }
    }
    return QStringLiteral("Zethropol ") + formatted.join(QLatin1Char(' '));
}

QString HubCatalog::defaultDescription(const QString &pkgName, PackageCategory category) {
    static const QHash<QString, QString> kDescriptions = {
        {QStringLiteral("zethropol-control-center"), QStringLiteral("Sistem ayarları, güncelleme, donanım ve kurtarma merkezi.")},
        {QStringLiteral("zethropol-system-monitor"), QStringLiteral("Canlı CPU, bellek, GPU ve donanım topolojisi izleyicisi.")},
        {QStringLiteral("zethropol-tv"), QStringLiteral("Canlı TV ve radyo yayınları, EPG rehberi ve kanal yönetimi.")},
        {QStringLiteral("zethropol-weather"), QStringLiteral("Anlık hava durumu ve saatlik/günlük tahmin Plasma widget'ı.")},
        {QStringLiteral("zethropol-todo"), QStringLiteral("Görev ve yapılacaklar listesi yöneticisi.")},
        {QStringLiteral("zethropol-air-radar"), QStringLiteral("Canlı hava trafiği ve uçuş radarı.")},
        {QStringLiteral("zethropol-netwatch"), QStringLiteral("Canlı ağ trafiği, uygulama bağlantıları ve ağ güvenliği izleyici.")},
        {QStringLiteral("zethropol-doclens"), QStringLiteral("Çevrimdışı belge/OCR tanıma, alan ve tablo çıkarımı, aranabilir PDF dönüştürücü.")},
        {QStringLiteral("zethropol-mediaforge"), QStringLiteral("Evrensel çevrimdışı video, ses ve görsel dönüştürme ve düzenleme merkezi.")},
        {QStringLiteral("zethropol-device-doctor"), QStringLiteral("Donanım tanılama, sürücü kontrolü, disk sağlığı ve bakım merkezi.")},
        {QStringLiteral("zethropol-recipe-book"), QStringLiteral("Çevrimdışı tarif defteri, otomatik porsiyon ölçekleme ve alışveriş listesi.")},
        {QStringLiteral("zethropol-garden"), QStringLiteral("Bitki bakımı, sulama takibi, gelişim günlüğü ve özellik/fotoğraf ile tür tanıma.")},
        {QStringLiteral("zethropol-pet-care"), QStringLiteral("Evcil hayvan bakım, aşı takvimi, ırk tanıma ve zoonoz/belirti ön değerlendirme.")},
        {QStringLiteral("zethropol-compatibility"), QStringLiteral("Wine/Proton uyumluluk ve Windows uygulama yöneticisi.")},
        {QStringLiteral("zethropol-phone-bridge"), QStringLiteral("Android telefon bildirim ve cihaz köprüsü.")},
        {QStringLiteral("zethropol-ancha"), QStringLiteral("Modüler yapay zekâ orkestrasyon konsolu.")},
        {QStringLiteral("zethropol-zepica"), QStringLiteral("Yerel görsel üretim ve düzenleme stüdyosu.")},
        {QStringLiteral("zethropol-zetone"), QStringLiteral("Ses ve müzik üretim/işleme aracı.")},
        {QStringLiteral("zethropol-zci-chat"), QStringLiteral("ZCI yerel sohbet ve asistan arayüzü.")},
        {QStringLiteral("zethropol-hub"), QStringLiteral("Zethropol uygulama, widget ve tema kurulum merkezi.")},
        {QStringLiteral("zethropol-theme"), QStringLiteral("Orbit Chrome – Neon Navy sistem ve Plasma teması.")},
        {QStringLiteral("zethropol-theme-amber"), QStringLiteral("Amber Night sıcak kehribar sistem ve Plasma teması.")},
        {QStringLiteral("zethropol-theme-slate-mist"), QStringLiteral("Slate Mist & Soft Teal orta-ton dengeli sistem ve Plasma teması.")},
        {QStringLiteral("zethropol-ferment-lab"), QStringLiteral("Çevrimdışı fermente gıda, ekşi maya ve turşu takip stüdyosu.")},
        {QStringLiteral("zethropol-fit-lab"), QStringLiteral("Hareketli egzersiz kütüphanesi, vücut analizi ve kişisel antrenman stüdyosu.")},
        {QStringLiteral("zethropol-craft-book"), QStringLiteral("El işi, ahşap ve DIY proje defteri ve malzeme planlayıcı.")},
        {QStringLiteral("zethropol-coffee-lab"), QStringLiteral("Kahve demleme oranları, reçeteler ve tatım günlüğü.")},
        {QStringLiteral("zethropol-context-lens"), QStringLiteral("Bağlam odaklı dosya ve bilgi inceleme aracı.")},
        {QStringLiteral("zethropol-device-center"), QStringLiteral("Bağlı donanım, sürücü ve cihaz yönetimi merkezi.")},
        {QStringLiteral("zethropol-clock-widget"), QStringLiteral("Masaüstü dijital/analog saat Plasma widget'ı.")},
        {QStringLiteral("zethropol-market-widget"), QStringLiteral("Canlı piyasa değerleri masaüstü widget'ı.")},
        {QStringLiteral("zethropol-notes-widget"), QStringLiteral("Hızlı yapışkan notlar Plasma widget'ı.")},
        {QStringLiteral("zethropol-birthday"), QStringLiteral("Doğum günü ve özel gün hatırlatıcı Plasma widget'ı.")},
        {QStringLiteral("zethropol-earthquake-widget"), QStringLiteral("Canlı deprem verileri Plasma widget'ı.")},
        {QStringLiteral("zethropol-daily-info"), QStringLiteral("Günlük özet, tarih ve hava durumu Plasma widget'ı.")},
        {QStringLiteral("zethropol-quick-access-widget"), QStringLiteral("Sık kullanılan dizin ve araçlara hızlı erişim.")},
        {QStringLiteral("zethropol-quick-launch-widget"), QStringLiteral("Tek tıkla uygulama başlatma Plasma widget'ı.")},
        {QStringLiteral("zethropol-widget-scaling"), QStringLiteral("Plasma widget ölçekleme ve düzen yardımcısı.")},
        {QStringLiteral("zethropol-window-glow"), QStringLiteral("Zethropol Window Effect — aktif pencere yumuşak kenar efekti.")},
    };
    if (kDescriptions.contains(pkgName)) {
        return kDescriptions.value(pkgName);
    }
    switch (category) {
    case PackageCategory::Application: return QStringLiteral("Zethropol OS masaüstü uygulaması.");
    case PackageCategory::Widget:      return QStringLiteral("Zethropol OS Plasma masaüstü widget'ı.");
    case PackageCategory::Theme:       return QStringLiteral("Zethropol OS görsel tema paketi.");
    case PackageCategory::System:      return QStringLiteral("Zethropol OS çekirdek sistem servisi.");
    }
    return {};
}

bool HubCatalog::parsePackageFilename(const QString &fileName,
                                      QString *outName,
                                      QString *outVersion,
                                      QString *outArch) {
    static const QRegularExpression kRegex(
        QStringLiteral("^(.+)-([^-]+-[^-]+)-(x86_64|any)\\.pkg\\.tar\\.(zst|xz|gz)$"));
    const QRegularExpressionMatch match = kRegex.match(fileName);
    if (!match.hasMatch()) {
        return false;
    }
    if (outName) *outName = match.captured(1);
    if (outVersion) *outVersion = match.captured(2);
    if (outArch) *outArch = match.captured(3);
    return true;
}

int HubCatalog::compareVersions(const QString &a, const QString &b) {
    if (a == b) return 0;
    const QStringList aParts = a.split(QRegularExpression(QStringLiteral("[.\\-_]")), Qt::SkipEmptyParts);
    const QStringList bParts = b.split(QRegularExpression(QStringLiteral("[.\\-_]")), Qt::SkipEmptyParts);
    const int n = std::max(aParts.size(), bParts.size());
    for (int i = 0; i < n; ++i) {
        const QString sa = i < aParts.size() ? aParts[i] : QStringLiteral("0");
        const QString sb = i < bParts.size() ? bParts[i] : QStringLiteral("0");
        const int cmp = compareSegment(sa, sb);
        if (cmp != 0) return cmp;
    }
    return 0;
}

QString HubCatalog::resolveRepoDirectory(const QString &overrideDir) {
    if (!overrideDir.isEmpty() && QDir(overrideDir).exists()) {
        return QDir(overrideDir).absolutePath();
    }
    const QString envDir = qEnvironmentVariable("ZETHROPOL_REPO_DIR");
    if (!envDir.isEmpty() && QDir(envDir).exists()) {
        return QDir(envDir).absolutePath();
    }
    const QStringList candidates = {
        QStringLiteral("/opt/zethropol-repo"),
        QDir::homePath() + QStringLiteral("/Zethropol-OS/packages/repo/x86_64"),
        QStringLiteral("/var/cache/zethropol-repo"),
    };
    for (const QString &cand : candidates) {
        if (QDir(cand).exists()) {
            return QDir(cand).absolutePath();
        }
    }
    return candidates.first();
}

QHash<QString, QString> HubCatalog::queryInstalledPackages() {
    QHash<QString, QString> map;
    QProcess proc;
    proc.start(QStringLiteral("pacman"), {QStringLiteral("-Q")});
    if (!proc.waitForFinished(5000) || proc.exitCode() != 0) {
        return map;
    }
    const QString output = QString::fromUtf8(proc.readAllStandardOutput());
    const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const int sp = line.indexOf(QLatin1Char(' '));
        if (sp > 0) {
            const QString name = line.left(sp).trimmed();
            const QString ver = line.mid(sp + 1).trimmed();
            if (name.startsWith(QStringLiteral("zethropol-"))) {
                map.insert(name, ver);
            }
        }
    }
    return map;
}

QHash<QString, QString> HubCatalog::querySyncRepoPackages(const QString &repoName) {
    QHash<QString, QString> map;

    // 1. Read all packages currently indexed in [zethropol-local] (works offline/fast)
    {
        QProcess proc;
        proc.start(QStringLiteral("pacman"), {QStringLiteral("-Sl"), repoName});
        if (proc.waitForFinished(5000) && proc.exitCode() == 0) {
            const QString output = QString::fromUtf8(proc.readAllStandardOutput());
            const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &line : lines) {
                // Format: "<repo> <pkgname> <version> [installed]"
                const QStringList parts = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                if (parts.size() >= 3 && parts[1].startsWith(QStringLiteral("zethropol-"))) {
                    map.insert(parts[1], parts[2]);
                }
            }
        }
    }

    // 2. Rootless live sync check via checkupdates (discovers brand-new LAN/HTTPS updates before sudo pacman -Sy)
    {
        QProcess proc;
        proc.start(QStringLiteral("checkupdates"), {QStringLiteral("--nocolor")});
        if (proc.waitForFinished(12000) && proc.exitCode() == 0) {
            const QString output = QString::fromUtf8(proc.readAllStandardOutput());
            const QStringList lines = output.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &line : lines) {
                // Format: "<pkgname> <oldver> -> <newver>"
                const QStringList parts = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
                if (parts.size() >= 4 && parts[0].startsWith(QStringLiteral("zethropol-"))
                    && parts[2] == QStringLiteral("->")) {
                    const QString &name = parts[0];
                    const QString &newVer = parts[3];
                    if (!map.contains(name) || compareVersions(newVer, map.value(name)) > 0) {
                        map.insert(name, newVer);
                    }
                }
            }
        }
    }

    return map;
}

QList<HubPackage> HubCatalog::loadPackages(const QString &repoDir,
                                           const QHash<QString, QString> &installedMap,
                                           const QHash<QString, QString> &syncRepoMap) {
    QHash<QString, HubPackage> byName;

    QDir dir(repoDir);
    if (dir.exists()) {
        const QFileInfoList entries = dir.entryInfoList(
            {QStringLiteral("zethropol-*.pkg.tar.*")},
            QDir::Files | QDir::Readable,
            QDir::Name);
        for (const QFileInfo &fi : entries) {
            QString name, ver, arch;
            if (!parsePackageFilename(fi.fileName(), &name, &ver, &arch)) {
                continue;
            }
            if (byName.contains(name) && compareVersions(ver, byName[name].repoVersion) <= 0) {
                continue;
            }
            HubPackage pkg;
            pkg.name = name;
            pkg.category = classifyPackage(name);
            pkg.displayName = formatDisplayName(name);
            pkg.description = defaultDescription(name, pkg.category);
            pkg.repoVersion = ver;
            pkg.arch = arch;
            pkg.packageFilePath = fi.absoluteFilePath();
            pkg.fromSyncRepo = false;
            byName.insert(name, pkg);
        }
    }

    // Merge live [zethropol-local] sync repository packages (LAN HTTP / remote HTTPS)
    for (auto it = syncRepoMap.cbegin(); it != syncRepoMap.cend(); ++it) {
        const QString &name = it.key();
        const QString &syncVer = it.value();
        if (!name.startsWith(QStringLiteral("zethropol-")) || syncVer.isEmpty()) {
            continue;
        }
        if (byName.contains(name)) {
            if (compareVersions(syncVer, byName[name].repoVersion) >= 0) {
                byName[name].repoVersion = syncVer;
                byName[name].fromSyncRepo = true;
                byName[name].packageFilePath.clear();
            }
        } else {
            HubPackage pkg;
            pkg.name = name;
            pkg.category = classifyPackage(name);
            pkg.displayName = formatDisplayName(name);
            pkg.description = defaultDescription(name, pkg.category);
            pkg.repoVersion = syncVer;
            pkg.arch = QStringLiteral("x86_64");
            pkg.fromSyncRepo = true;
            byName.insert(name, pkg);
        }
    }

    // Also include installed zethropol-* packages not present in repoDir
    for (auto it = installedMap.cbegin(); it != installedMap.cend(); ++it) {
        const QString &name = it.key();
        if (!byName.contains(name)) {
            HubPackage pkg;
            pkg.name = name;
            pkg.category = classifyPackage(name);
            pkg.displayName = formatDisplayName(name);
            pkg.description = defaultDescription(name, pkg.category);
            pkg.installedVersion = it.value();
            pkg.state = InstallState::UpToDate;
            byName.insert(name, pkg);
        }
    }

    QList<HubPackage> result;
    result.reserve(byName.size());
    for (auto it = byName.begin(); it != byName.end(); ++it) {
        HubPackage &pkg = it.value();
        if (installedMap.contains(pkg.name)) {
            pkg.installedVersion = installedMap.value(pkg.name);
            if (!pkg.repoVersion.isEmpty() && compareVersions(pkg.repoVersion, pkg.installedVersion) > 0) {
                pkg.state = InstallState::UpdateAvailable;
            } else {
                pkg.state = InstallState::UpToDate;
            }
        } else {
            pkg.state = InstallState::NotInstalled;
        }
        result.append(pkg);
    }

    std::sort(result.begin(), result.end(), [](const HubPackage &a, const HubPackage &b) {
        if (a.state != b.state) {
            // Updates first, then NotInstalled, then UpToDate
            auto rank = [](InstallState s) {
                if (s == InstallState::UpdateAvailable) return 0;
                if (s == InstallState::NotInstalled) return 1;
                return 2;
            };
            return rank(a.state) < rank(b.state);
        }
        return a.displayName.compare(b.displayName, Qt::CaseInsensitive) < 0;
    });

    return result;
}

} // namespace zethropol::hub

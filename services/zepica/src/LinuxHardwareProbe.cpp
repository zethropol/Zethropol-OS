#include "LinuxHardwareProbe.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLibrary>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextStream>
#include <QThread>

namespace zethropol::zepica {

QString capabilityStateToString(CapabilityState s)
{
    switch (s) {
    case CapabilityState::Available: return QStringLiteral("available");
    case CapabilityState::Unavailable: return QStringLiteral("unavailable");
    case CapabilityState::Unsupported: return QStringLiteral("unsupported");
    case CapabilityState::Unknown: return QStringLiteral("unknown");
    }
    return QStringLiteral("unknown");
}

namespace {

QString vendorNameFromPciId(const QString &hexId)
{
    const QString v = hexId.trimmed().toLower();
    if (v == QStringLiteral("0x1002")) return QStringLiteral("AMD");
    if (v == QStringLiteral("0x10de")) return QStringLiteral("NVIDIA");
    if (v == QStringLiteral("0x8086")) return QStringLiteral("Intel");
    return QStringLiteral("Unknown");
}

QString readTrimmedText(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(f.readAll()).trimmed();
}

void appendLdConfDirs(const QString &confPath, QStringList &outDirs)
{
    QFile f(confPath);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))
            || line.startsWith(QStringLiteral("include "), Qt::CaseInsensitive)) {
            continue;
        }
        if (line.startsWith(QLatin1Char('/')) && !outDirs.contains(line)) {
            outDirs.append(line);
        }
    }
}

QStringList discoverDynamicLoaderSearchPaths()
{
    QStringList dirs;
    const QString ldEnv = qEnvironmentVariable("LD_LIBRARY_PATH");
    if (!ldEnv.isEmpty()) {
        for (const QString &p : ldEnv.split(QLatin1Char(':'), Qt::SkipEmptyParts)) {
            const QString trimmed = p.trimmed();
            if (!trimmed.isEmpty() && !dirs.contains(trimmed)) {
                dirs.append(trimmed);
            }
        }
    }

    appendLdConfDirs(QStringLiteral("/etc/ld.so.conf"), dirs);
    const QDir confDir(QStringLiteral("/etc/ld.so.conf.d"));
    if (confDir.exists() && confDir.isReadable()) {
        const QStringList confFiles = confDir.entryList({QStringLiteral("*.conf")}, QDir::Files);
        for (const QString &cf : confFiles) {
            appendLdConfDirs(confDir.filePath(cf), dirs);
        }
    }

    const QStringList defaults = {
        QStringLiteral("/usr/lib"),
        QStringLiteral("/usr/lib64"),
        QStringLiteral("/lib"),
        QStringLiteral("/lib64"),
        QStringLiteral("/usr/lib/x86_64-linux-gnu"),
        QStringLiteral("/usr/lib/aarch64-linux-gnu"),
        QStringLiteral("/lib/x86_64-linux-gnu")
    };
    for (const QString &d : defaults) {
        if (QFileInfo::exists(d) && !dirs.contains(d)) {
            dirs.append(d);
        }
    }
    return dirs;
}

CapabilityState probeSharedLibrary(const QString &soname, const QString &helperExecutable)
{
    LibraryProbeStats stats;
    {
        QLibrary lib(soname);
        stats.dynamicLoaderChecked = true;
        if (lib.load()) {
            stats.libraryFound = true;
            lib.unload();
        }
    }

    const QStringList searchDirs = discoverDynamicLoaderSearchPaths();
    for (const QString &dir : searchDirs) {
        const QFileInfo dirInfo(dir);
        if (!dirInfo.exists() || !dirInfo.isDir()) {
            continue;
        }
        stats.discoveredSearchPaths += 1;
        if (!dirInfo.isReadable()) {
            stats.unreadableSearchPaths += 1;
            continue;
        }
        stats.verifiedSearchPaths += 1;
        if (!stats.libraryFound && QFileInfo::exists(dir + QLatin1Char('/') + soname)) {
            stats.libraryFound = true;
        }
    }

    stats.helperToolFound = !helperExecutable.isEmpty()
        && !QStandardPaths::findExecutable(helperExecutable).isEmpty();
    return LinuxHardwareProbe::classifyLibraryPresence(stats);
}

} // namespace

CapabilityState LinuxHardwareProbe::classifyLibraryPresence(const LibraryProbeStats &stats)
{
    if (stats.libraryFound) {
        return CapabilityState::Available;
    }
    if (stats.helperToolFound) {
        // Helper CLI exists without loadable runtime library; do not falsely claim Unavailable
        return CapabilityState::Unknown;
    }
    const bool reliableNegativeCheck = stats.dynamicLoaderChecked
        && stats.discoveredSearchPaths > 0
        && stats.verifiedSearchPaths == stats.discoveredSearchPaths
        && stats.unreadableSearchPaths == 0;
    if (reliableNegativeCheck) {
        return CapabilityState::Unavailable;
    }
    return CapabilityState::Unknown;
}

MemoryInfo LinuxHardwareProbe::parseMeminfo(const QString &contents)
{
    MemoryInfo memory;
    const QStringList lines = contents.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const int colon = line.indexOf(QLatin1Char(':'));
        if (colon <= 0) continue;
        const QString key = line.left(colon).trimmed();
        const QStringList fields = line.mid(colon + 1).trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (fields.size() < 2 || fields.at(1).compare(QStringLiteral("kB"), Qt::CaseInsensitive) != 0) {
            continue;
        }
        bool ok = false;
        const qint64 kb = fields.at(0).toLongLong(&ok);
        if (!ok || kb < 0) continue;
        const qint64 mb = kb / 1024;
        if (key == QStringLiteral("MemTotal") && kb > 0) {
            memory.totalRamMb = mb;
        } else if (key == QStringLiteral("MemAvailable") && kb > 0) {
            memory.availableRamMb = mb;
        }
    }
    return memory;
}

HardwareProfile LinuxHardwareProbe::detect() const
{
    HardwareProfile profile;

    // CPU
    profile.cpu.architecture = QSysInfo::currentCpuArchitecture();
    const int threads = QThread::idealThreadCount();
    profile.cpu.logicalCores = (threads > 0) ? threads : -1;

    QFile cpuInfo(QStringLiteral("/proc/cpuinfo"));
    if (cpuInfo.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&cpuInfo);
        while (!in.atEnd()) {
            const QString line = in.readLine();
            if (line.startsWith(QStringLiteral("flags")) || line.startsWith(QStringLiteral("Features"))) {
                const int colon = line.indexOf(QLatin1Char(':'));
                if (colon > 0) {
                    const QStringList flags = line.mid(colon + 1).split(QLatin1Char(' '), Qt::SkipEmptyParts);
                    for (const QString &wanted : {QStringLiteral("avx"), QStringLiteral("avx2"),
                                                  QStringLiteral("avx512f"), QStringLiteral("fma"),
                                                  QStringLiteral("neon")}) {
                        if (flags.contains(wanted) && !profile.cpu.simdFeatures.contains(wanted)) {
                            profile.cpu.simdFeatures.append(wanted);
                        }
                    }
                }
                break;
            }
        }
    }

    // Memory (/proc/meminfo)
    QFile memInfo(QStringLiteral("/proc/meminfo"));
    if (memInfo.open(QIODevice::ReadOnly | QIODevice::Text)) {
        profile.memory = parseMeminfo(QString::fromUtf8(memInfo.readAll()));
    }

    // GPUs (/sys/class/drm/card*) — never guess missing values
    const QDir drmDir(QStringLiteral("/sys/class/drm"));
    if (drmDir.exists()) {
        const QStringList cards = drmDir.entryList({QStringLiteral("card[0-9]*")}, QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &card : cards) {
            if (card.contains(QLatin1Char('-'))) continue; // skip connector entries like card0-HDMI-A-1
            const QString devPath = drmDir.filePath(card + QStringLiteral("/device"));
            if (!QFileInfo::exists(devPath)) continue;

            SystemGpuInfo gpu;
            gpu.vendor = vendorNameFromPciId(readTrimmedText(devPath + QStringLiteral("/vendor")));
            const QString devId = readTrimmedText(devPath + QStringLiteral("/device"));
            if (!devId.isEmpty()) {
                gpu.model = devId;
            }
            const QString canonicalDev = QFileInfo(devPath).canonicalFilePath();
            const QString bdf = QFileInfo(canonicalDev).fileName();
            if (bdf.contains(QLatin1Char(':'))) {
                gpu.pciBdf = bdf;
            }
            const QString drvLink = QFileInfo(devPath + QStringLiteral("/driver")).canonicalFilePath();
            if (!drvLink.isEmpty()) {
                gpu.driver = QFileInfo(drvLink).fileName();
            }

            // AMD sysfs exposes mem_info_vram_total / mem_info_vram_used; leave -1 if absent
            const QString vramTotalStr = readTrimmedText(devPath + QStringLiteral("/mem_info_vram_total"));
            bool totOk = false;
            const qint64 totBytes = vramTotalStr.toLongLong(&totOk);
            if (totOk && totBytes > 0) {
                gpu.totalVramMb = totBytes / (1024 * 1024);
                const QString vramUsedStr = readTrimmedText(devPath + QStringLiteral("/mem_info_vram_used"));
                bool usedOk = false;
                const qint64 usedBytes = vramUsedStr.toLongLong(&usedOk);
                if (usedOk && usedBytes >= 0 && usedBytes <= totBytes) {
                    gpu.availableVramMb = (totBytes - usedBytes) / (1024 * 1024);
                }
            }
            profile.gpus.push_back(gpu);
        }
    }

    // Compute API presence indicators (actual runnability is verified separately by each IZepicaBackend::probe())
    profile.computeApis.cpu = CapabilityState::Available;
    profile.computeApis.vulkan = probeSharedLibrary(
        QStringLiteral("libvulkan.so.1"), QStringLiteral("vulkaninfo"));
    profile.computeApis.openCl = probeSharedLibrary(
        QStringLiteral("libOpenCL.so.1"), QStringLiteral("clinfo"));
    profile.computeApis.cuda = !QStandardPaths::findExecutable(QStringLiteral("nvidia-smi")).isEmpty()
        ? CapabilityState::Available : CapabilityState::Unknown;
    profile.computeApis.rocmHip = !QStandardPaths::findExecutable(QStringLiteral("rocminfo")).isEmpty()
        ? CapabilityState::Available : CapabilityState::Unknown;
    profile.computeApis.oneApiSycl = !QStandardPaths::findExecutable(QStringLiteral("sycl-ls")).isEmpty()
        ? CapabilityState::Available : CapabilityState::Unknown;

    return profile;
}

} // namespace zethropol::zepica

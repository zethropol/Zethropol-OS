#include "MonitoringBridge.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace zethropol::monitoring {

namespace {

QString readTrimmedFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(f.readAll()).trimmed();
}

QString formatPcieLink(const QString &deviceDir)
{
    const QString speed = readTrimmedFile(deviceDir + QStringLiteral("/current_link_speed"));
    const QString width = readTrimmedFile(deviceDir + QStringLiteral("/current_link_width"));
    if (speed.isEmpty() || width.isEmpty()) {
        return {};
    }

    QString gen = QStringLiteral("PCIe");
    if (speed.startsWith(QStringLiteral("2.5"))) {
        gen = QStringLiteral("PCIe 1.0");
    } else if (speed.startsWith(QStringLiteral("5.0")) || speed.startsWith(QStringLiteral("5 "))) {
        gen = QStringLiteral("PCIe 2.0");
    } else if (speed.startsWith(QStringLiteral("8.0")) || speed.startsWith(QStringLiteral("8 "))) {
        gen = QStringLiteral("PCIe 3.0");
    } else if (speed.startsWith(QStringLiteral("16.0")) || speed.startsWith(QStringLiteral("16 "))) {
        gen = QStringLiteral("PCIe 4.0");
    } else if (speed.startsWith(QStringLiteral("32.0")) || speed.startsWith(QStringLiteral("32 "))) {
        gen = QStringLiteral("PCIe 5.0");
    }
    return QStringLiteral("%1 x%2").arg(gen, width);
}

int countPcieHops(const QString &deviceDir)
{
    const QString canonical = QFileInfo(deviceDir).canonicalFilePath();
    if (canonical.isEmpty()) {
        return 0;
    }
    static const QRegularExpression bdfRe(QStringLiteral("/[0-9a-fA-F]{4}:[0-9a-fA-F]{2}:[0-9a-fA-F]{2}\\.[0-7]"));
    int count = 0;
    auto it = bdfRe.globalMatch(canonical);
    while (it.hasNext()) {
        it.next();
        ++count;
    }
    return count;
}

QVariantMap probeHardwareTopology()
{
    QVariantMap topo;
    topo.insert(QStringLiteral("ramLink"), QStringLiteral("IMC"));

    // CPU model from /proc/cpuinfo (read once at startup)
    const QString cpuinfo = readTrimmedFile(QStringLiteral("/proc/cpuinfo"));
    for (const QString &line : cpuinfo.split(QLatin1Char('\n'))) {
        if (line.startsWith(QStringLiteral("model name"))) {
            const int colon = line.indexOf(QLatin1Char(':'));
            if (colon >= 0) {
                const QString model = line.mid(colon + 1).trimmed();
                if (!model.isEmpty()) {
                    topo.insert(QStringLiteral("cpuModel"), model);
                }
            }
            break;
        }
    }

    // Primary GPU via /sys/class/drm/card*/device
    QDir drmDir(QStringLiteral("/sys/class/drm"));
    const QStringList drmEntries = drmDir.entryList(QStringList{QStringLiteral("card*")}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &entry : drmEntries) {
        if (entry.contains(QLatin1Char('-'))) {
            continue;
        }
        const QString devPath = drmDir.filePath(entry + QStringLiteral("/device"));
        if (!QFileInfo::exists(devPath)) {
            continue;
        }
        const QString link = formatPcieLink(devPath);
        if (!link.isEmpty()) {
            topo.insert(QStringLiteral("gpuLink"), link);
        }
        const QString driverPath = QFileInfo(devPath + QStringLiteral("/driver")).canonicalFilePath();
        if (!driverPath.isEmpty()) {
            topo.insert(QStringLiteral("gpuDriver"), QFileInfo(driverPath).fileName());
        }
        const int hops = countPcieHops(devPath);
        topo.insert(QStringLiteral("gpuDirectToCpu"), hops > 0 && hops <= 2);
        topo.insert(QStringLiteral("gpuPresent"), true);
        break;
    }

    // Primary NVMe via /sys/class/nvme/nvme*/device
    QDir nvmeDir(QStringLiteral("/sys/class/nvme"));
    const QStringList nvmeEntries = nvmeDir.entryList(QStringList{QStringLiteral("nvme*")}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &entry : nvmeEntries) {
        const QString devPath = nvmeDir.filePath(entry + QStringLiteral("/device"));
        if (!QFileInfo::exists(devPath)) {
            continue;
        }
        const QString link = formatPcieLink(devPath);
        if (!link.isEmpty()) {
            topo.insert(QStringLiteral("nvmeLink"), link);
        }
        const QString model = readTrimmedFile(nvmeDir.filePath(entry + QStringLiteral("/model")));
        if (!model.isEmpty()) {
            topo.insert(QStringLiteral("nvmeModel"), model);
        }
        const int hops = countPcieHops(devPath);
        topo.insert(QStringLiteral("nvmeDirectToCpu"), hops > 0 && hops <= 2);
        topo.insert(QStringLiteral("nvmePresent"), true);
        break;
    }

    // Active physical NIC via /sys/class/net/*
    QDir netDir(QStringLiteral("/sys/class/net"));
    const QStringList netEntries = netDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    QString selectedIface;
    QString selectedDevPath;
    for (const QString &iface : netEntries) {
        if (iface == QStringLiteral("lo")) {
            continue;
        }
        const QString devPath = netDir.filePath(iface + QStringLiteral("/device"));
        if (!QFileInfo::exists(devPath)) {
            continue;
        }
        const QString oper = readTrimmedFile(netDir.filePath(iface + QStringLiteral("/operstate")));
        if (oper == QStringLiteral("up")) {
            selectedIface = iface;
            selectedDevPath = devPath;
            break;
        }
        if (selectedIface.isEmpty()) {
            selectedIface = iface;
            selectedDevPath = devPath;
        }
    }
    if (!selectedIface.isEmpty()) {
        topo.insert(QStringLiteral("netInterface"), selectedIface);
        const QString speedStr = readTrimmedFile(netDir.filePath(selectedIface + QStringLiteral("/speed")));
        bool ok = false;
        const int speedMbps = speedStr.toInt(&ok);
        if (ok && speedMbps > 0) {
            if (speedMbps >= 1000 && speedMbps % 1000 == 0) {
                topo.insert(QStringLiteral("netLink"), QStringLiteral("%1 GbE").arg(speedMbps / 1000));
            } else {
                topo.insert(QStringLiteral("netLink"), QStringLiteral("%1 Mbps").arg(speedMbps));
            }
        }
        const QString pcieLink = formatPcieLink(selectedDevPath);
        if (!pcieLink.isEmpty()) {
            topo.insert(QStringLiteral("netPcieLink"), pcieLink);
        }
        const int hops = countPcieHops(selectedDevPath);
        topo.insert(QStringLiteral("netViaChipset"), hops > 2);
    }

    return topo;
}

} // namespace

MonitoringBridge::MonitoringBridge(QObject *parent)
    : QObject(parent)
{
    attachClient(MonitoringSharedClient::acquireShared());
}

MonitoringBridge::MonitoringBridge(std::shared_ptr<MonitoringSharedClient> sharedClient,
                                   QObject *parent)
    : QObject(parent)
{
    attachClient(std::move(sharedClient));
}

MonitoringBridge::~MonitoringBridge()
{
    if (m_client) {
        disconnect(m_client.get(), nullptr, this, nullptr);
        m_client.reset();
    }
}

void MonitoringBridge::attachClient(std::shared_ptr<MonitoringSharedClient> client)
{
    m_client = std::move(client);
    if (!m_client) {
        return;
    }

    connect(m_client.get(), &MonitoringSharedClient::metricsUpdated,
            this, &MonitoringBridge::metricsChanged);
    connect(m_client.get(), &MonitoringSharedClient::stateUpdated,
            this, &MonitoringBridge::stateChanged);
}

bool MonitoringBridge::connected() const
{
    return m_client && m_client->snapshot().connected;
}

bool MonitoringBridge::stateAvailable() const
{
    return m_client && m_client->snapshot().stateAvailable;
}

QString MonitoringBridge::readiness() const
{
    return m_client ? m_client->snapshot().readiness : QStringLiteral("dependency-failed");
}

QString MonitoringBridge::errorCode() const
{
    return m_client ? m_client->snapshot().errorCode : QStringLiteral("not-available");
}

QString MonitoringBridge::errorMessage() const
{
    return m_client ? m_client->snapshot().errorMessage : QStringLiteral("Bridge not initialized.");
}

QVariantMap MonitoringBridge::metrics() const
{
    return m_client ? m_client->snapshot().metrics : QVariantMap{};
}

QVariantMap MonitoringBridge::topology() const
{
    static const QVariantMap cached = probeHardwareTopology();
    return cached;
}

QDateTime MonitoringBridge::lastUpdate() const
{
    return m_client ? m_client->snapshot().lastUpdate : QDateTime{};
}

qint64 MonitoringBridge::lastUpdateMs() const
{
    if (!m_client || !m_client->snapshot().lastUpdate.isValid()) {
        return 0;
    }
    return m_client->snapshot().lastUpdate.toMSecsSinceEpoch();
}

bool MonitoringBridge::hasMetric(const QString &key) const
{
    return m_client && m_client->snapshot().metrics.contains(key);
}

QVariant MonitoringBridge::metricValue(const QString &key) const
{
    if (!m_client) {
        return {};
    }
    const auto &map = m_client->snapshot().metrics;
    auto it = map.constFind(key);
    if (it == map.cend()) {
        return {};
    }
    return it.value();
}

} // namespace zethropol::monitoring

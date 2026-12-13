#include "NetworkInspector.h"

#include <QAbstractSocket>
#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QNetworkInterface>

namespace zethropol::speedtest {

NetworkInspector::NetworkInspector(QObject *parent)
    : QObject(parent)
{
    m_current = probeSystem();
    connect(&m_timer, &QTimer::timeout, this, &NetworkInspector::refresh);
}

bool NetworkInspector::isVpnInterfaceName(const QString &name)
{
    const QString n = name.toLower();
    return n.startsWith(QLatin1String("tun"))
        || n.startsWith(QLatin1String("tap"))
        || n.startsWith(QLatin1String("wg"))
        || n.startsWith(QLatin1String("tailscale"))
        || n.startsWith(QLatin1String("ppp"))
        || n.startsWith(QLatin1String("zt"))
        || n.startsWith(QLatin1String("nordlynx"))
        || n.startsWith(QLatin1String("mullvad"));
}

QString NetworkInspector::classifyInterfaceType(const QString &name, int qtInterfaceType)
{
    if (isVpnInterfaceName(name)) {
        return QStringLiteral("VPN");
    }
    if (qtInterfaceType == static_cast<int>(QNetworkInterface::Wifi)
        || QDir(QStringLiteral("/sys/class/net/") + name + QStringLiteral("/wireless")).exists()) {
        return QStringLiteral("Wi-Fi");
    }
    if (qtInterfaceType == static_cast<int>(QNetworkInterface::Ethernet)) {
        return QStringLiteral("Ethernet");
    }
    return QStringLiteral("Bilinmiyor");
}

NetworkSnapshot NetworkInspector::probeSystem() const
{
    NetworkSnapshot snap;
    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();

    QString primaryName;
    QString primaryType;
    QString primaryV4;
    QString primaryV6;
    int primaryPriority = -1;

    for (const QNetworkInterface &iface : ifaces) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || (flags & QNetworkInterface::IsLoopBack)) {
            continue;
        }
        const QString name = iface.name();
        if (name.startsWith(QLatin1String("docker"))
            || name.startsWith(QLatin1String("br-"))
            || name.startsWith(QLatin1String("veth"))
            || name.startsWith(QLatin1String("virbr"))) {
            continue;
        }

        QString v4;
        QString v6;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            const QHostAddress ip = entry.ip();
            if (ip.isNull() || ip.isLoopback() || ip.isLinkLocal()) {
                continue;
            }
            if (ip.protocol() == QAbstractSocket::IPv4Protocol && v4.isEmpty()) {
                v4 = ip.toString();
            } else if (ip.protocol() == QAbstractSocket::IPv6Protocol && v6.isEmpty()) {
                v6 = ip.toString();
            }
        }
        if (v4.isEmpty() && v6.isEmpty()) {
            continue;
        }

        ++snap.activeInterfaceCount;
        const QString type = classifyInterfaceType(name, static_cast<int>(iface.type()));
        if (type == QLatin1String("VPN")) {
            snap.vpnDetected = true;
            snap.vpnInterface = name;
        }

        // Prefer physical Ethernet (3) > Wi-Fi (2) > VPN (1) > Other (0) as primary display
        int prio = 0;
        if (type == QLatin1String("Ethernet")) prio = 3;
        else if (type == QLatin1String("Wi-Fi")) prio = 2;
        else if (type == QLatin1String("VPN")) prio = 1;

        if (prio > primaryPriority) {
            primaryPriority = prio;
            primaryName = name;
            primaryType = type;
            primaryV4 = v4;
            primaryV6 = v6;
        }
    }

    snap.online = (snap.activeInterfaceCount > 0);
    snap.interfaceName = primaryName;
    snap.connectionType = primaryType.isEmpty() ? QStringLiteral("Çevrimdışı") : primaryType;
    snap.ipv4Address = primaryV4;
    snap.ipv6Address = primaryV6;
    snap.hasIpv4 = !primaryV4.isEmpty();
    snap.hasIpv6 = !primaryV6.isEmpty();
    return snap;
}

void NetworkInspector::refresh()
{
    if (m_hasTestOverride) {
        return;
    }
    const NetworkSnapshot next = probeSystem();
    if (next != m_current) {
        const NetworkSnapshot prev = m_current;
        m_current = next;
        emit snapshotChanged(prev, m_current);
    }
}

void NetworkInspector::startMonitoring(int intervalMs)
{
    m_timer.start(std::max(250, intervalMs));
}

void NetworkInspector::stopMonitoring()
{
    m_timer.stop();
}

void NetworkInspector::injectSnapshotForTest(const NetworkSnapshot &snap)
{
    m_hasTestOverride = true;
    if (snap != m_current) {
        const NetworkSnapshot prev = m_current;
        m_current = snap;
        emit snapshotChanged(prev, m_current);
    }
}

} // namespace zethropol::speedtest

#pragma once

#include "MeasurementTypes.h"

#include <QObject>
#include <QTimer>

namespace zethropol::speedtest {

/// Detects active Linux network interfaces (Ethernet, Wi-Fi, VPN, IPv4, IPv6)
/// using QNetworkInterface and read-only /sys/class/net attributes.
class NetworkInspector : public QObject
{
    Q_OBJECT

public:
    explicit NetworkInspector(QObject *parent = nullptr);

    NetworkSnapshot snapshot() const { return m_current; }
    void refresh();
    void startMonitoring(int intervalMs = 1000);
    void stopMonitoring();

    static bool isVpnInterfaceName(const QString &name);
    static QString classifyInterfaceType(const QString &name, int qtInterfaceType);

    /// Test seam for deterministic network-change simulation.
    void injectSnapshotForTest(const NetworkSnapshot &snap);

signals:
    void snapshotChanged(const zethropol::speedtest::NetworkSnapshot &previous,
                         const zethropol::speedtest::NetworkSnapshot &current);

private:
    NetworkSnapshot probeSystem() const;

    NetworkSnapshot m_current;
    bool m_hasTestOverride = false;
    QTimer m_timer;
};

} // namespace zethropol::speedtest

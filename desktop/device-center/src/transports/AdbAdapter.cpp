#include "transports/AdbAdapter.h"

#include <QRegularExpression>

namespace zethropol::devicecenter {

AdbAdapter::AdbAdapter(IProcessRunner *runner, QObject *parent)
    : IConnectionAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

void AdbAdapter::setState(AdapterState s)
{
    if (m_state != s) {
        m_state = s;
        emit stateChanged(TransportType::Adb, m_state);
    }
}

void AdbAdapter::cancel()
{
    ++m_discoveryGeneration;
    if (m_runner) {
        m_runner->cancel();
    }
}

QList<DiscoveredEndpoint> AdbAdapter::parseDevicesOutput(const QString &stdoutText)
{
    // Format:
    //   R58T123456             device usb:1-2 product:a04s model:SM_A047F device:a04s
    //   192.168.1.47:5555      device product:a04s model:SM_A047F
    //   R58T999999             unauthorized usb:1-3
    //   192.168.1.50:5555      offline
    static const QRegularExpression wsRe(QStringLiteral("\\s+"));
    QList<DiscoveredEndpoint> out;
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()
            || line.startsWith(QStringLiteral("List of devices attached"))
            || line.startsWith(QLatin1Char('*'))) {
            continue;
        }
        const QStringList parts = line.split(wsRe, Qt::SkipEmptyParts);
        if (parts.size() < 2) {
            continue;
        }
        const QString serial = parts[0];
        const QString stateTok = parts[1].toLower();

        DiscoveredEndpoint ep;
        ep.transport = TransportType::Adb;
        ep.transportDeviceId = serial;
        ep.isWireless = serial.contains(QLatin1Char(':'))
                        || serial.contains(QStringLiteral("_adb-tls-connect"));
        ep.endpointLabel = ep.isWireless ? QStringLiteral("ADB Wi-Fi") : QStringLiteral("ADB USB");

        if (stateTok == QStringLiteral("device")) {
            ep.state = DiscoveredDeviceState::Online;
        } else if (stateTok == QStringLiteral("unauthorized")) {
            ep.state = DiscoveredDeviceState::Unauthorized;
        } else if (stateTok == QStringLiteral("offline")) {
            ep.state = DiscoveredDeviceState::Offline;
        } else {
            ep.state = DiscoveredDeviceState::Unknown;
        }

        QString modelName;
        for (int i = 2; i < parts.size(); ++i) {
            if (parts[i].startsWith(QStringLiteral("model:"))) {
                modelName = parts[i].mid(6).replace(QLatin1Char('_'), QLatin1Char(' '));
                break;
            }
        }
        ep.displayName = modelName.isEmpty() ? serial : modelName;
        if (!ep.isWireless) {
            ep.identityEvidences.append({
                IdentityEvidenceTier::PlatformStable,
                QStringLiteral("adb_usb_serial"),
                serial,
                QStringLiteral("adb"),
                {}
            });
        } else {
            ep.identityEvidences.append({
                IdentityEvidenceTier::AuxiliaryHint,
                QStringLiteral("adb_wireless_endpoint"),
                serial,
                QStringLiteral("adb"),
                {}
            });
        }
        if (!modelName.isEmpty()) {
            ep.identityEvidences.append({
                IdentityEvidenceTier::AuxiliaryHint,
                QStringLiteral("model"),
                modelName,
                QStringLiteral("adb"),
                {}
            });
        }
        out.append(ep);
    }
    return out;
}

void AdbAdapter::startDiscovery(int timeoutMs)
{
    if (isBusy()) {
        return;
    }
    const QString bin = m_runner->findExecutable(QStringLiteral("adb"));
    if (bin.isEmpty()) {
        setState(AdapterState::MissingTool);
        AdapterDiscoveryResult res;
        res.transport = TransportType::Adb;
        res.adapterState = AdapterState::MissingTool;
        res.error = DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("adb aracı sistemde bulunamadı."));
        emit discoveryFinished(res);
        return;
    }

    const quint64 generation = ++m_discoveryGeneration;
    m_runner->runAsync(bin, {QStringLiteral("devices"), QStringLiteral("-l")}, timeoutMs,
                       [this, generation](const ProcessRunResult &pr) {
                           if (generation != m_discoveryGeneration && !pr.cancelled) {
                               return;
                           }
                           AdapterDiscoveryResult res;
                           res.transport = TransportType::Adb;
                           res.timedOut = pr.timedOut;
                           res.cancelled = pr.cancelled;

                           if (pr.cancelled) {
                               res.adapterState = m_state;
                               res.error = DeviceError::make(DeviceErrorCode::InvalidArgument, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.timedOut || !pr.started) {
                               setState(AdapterState::Error);
                               res.adapterState = AdapterState::Error;
                               res.error = DeviceError::make(DeviceErrorCode::StorageReadError, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.exitCode != 0) {
                               const QString errLower = pr.stdErr.toLower();
                               if (errLower.contains(QStringLiteral("daemon"))
                                   || errLower.contains(QStringLiteral("cannot connect"))) {
                                   setState(AdapterState::DaemonStopped);
                                   res.adapterState = AdapterState::DaemonStopped;
                               } else {
                                   setState(AdapterState::Error);
                                   res.adapterState = AdapterState::Error;
                               }
                               res.error = DeviceError::make(DeviceErrorCode::StorageReadError,
                                                             pr.stdErr.trimmed().isEmpty()
                                                                 ? QStringLiteral("adb hata kodu: %1").arg(pr.exitCode)
                                                                 : pr.stdErr.trimmed());
                               emit discoveryFinished(res);
                               return;
                           }

                           setState(AdapterState::Available);
                           res.adapterState = AdapterState::Available;
                           res.endpoints = parseDevicesOutput(pr.stdOut);
                           emit discoveryFinished(res);
                       });
}

} // namespace zethropol::devicecenter

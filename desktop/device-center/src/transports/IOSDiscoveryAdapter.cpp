#include "transports/IOSDiscoveryAdapter.h"

#include <QRegularExpression>

namespace zethropol::devicecenter {

IOSDiscoveryAdapter::IOSDiscoveryAdapter(IProcessRunner *runner, QObject *parent)
    : IConnectionAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

void IOSDiscoveryAdapter::setState(AdapterState s)
{
    if (m_state != s) {
        m_state = s;
        emit stateChanged(TransportType::IosUsb, m_state);
    }
}

void IOSDiscoveryAdapter::cancel()
{
    ++m_discoveryGeneration;
    m_inFlight = false;
    m_pendingUdids.clear();
    m_collectedEndpoints.clear();
    if (m_runner) {
        m_runner->cancel();
    }
}

QStringList IOSDiscoveryAdapter::parseUdidListOutput(const QString &stdoutText)
{
    static const QRegularExpression udidRe(QStringLiteral(R"(^[A-Fa-f0-9\-]{24,64}$)"));
    QStringList out;
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (udidRe.match(line).hasMatch() && !out.contains(line)) {
            out.append(line);
        }
    }
    return out;
}

DiscoveredEndpoint IOSDiscoveryAdapter::parseIdeviceInfoOutput(const QString &udid,
                                                               const QString &stdoutText,
                                                               const QString &stderrText)
{
    DiscoveredEndpoint ep;
    ep.transport = TransportType::IosUsb;
    ep.transportDeviceId = udid.trimmed();
    ep.displayName = udid.trimmed();
    ep.endpointLabel = QStringLiteral("iOS USB");
    ep.isWireless = false;
    ep.platform = DevicePlatform::IOS;

    // PlatformStable only — NEVER TrustedUnique without cryptographic verification
    ep.identityEvidences.append({
        IdentityEvidenceTier::PlatformStable,
        QStringLiteral("ios_udid"),
        ep.transportDeviceId,
        QStringLiteral("libimobiledevice"),
        {}
    });

    const QString combinedErr = (stderrText + QLatin1Char(' ') + stdoutText).toLower();
    if (combinedErr.contains(QStringLiteral("lockdownd"))
        || combinedErr.contains(QStringLiteral("invalid hostid"))
        || combinedErr.contains(QStringLiteral("pairing"))
        || combinedErr.contains(QStringLiteral("trust"))) {
        ep.state = DiscoveredDeviceState::Unauthorized;
        return ep;
    }

    QString deviceName;
    QString productType;
    QString productVersion;
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const int sep = raw.indexOf(QLatin1Char(':'));
        if (sep <= 0) continue;
        const QString key = raw.left(sep).trimmed();
        const QString val = raw.mid(sep + 1).trimmed();
        if (key == QStringLiteral("DeviceName")) deviceName = val;
        else if (key == QStringLiteral("ProductType")) productType = val;
        else if (key == QStringLiteral("ProductVersion")) productVersion = val;
    }

    if (!deviceName.isEmpty()) {
        ep.displayName = deviceName;
        ep.identityEvidences.append({
            IdentityEvidenceTier::AuxiliaryHint,
            QStringLiteral("display_name"),
            deviceName,
            QStringLiteral("libimobiledevice"),
            {}
        });
    }
    if (!productType.isEmpty()) {
        ep.identityEvidences.append({
            IdentityEvidenceTier::AuxiliaryHint,
            QStringLiteral("product_type"),
            productType,
            QStringLiteral("libimobiledevice"),
            {}
        });
    }
    if (!productVersion.isEmpty()) {
        ep.identityEvidences.append({
            IdentityEvidenceTier::AuxiliaryHint,
            QStringLiteral("ios_version"),
            productVersion,
            QStringLiteral("libimobiledevice"),
            {}
        });
    }

    ep.state = (!deviceName.isEmpty() || !productType.isEmpty())
        ? DiscoveredDeviceState::Online
        : DiscoveredDeviceState::Unknown;
    return ep;
}

void IOSDiscoveryAdapter::startDiscovery(int timeoutMs)
{
    if (isBusy()) {
        return;
    }
    const QString idBin = m_runner->findExecutable(QStringLiteral("idevice_id"));
    const QString infoBin = m_runner->findExecutable(QStringLiteral("ideviceinfo"));
    if (idBin.isEmpty() || infoBin.isEmpty()) {
        setState(AdapterState::MissingTool);
        AdapterDiscoveryResult res;
        res.transport = TransportType::IosUsb;
        res.adapterState = AdapterState::MissingTool;
        res.error = DeviceError::make(
            DeviceErrorCode::NotFound,
            QStringLiteral("iOS keşfi için libimobiledevice araçları (idevice_id / ideviceinfo) bulunamadı."));
        emit discoveryFinished(res);
        return;
    }

    const quint64 generation = ++m_discoveryGeneration;
    m_inFlight = true;
    m_infoBin = infoBin;
    m_activeTimeoutMs = timeoutMs;
    m_pendingUdids.clear();
    m_collectedEndpoints.clear();

    m_runner->runAsync(idBin, {QStringLiteral("-l")}, timeoutMs,
                       [this, generation](const ProcessRunResult &pr) {
                           if (generation != m_discoveryGeneration && !pr.cancelled) {
                               return;
                           }
                           AdapterDiscoveryResult res;
                           res.transport = TransportType::IosUsb;
                           res.timedOut = pr.timedOut;
                           res.cancelled = pr.cancelled;

                           if (pr.cancelled) {
                               m_inFlight = false;
                               res.adapterState = m_state;
                               res.error = DeviceError::make(DeviceErrorCode::InvalidArgument, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.timedOut || !pr.started) {
                               m_inFlight = false;
                               setState(AdapterState::Error);
                               res.adapterState = AdapterState::Error;
                               res.error = DeviceError::make(DeviceErrorCode::StorageReadError, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.exitCode != 0) {
                               m_inFlight = false;
                               const QString errLower = pr.stdErr.toLower();
                               if (errLower.contains(QStringLiteral("usbmuxd"))
                                   || errLower.contains(QStringLiteral("unable to retrieve"))) {
                                   setState(AdapterState::DaemonStopped);
                                   res.adapterState = AdapterState::DaemonStopped;
                               } else {
                                   setState(AdapterState::Error);
                                   res.adapterState = AdapterState::Error;
                               }
                               res.error = DeviceError::make(
                                   DeviceErrorCode::StorageReadError,
                                   pr.stdErr.trimmed().isEmpty()
                                       ? QStringLiteral("idevice_id hata kodu: %1").arg(pr.exitCode)
                                       : pr.stdErr.trimmed());
                               emit discoveryFinished(res);
                               return;
                           }

                           m_pendingUdids = parseUdidListOutput(pr.stdOut);
                           if (m_pendingUdids.isEmpty()) {
                               m_inFlight = false;
                               setState(AdapterState::Available);
                               res.adapterState = AdapterState::Available;
                               emit discoveryFinished(res);
                               return;
                           }
                           fetchNextDeviceInfo(generation);
                       });
}

void IOSDiscoveryAdapter::fetchNextDeviceInfo(quint64 generation)
{
    if (generation != m_discoveryGeneration) {
        return;
    }
    if (m_pendingUdids.isEmpty()) {
        m_inFlight = false;
        setState(AdapterState::Available);
        AdapterDiscoveryResult res;
        res.transport = TransportType::IosUsb;
        res.adapterState = AdapterState::Available;
        res.endpoints = m_collectedEndpoints;
        m_collectedEndpoints.clear();
        emit discoveryFinished(res);
        return;
    }

    const QString udid = m_pendingUdids.takeFirst();
    m_runner->runAsync(m_infoBin, {QStringLiteral("-u"), udid}, m_activeTimeoutMs,
                       [this, generation, udid](const ProcessRunResult &pr) {
                           if (generation != m_discoveryGeneration && !pr.cancelled) {
                               return;
                           }
                           if (pr.cancelled) {
                               m_inFlight = false;
                               AdapterDiscoveryResult res;
                               res.transport = TransportType::IosUsb;
                               res.cancelled = true;
                               res.adapterState = m_state;
                               res.error = DeviceError::make(DeviceErrorCode::InvalidArgument, pr.errorString);
                               emit discoveryFinished(res);
                               return;
                           }

                           // One device failing ideviceinfo MUST NOT stop discovery of remaining devices.
                           DiscoveredEndpoint ep;
                           if (!pr.started || pr.timedOut) {
                               ep = parseIdeviceInfoOutput(udid, QString(), pr.errorString);
                               ep.state = DiscoveredDeviceState::Offline;
                           } else {
                               ep = parseIdeviceInfoOutput(udid, pr.stdOut, pr.stdErr);
                           }
                           m_collectedEndpoints.append(ep);
                           fetchNextDeviceInfo(generation);
                       });
}

} // namespace zethropol::devicecenter

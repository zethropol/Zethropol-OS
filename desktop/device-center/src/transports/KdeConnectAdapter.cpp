#include "transports/KdeConnectAdapter.h"

#include <QDebug>
#include <QMetaObject>
#include <QRegularExpression>

namespace zethropol::devicecenter {

namespace {
bool kdeDebugEnabled()
{
    return qEnvironmentVariableIntValue("ZETHROPOL_DC_DEBUG_KDECONNECT") == 1;
}

QString maskId(const QString &id)
{
    const QString t = id.trimmed();
    if (t.size() <= 8) {
        return QStringLiteral("***");
    }
    return t.left(4) + QStringLiteral("...") + t.right(4);
}
} // namespace

KdeConnectAdapter::KdeConnectAdapter(IProcessRunner *runner, QObject *parent)
    : IConnectionAdapter(parent)
    , m_runner(runner ? runner : new SystemProcessRunner(this))
{
}

void KdeConnectAdapter::setState(AdapterState s)
{
    if (m_state != s) {
        m_state = s;
        emit stateChanged(TransportType::KdeConnect, m_state);
    }
}

void KdeConnectAdapter::cancel()
{
    ++m_discoveryGeneration;
    m_pendingRefresh = false;
    if (m_runner) {
        m_runner->cancel();
    }
}

QList<DiscoveredEndpoint> KdeConnectAdapter::parseDevicesOutput(const QString &stdoutText)
{
    // Format (English or localized, e.g. Turkish, with optional transport details):
    //   "- Samsung A04S: 1234abcd (paired and reachable)" or "(paired)"
    //   "- AGS3K-W09: 721c750d64434328b56458a159f838fc on 192.168.1.102 via LAN (paired and reachable)"
    //   "- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 (eşleşmiş)"
    //   "- Galaxy A04s: a0cf73ada12248e386e1e87c741f0a50 LAN ile 100.127.103.90 üzerinde (eşleşmiş ve ulaşılabilir)"
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*-\s+(.+?):\s+([A-Za-z0-9_.\-]+)(?:\s+.*?)?\s+\(([^)]+)\)\s*$)"));
    QList<DiscoveredEndpoint> out;
    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QRegularExpressionMatch m = re.match(line);
        if (!m.hasMatch()) {
            continue;
        }
        const QString statusStr = m.captured(3).toLower();
        const bool isPaired = statusStr.contains(QStringLiteral("paired"))
                              || statusStr.contains(QStringLiteral("eşleşmiş"))
                              || statusStr.contains(QStringLiteral("eşleştirildi"))
                              || statusStr.contains(QStringLiteral("eşlendi"));
        if (!isPaired) {
            continue;
        }
        const bool isReachable = statusStr.contains(QStringLiteral("reachable"))
                                 || statusStr.contains(QStringLiteral("ulaşılabilir"))
                                 || statusStr.contains(QStringLiteral("erişilebilir"));
        DiscoveredEndpoint ep;
        ep.transport = TransportType::KdeConnect;
        ep.displayName = m.captured(1).trimmed();
        ep.transportDeviceId = m.captured(2).trimmed();
        ep.endpointLabel = QStringLiteral("KDE Connect LAN");
        ep.isWireless = true;
        ep.state = isReachable
            ? DiscoveredDeviceState::Online
            : DiscoveredDeviceState::Offline;
        ep.identityEvidences.append({
            IdentityEvidenceTier::PlatformStable,
            QStringLiteral("kdeconnect_id"),
            ep.transportDeviceId,
            QStringLiteral("kdeconnect"),
            {}
        });
        if (!ep.displayName.isEmpty()) {
            ep.identityEvidences.append({
                IdentityEvidenceTier::AuxiliaryHint,
                QStringLiteral("display_name"),
                ep.displayName,
                QStringLiteral("kdeconnect"),
                {}
            });
        }
        if (kdeDebugEnabled()) {
            qInfo().noquote() << QStringLiteral("[KdeConnectAdapter] parsed id=%1 reachable=%2")
                                     .arg(maskId(ep.transportDeviceId),
                                          isReachable ? QStringLiteral("true") : QStringLiteral("false"));
        }
        out.append(ep);
    }
    return out;
}

void KdeConnectAdapter::startDiscovery(int timeoutMs)
{
    if (isBusy()) {
        m_pendingRefresh = true;
        m_pendingTimeoutMs = timeoutMs;
        if (kdeDebugEnabled()) {
            qInfo().noquote() << QStringLiteral("[KdeConnectAdapter] discovery busy, queued follow-up refresh");
        }
        return;
    }
    const QString bin = m_runner->findExecutable(QStringLiteral("kdeconnect-cli"));
    if (bin.isEmpty()) {
        setState(AdapterState::MissingTool);
        AdapterDiscoveryResult res;
        res.transport = TransportType::KdeConnect;
        res.adapterState = AdapterState::MissingTool;
        res.error = DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("kdeconnect-cli sistemde bulunamadı."));
        emit discoveryFinished(res);
        return;
    }

    const quint64 generation = ++m_discoveryGeneration;
    m_runner->runAsync(bin, {QStringLiteral("--list-devices")}, timeoutMs,
                       [this, generation](const ProcessRunResult &pr) {
                           if (generation != m_discoveryGeneration && !pr.cancelled) {
                               return;
                           }
                           AdapterDiscoveryResult res;
                           res.transport = TransportType::KdeConnect;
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

                           const QString combinedErr = (pr.stdErr + QLatin1Char(' ') + pr.stdOut).toLower();
                           if (pr.exitCode != 0
                               && (combinedErr.contains(QStringLiteral("daemon"))
                                   || combinedErr.contains(QStringLiteral("dbus"))
                                   || combinedErr.contains(QStringLiteral("not running")))) {
                               setState(AdapterState::DaemonStopped);
                               res.adapterState = AdapterState::DaemonStopped;
                               res.error = DeviceError::make(DeviceErrorCode::NotFound,
                                                             QStringLiteral("KDE Connect daemon çalışmıyor."));
                               emit discoveryFinished(res);
                               return;
                           }
                           if (pr.exitCode != 0) {
                               setState(AdapterState::Error);
                               res.adapterState = AdapterState::Error;
                               res.error = DeviceError::make(DeviceErrorCode::StorageReadError,
                                                             pr.stdErr.trimmed().isEmpty()
                                                                 ? QStringLiteral("kdeconnect-cli hata kodu: %1").arg(pr.exitCode)
                                                                 : pr.stdErr.trimmed());
                               emit discoveryFinished(res);
                               return;
                           }

                           setState(AdapterState::Available);
                           res.adapterState = AdapterState::Available;
                           res.endpoints = parseDevicesOutput(pr.stdOut);
                           if (kdeDebugEnabled()) {
                               qInfo().noquote() << QStringLiteral("[KdeConnectAdapter] discovery completed endpoints=%1")
                                                        .arg(res.endpoints.size());
                           }
                           emit discoveryFinished(res);
                           if (m_pendingRefresh) {
                               m_pendingRefresh = false;
                               const int nextTimeout = m_pendingTimeoutMs;
                               QMetaObject::invokeMethod(
                                   this,
                                   [this, nextTimeout]() { startDiscovery(nextTimeout); },
                                   Qt::QueuedConnection);
                           }
                       });
}

} // namespace zethropol::devicecenter

#include "apps/AgentAppManagementAdapter.h"

#include "agent/AgentCanonicalCodec.h"
#include "agent/AgentWireDispatcher.h"
#include "zethropol_agent_apps_v1.pb.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>

namespace zethropol::devicecenter {

namespace appspb = zethropol::agent::apps::v1;

namespace {
constexpr int kAgentAppRequestTimeoutMs = 15000;
} // namespace

AgentAppManagementAdapter::AgentAppManagementAdapter(agent::AgentWireDispatcher *dispatcher,
                                                     QObject *parent)
    : IAppManagementAdapter(parent)
    , m_dispatcher(dispatcher)
{
    if (m_dispatcher) {
        connect(m_dispatcher, &agent::AgentWireDispatcher::appManagementEnvelopeReceived,
                this, &AgentAppManagementAdapter::onAppManagementEnvelopeReceived);
    }
}

AppPlatformCapabilities AgentAppManagementAdapter::capabilities() const noexcept
{
    AppPlatformCapabilities caps;
    caps.platformName = QStringLiteral("Android (Zethropol Agent)");
    caps.listInstalledApps = true;
    caps.getAppDetails = true;
    caps.launchApp = true;
    caps.uninstallApp = true;
    caps.disableApp = false;
    caps.installApp = true;
    caps.updateApp = true;
    caps.getAppSize = true;
    caps.getAppIcon = false;
    caps.getAppPermissions = false;
    return caps;
}

bool AgentAppManagementAdapter::isClientConnected(const QString &clientDeviceId) const
{
    return m_dispatcher && m_dispatcher->hasAuthenticatedSessionForClient(clientDeviceId);
}

QString AgentAppManagementAdapter::nextRequestId()
{
    ++m_requestCounter;
    return QStringLiteral("appreq-%1-%2")
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(m_requestCounter);
}

QString AgentAppManagementAdapter::computeFileSha256Hex(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) {
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}

void AgentAppManagementAdapter::listApps(const QString &deviceId,
                                         const QString &clientDeviceId,
                                         ListCallback callback)
{
    if (!m_dispatcher || !m_dispatcher->hasAuthenticatedSessionForClient(clientDeviceId)) {
        if (callback) {
            AppListResult res;
            res.success = false;
            res.errorMessage = QStringLiteral("Zethropol Agent oturumu bağlı değil.");
            callback(res);
        }
        return;
    }

    const QByteArray connSid = m_dispatcher->activeConnSessionIdForClient(clientDeviceId);
    if (connSid.size() != 16) {
        if (callback) {
            AppListResult res;
            res.success = false;
            res.errorMessage = QStringLiteral("Aktif oturum kimliği bulunamadı.");
            callback(res);
        }
        return;
    }

    const QString reqId = nextRequestId();
    appspb::AppManagementEnvelope env;
    env.set_protocol_version(agent::AgentCanonicalCodec::kProtocolVersionV1);
    env.set_conn_session_id(connSid.constData(), 16);
    env.set_seq(++m_outboundSeq);
    env.set_timestamp_epoch_ms(QDateTime::currentMSecsSinceEpoch());
    auto *req = env.mutable_list_request();
    req->set_request_id(reqId.toStdString());
    req->set_include_system_apps(true);

    std::string bytes;
    if (!env.SerializeToString(&bytes)
        || !m_dispatcher->sendAppManagementEnvelopeForClient(
            clientDeviceId, QByteArray(bytes.data(), static_cast<int>(bytes.size())))) {
        if (callback) {
            AppListResult res;
            res.success = false;
            res.errorMessage = QStringLiteral("Uygulama listesi isteği Android Agent'a gönderilemedi.");
            callback(res);
        }
        return;
    }

    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, reqId]() {
        auto it = m_pendingList.find(reqId);
        if (it == m_pendingList.end()) return;
        ListCallback cb = std::move(it->callback);
        if (it->timer) it->timer->deleteLater();
        m_pendingList.erase(it);
        if (cb) {
            AppListResult res;
            res.success = false;
            res.errorMessage = QStringLiteral("Android Agent uygulama listesi yanıtı zaman aşımına uğradı.");
            cb(res);
        }
    });
    timer->start(kAgentAppRequestTimeoutMs);

    m_pendingList.insert(reqId, PendingListReq{deviceId, clientDeviceId, std::move(callback), timer});
}

void AgentAppManagementAdapter::sendActionRequest(const QString &deviceId,
                                                  const QString &clientDeviceId,
                                                  int protoActionType,
                                                  const QString &operationName,
                                                  const QString &packageName,
                                                  const QString &apkTransferId,
                                                  const QString &apkSha256Hex,
                                                  OpCallback callback)
{
    if (!m_dispatcher || !m_dispatcher->hasAuthenticatedSessionForClient(clientDeviceId)) {
        if (callback) {
            callback(AppOperationResult{
                deviceId, packageName, operationName, false,
                QStringLiteral("Zethropol Agent oturumu bağlı değil.")
            });
        }
        return;
    }

    const QByteArray connSid = m_dispatcher->activeConnSessionIdForClient(clientDeviceId);
    if (connSid.size() != 16) {
        if (callback) {
            callback(AppOperationResult{
                deviceId, packageName, operationName, false,
                QStringLiteral("Aktif oturum kimliği bulunamadı.")
            });
        }
        return;
    }

    const QString reqId = nextRequestId();
    appspb::AppManagementEnvelope env;
    env.set_protocol_version(agent::AgentCanonicalCodec::kProtocolVersionV1);
    env.set_conn_session_id(connSid.constData(), 16);
    env.set_seq(++m_outboundSeq);
    env.set_timestamp_epoch_ms(QDateTime::currentMSecsSinceEpoch());
    auto *req = env.mutable_action_request();
    req->set_request_id(reqId.toStdString());
    req->set_action(static_cast<appspb::AppActionType>(protoActionType));
    if (!packageName.isEmpty()) {
        req->set_package_name(packageName.toStdString());
    }
    if (!apkTransferId.isEmpty()) {
        req->set_apk_transfer_id(apkTransferId.toStdString());
    }
    if (!apkSha256Hex.isEmpty()) {
        req->set_apk_sha256_hex(apkSha256Hex.toStdString());
    }

    std::string bytes;
    if (!env.SerializeToString(&bytes)
        || !m_dispatcher->sendAppManagementEnvelopeForClient(
            clientDeviceId, QByteArray(bytes.data(), static_cast<int>(bytes.size())))) {
        if (callback) {
            callback(AppOperationResult{
                deviceId, packageName, operationName, false,
                QStringLiteral("Uygulama işlemi Android Agent'a gönderilemedi.")
            });
        }
        return;
    }

    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, reqId]() {
        auto it = m_pendingOps.find(reqId);
        if (it == m_pendingOps.end()) return;
        PendingOpReq pending = std::move(it.value());
        if (pending.timer) pending.timer->deleteLater();
        m_pendingOps.erase(it);
        if (pending.callback) {
            pending.callback(AppOperationResult{
                pending.deviceId, pending.packageName, pending.operation, false,
                QStringLiteral("Android Agent işlem yanıtı zaman aşımına uğradı.")
            });
        }
    });
    timer->start(kAgentAppRequestTimeoutMs);

    m_pendingOps.insert(reqId, PendingOpReq{
        deviceId, clientDeviceId, packageName, operationName, std::move(callback), timer
    });
}

void AgentAppManagementAdapter::launchApp(const QString &deviceId,
                                          const QString &clientDeviceId,
                                          const QString &packageName,
                                          OpCallback callback)
{
    sendActionRequest(deviceId, clientDeviceId, appspb::APP_ACTION_LAUNCH,
                      QStringLiteral("launch"), packageName, QString(), QString(), std::move(callback));
}

void AgentAppManagementAdapter::openAppInfo(const QString &deviceId,
                                            const QString &clientDeviceId,
                                            const QString &packageName,
                                            OpCallback callback)
{
    sendActionRequest(deviceId, clientDeviceId, appspb::APP_ACTION_OPEN_INFO,
                      QStringLiteral("open_info"), packageName, QString(), QString(), std::move(callback));
}

void AgentAppManagementAdapter::uninstallApp(const QString &deviceId,
                                             const QString &clientDeviceId,
                                             const QString &packageName,
                                             OpCallback callback)
{
    sendActionRequest(deviceId, clientDeviceId, appspb::APP_ACTION_REQUEST_UNINSTALL,
                      QStringLiteral("uninstall"), packageName, QString(), QString(), std::move(callback));
}

void AgentAppManagementAdapter::disableApp(const QString &deviceId,
                                           const QString &,
                                           const QString &packageName,
                                           OpCallback callback)
{
    if (callback) {
        callback(AppOperationResult{
            deviceId, packageName, QStringLiteral("disable"), false,
            QStringLiteral("Android Agent güvenlik sınırları gereği uygulamaları sessizce devre dışı bırakamaz; uygulama ayarlarından yönetilebilir.")
        });
    }
}

void AgentAppManagementAdapter::installApk(const QString &deviceId,
                                           const QString &clientDeviceId,
                                           const QString &canonicalApkPath,
                                           OpCallback callback)
{
    const QFileInfo fi(canonicalApkPath);
    const QString shaHex = computeFileSha256Hex(canonicalApkPath);
    if (shaHex.size() != 64) {
        if (callback) {
            callback(AppOperationResult{
                deviceId, fi.fileName(), QStringLiteral("install_apk"), false,
                QStringLiteral("APK dosyasının SHA-256 özeti hesaplanamadı.")
            });
        }
        return;
    }
    const QString transferId = QStringLiteral("apk-%1").arg(shaHex.left(16));
    sendActionRequest(deviceId, clientDeviceId, appspb::APP_ACTION_REQUEST_INSTALL_APK,
                      QStringLiteral("install_apk"), fi.fileName(), transferId, shaHex, std::move(callback));
}

void AgentAppManagementAdapter::cancel()
{
    for (auto it = m_pendingList.begin(); it != m_pendingList.end(); ++it) {
        if (it->timer) {
            it->timer->stop();
            it->timer->deleteLater();
        }
    }
    m_pendingList.clear();

    for (auto it = m_pendingOps.begin(); it != m_pendingOps.end(); ++it) {
        if (it->timer) {
            it->timer->stop();
            it->timer->deleteLater();
        }
    }
    m_pendingOps.clear();
}

void AgentAppManagementAdapter::onAppManagementEnvelopeReceived(const QString &clientDeviceId,
                                                                const QByteArray &serializedAppMgmtEnv)
{
    appspb::AppManagementEnvelope env;
    if (!env.ParseFromArray(serializedAppMgmtEnv.constData(), serializedAppMgmtEnv.size())) {
        return;
    }

    if (env.has_list_response()) {
        const auto &resp = env.list_response();
        const QString reqId = QString::fromStdString(resp.request_id());
        auto it = m_pendingList.find(reqId);
        if (it == m_pendingList.end() || it->clientDeviceId != clientDeviceId) {
            return;
        }
        PendingListReq pending = std::move(it.value());
        if (pending.timer) {
            pending.timer->stop();
            pending.timer->deleteLater();
        }
        m_pendingList.erase(it);

        AppListResult res;
        if (!resp.error_code().empty()) {
            res.success = false;
            res.errorMessage = QString::fromStdString(resp.error_message());
            if (res.errorMessage.isEmpty()) {
                res.errorMessage = QString::fromStdString(resp.error_code());
            }
        } else {
            res.success = true;
            const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
            res.apps.reserve(resp.apps_size());
            for (const auto &item : resp.apps()) {
                AppInfo info;
                info.deviceId = pending.deviceId;
                info.packageName = QString::fromStdString(item.package_name());
                info.displayName = QString::fromStdString(item.display_name());
                if (info.displayName.isEmpty()) {
                    info.displayName = info.packageName;
                }
                info.versionName = QString::fromStdString(item.version_name());
                info.isSystemApp = item.is_system_app();
                info.category = item.is_system_app() ? AppCategory::System : AppCategory::User;
                info.sizeBytes = item.size_bytes();
                if (item.first_install_epoch_ms() > 0) {
                    info.installDateUtc = QDateTime::fromMSecsSinceEpoch(item.first_install_epoch_ms(), QTimeZone::UTC);
                }
                info.source = QStringLiteral("zethropol-agent");
                info.updatedAtUtc = nowUtc;
                res.apps.append(info);
            }
        }
        if (pending.callback) {
            pending.callback(res);
        }
        return;
    }

    if (env.has_action_response()) {
        const auto &resp = env.action_response();
        const QString reqId = QString::fromStdString(resp.request_id());
        auto it = m_pendingOps.find(reqId);
        if (it == m_pendingOps.end() || it->clientDeviceId != clientDeviceId) {
            return;
        }
        PendingOpReq pending = std::move(it.value());
        if (pending.timer) {
            pending.timer->stop();
            pending.timer->deleteLater();
        }
        m_pendingOps.erase(it);

        AppOperationResult opRes;
        opRes.deviceId = pending.deviceId;
        opRes.packageName = pending.packageName;
        opRes.operation = pending.operation;
        opRes.success = resp.accepted();
        opRes.errorMessage = QString::fromStdString(resp.error_message());
        if (!opRes.success && opRes.errorMessage.isEmpty() && !resp.error_code().empty()) {
            opRes.errorMessage = QString::fromStdString(resp.error_code());
        }
        if (pending.callback) {
            pending.callback(opRes);
        }
    }
}

} // namespace zethropol::devicecenter

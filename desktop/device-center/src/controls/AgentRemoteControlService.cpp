#include "controls/AgentRemoteControlService.h"

#include "agent/AgentCanonicalCodec.h"
#include "agent/AgentWireDispatcher.h"
#include "core/PermissionPolicy.h"
#include "zethropol_agent_controls_v1.pb.h"

#include <QDateTime>
#include <algorithm>

namespace zethropol::devicecenter {

namespace ctrlpb = zethropol::agent::controls::v1;

namespace {
constexpr int kRemoteControlTimeoutMs = 15000;
} // namespace

AgentRemoteControlService::AgentRemoteControlService(DeviceRegistry *registry,
                                                     agent::AgentWireDispatcher *dispatcher,
                                                     QObject *parent)
    : QObject(parent)
    , m_registry(registry)
{
    setDispatcher(dispatcher);
}

void AgentRemoteControlService::setDispatcher(agent::AgentWireDispatcher *dispatcher)
{
    if (m_dispatcher == dispatcher) {
        return;
    }
    if (m_dispatcher) {
        disconnect(m_dispatcher, nullptr, this, nullptr);
    }
    m_dispatcher = dispatcher;
    if (m_dispatcher) {
        connect(m_dispatcher, &agent::AgentWireDispatcher::remoteControlEnvelopeReceived,
                this, &AgentRemoteControlService::onRemoteControlEnvelopeReceived);
    }
}

int AgentRemoteControlService::protoActionFromName(const QString &actionName)
{
    const QString a = actionName.trimmed().toLower();
    if (a == QStringLiteral("get_state")) return ctrlpb::REMOTE_CONTROL_GET_STATE;
    if (a == QStringLiteral("lock_screen")) return ctrlpb::REMOTE_CONTROL_LOCK_SCREEN;
    if (a == QStringLiteral("wake_screen")) return ctrlpb::REMOTE_CONTROL_WAKE_SCREEN;
    if (a == QStringLiteral("set_volume")) return ctrlpb::REMOTE_CONTROL_SET_VOLUME;
    if (a == QStringLiteral("set_dnd")) return ctrlpb::REMOTE_CONTROL_SET_DND;
    if (a == QStringLiteral("set_flashlight")) return ctrlpb::REMOTE_CONTROL_SET_FLASHLIGHT;
    if (a == QStringLiteral("battery_saver")) return ctrlpb::REMOTE_CONTROL_BATTERY_SAVER;
    if (a == QStringLiteral("get_location")) return ctrlpb::REMOTE_CONTROL_GET_LOCATION;
    if (a == QStringLiteral("ring_device")) return ctrlpb::REMOTE_CONTROL_RING_DEVICE;
    if (a == QStringLiteral("stop_ring")) return ctrlpb::REMOTE_CONTROL_STOP_RING;
    if (a == QStringLiteral("capture_screenshot")) return ctrlpb::REMOTE_CONTROL_CAPTURE_SCREENSHOT;
    return ctrlpb::REMOTE_CONTROL_ACTION_UNSPECIFIED;
}

QString AgentRemoteControlService::actionNameFromProto(int protoAction)
{
    switch (static_cast<ctrlpb::RemoteControlAction>(protoAction)) {
    case ctrlpb::REMOTE_CONTROL_GET_STATE: return QStringLiteral("get_state");
    case ctrlpb::REMOTE_CONTROL_LOCK_SCREEN: return QStringLiteral("lock_screen");
    case ctrlpb::REMOTE_CONTROL_WAKE_SCREEN: return QStringLiteral("wake_screen");
    case ctrlpb::REMOTE_CONTROL_SET_VOLUME: return QStringLiteral("set_volume");
    case ctrlpb::REMOTE_CONTROL_SET_DND: return QStringLiteral("set_dnd");
    case ctrlpb::REMOTE_CONTROL_SET_FLASHLIGHT: return QStringLiteral("set_flashlight");
    case ctrlpb::REMOTE_CONTROL_BATTERY_SAVER: return QStringLiteral("battery_saver");
    case ctrlpb::REMOTE_CONTROL_GET_LOCATION: return QStringLiteral("get_location");
    case ctrlpb::REMOTE_CONTROL_RING_DEVICE: return QStringLiteral("ring_device");
    case ctrlpb::REMOTE_CONTROL_STOP_RING: return QStringLiteral("stop_ring");
    case ctrlpb::REMOTE_CONTROL_CAPTURE_SCREENSHOT: return QStringLiteral("capture_screenshot");
    default: return QStringLiteral("unknown");
    }
}

QString AgentRemoteControlService::statusCodeNameFromProto(int protoStatus)
{
    switch (static_cast<ctrlpb::RemoteControlStatusCode>(protoStatus)) {
    case ctrlpb::REMOTE_CONTROL_STATUS_OK: return QStringLiteral("OK");
    case ctrlpb::REMOTE_CONTROL_STATUS_PERMISSION_DENIED: return QStringLiteral("PERMISSION_DENIED");
    case ctrlpb::REMOTE_CONTROL_STATUS_SYSTEM_PERMISSION_REQUIRED: return QStringLiteral("SYSTEM_PERMISSION_REQUIRED");
    case ctrlpb::REMOTE_CONTROL_STATUS_HARDWARE_UNSUPPORTED: return QStringLiteral("HARDWARE_UNSUPPORTED");
    case ctrlpb::REMOTE_CONTROL_STATUS_INVALID_ARGUMENT: return QStringLiteral("INVALID_ARGUMENT");
    case ctrlpb::REMOTE_CONTROL_STATUS_EXECUTION_FAILED: return QStringLiteral("EXECUTION_FAILED");
    default: return QStringLiteral("UNSPECIFIED");
    }
}

QString AgentRemoteControlService::nextRequestId()
{
    ++m_requestCounter;
    return QStringLiteral("ctrlreq-%1-%2")
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(m_requestCounter);
}

DeviceError AgentRemoteControlService::sendAction(const QString &deviceId,
                                                  const QString &actionName,
                                                  const QVariantMap &params,
                                                  Callback callback)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const auto recOpt = m_registry->findByDeviceId(deviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Cihaz bulunamadı."));
    }
    if (recOpt->trustState != TrustState::Trusted) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Güvenilir olmayan cihazda uzaktan kontrol çalıştırılamaz."));
    }
    if (!PermissionPolicy::isGranted(recOpt->permissions, Capability::RemoteControl)) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Bu cihaz için Uzaktan Cihaz Kontrolleri izni kapalı."));
    }

    const int protoAction = protoActionFromName(actionName);
    if (protoAction == ctrlpb::REMOTE_CONTROL_ACTION_UNSPECIFIED) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Geçersiz uzaktan kontrol eylemi: %1").arg(actionName));
    }

    QString clientDeviceId;
    for (const IdentityEvidence &ev : recOpt->identityEvidences) {
        if (ev.tier == IdentityEvidenceTier::TrustedUnique
            && ev.kind == QStringLiteral("agent_client_device_id")
            && !ev.value.trimmed().isEmpty()) {
            clientDeviceId = ev.value.trimmed().toLower();
            break;
        }
    }
    if (clientDeviceId.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::NotFound,
                                 QStringLiteral("Bu cihaz için Zethropol Agent kimliği tanımlı değil."));
    }
    if (!m_dispatcher || !m_dispatcher->hasAuthenticatedSessionForClient(clientDeviceId)) {
        return DeviceError::make(DeviceErrorCode::NotFound,
                                 QStringLiteral("Zethropol Agent oturumu bağlı değil."));
    }

    const QByteArray connSid = m_dispatcher->activeConnSessionIdForClient(clientDeviceId);
    if (connSid.size() != 16) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Aktif oturum kimliği bulunamadı."));
    }

    const QString reqId = nextRequestId();
    ctrlpb::RemoteControlEnvelope env;
    env.set_protocol_version(agent::AgentCanonicalCodec::kProtocolVersionV1);
    env.set_conn_session_id(connSid.constData(), 16);
    env.set_seq(++m_outboundSeq);
    env.set_timestamp_epoch_ms(QDateTime::currentMSecsSinceEpoch());

    auto *req = env.mutable_request();
    req->set_request_id(reqId.toStdString());
    req->set_action(static_cast<ctrlpb::RemoteControlAction>(protoAction));
    if (params.contains(QStringLiteral("enabled"))) {
        req->set_bool_value(params.value(QStringLiteral("enabled")).toBool());
    }
    if (params.contains(QStringLiteral("percent"))) {
        req->set_int_value(std::clamp(params.value(QStringLiteral("percent")).toInt(), 0, 100));
    } else if (params.contains(QStringLiteral("durationSeconds"))) {
        req->set_int_value(std::clamp(params.value(QStringLiteral("durationSeconds")).toInt(), 1, 60));
    }
    if (protoAction == ctrlpb::REMOTE_CONTROL_SET_VOLUME) {
        const QString stream = params.value(QStringLiteral("stream"), QStringLiteral("media")).toString().trimmed().toLower();
        if (stream == QStringLiteral("ring")) {
            req->set_volume_stream(ctrlpb::VOLUME_STREAM_RING);
        } else if (stream == QStringLiteral("alarm")) {
            req->set_volume_stream(ctrlpb::VOLUME_STREAM_ALARM);
        } else {
            req->set_volume_stream(ctrlpb::VOLUME_STREAM_MEDIA);
        }
    }

    std::string bytes;
    if (!env.SerializeToString(&bytes)
        || !m_dispatcher->sendRemoteControlEnvelopeForClient(
            clientDeviceId, QByteArray(bytes.data(), static_cast<int>(bytes.size())))) {
        return DeviceError::make(DeviceErrorCode::NotFound,
                                 QStringLiteral("Uzaktan kontrol komutu Android Agent'a gönderilemedi."));
    }

    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, reqId]() {
        auto it = m_pending.find(reqId);
        if (it == m_pending.end()) return;
        PendingRequest pending = std::move(it.value());
        if (pending.timer) pending.timer->deleteLater();
        m_pending.erase(it);
        RemoteControlResult res{
            pending.deviceId, pending.action, false, false,
            QStringLiteral("TIMEOUT"),
            QStringLiteral("Android Agent uzaktan kontrol yanıtı zaman aşımına uğradı."),
            {}
        };
        if (pending.callback) pending.callback(res);
        emit controlCompleted(pending.deviceId, res);
    });
    timer->start(kRemoteControlTimeoutMs);

    m_pending.insert(reqId, PendingRequest{
        deviceId, clientDeviceId, actionName.trimmed().toLower(), std::move(callback), timer
    });
    return DeviceError::ok();
}

QVariantMap AgentRemoteControlService::lastStateForDevice(const QString &deviceId) const
{
    return m_lastStateByDevice.value(deviceId);
}

void AgentRemoteControlService::cancelAll()
{
    for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
        if (it->timer) {
            it->timer->stop();
            it->timer->deleteLater();
        }
    }
    m_pending.clear();
}

void AgentRemoteControlService::onRemoteControlEnvelopeReceived(const QString &clientDeviceId,
                                                                const QByteArray &serializedCtrlEnv)
{
    ctrlpb::RemoteControlEnvelope env;
    if (!env.ParseFromArray(serializedCtrlEnv.constData(), serializedCtrlEnv.size())
        || !env.has_response()) {
        return;
    }

    const auto &resp = env.response();
    const QString reqId = QString::fromStdString(resp.request_id());
    auto it = m_pending.find(reqId);
    if (it == m_pending.end() || it->clientDeviceId != clientDeviceId) {
        return;
    }

    PendingRequest pending = std::move(it.value());
    if (pending.timer) {
        pending.timer->stop();
        pending.timer->deleteLater();
    }
    m_pending.erase(it);

    QVariantMap stateMap;
    if (resp.has_state()) {
        const auto &st = resp.state();
        stateMap.insert(QStringLiteral("mediaVolumePercent"), st.media_volume_percent());
        stateMap.insert(QStringLiteral("ringVolumePercent"), st.ring_volume_percent());
        stateMap.insert(QStringLiteral("dndEnabled"), st.dnd_enabled());
        stateMap.insert(QStringLiteral("dndPermissionGranted"), st.dnd_permission_granted());
        stateMap.insert(QStringLiteral("flashlightSupported"), st.flashlight_supported());
        stateMap.insert(QStringLiteral("flashlightEnabled"), st.flashlight_enabled());
        stateMap.insert(QStringLiteral("batterySaverEnabled"), st.battery_saver_enabled());
        stateMap.insert(QStringLiteral("ringingActive"), st.ringing_active());
        stateMap.insert(QStringLiteral("locationAvailable"), st.location_available());
        if (st.location_available()) {
            stateMap.insert(QStringLiteral("latitude"), st.latitude());
            stateMap.insert(QStringLiteral("longitude"), st.longitude());
            stateMap.insert(QStringLiteral("locationAccuracyMeters"), st.location_accuracy_meters());
            stateMap.insert(QStringLiteral("locationTimestampEpochMs"),
                            static_cast<qint64>(st.location_timestamp_epoch_ms()));
        }
        m_lastStateByDevice.insert(pending.deviceId, stateMap);
        emit controlStateUpdated(pending.deviceId, stateMap);
    }

    RemoteControlResult res{
        pending.deviceId,
        actionNameFromProto(static_cast<int>(resp.action())),
        resp.accepted(),
        resp.requires_user_confirmation_on_device(),
        statusCodeNameFromProto(static_cast<int>(resp.status_code())),
        QString::fromStdString(resp.message()),
        stateMap
    };
    if (pending.callback) {
        pending.callback(res);
    }
    emit controlCompleted(pending.deviceId, res);
}

} // namespace zethropol::devicecenter

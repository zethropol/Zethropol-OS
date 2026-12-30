#include "PhoneRelayEngine.h"

#include <QCryptographicHash>

#include <QCoreApplication>
#include <QDateTime>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUuid>

namespace zethropol::phonebridge {

namespace {

QString formatPingMessage(const RelayNotification &n)
{
    const QString title = n.title.trimmed();
    const QString body = n.body.trimmed();
    if (body.isEmpty()) {
        return title;
    }
    if (title.isEmpty()) {
        return body;
    }
    return QStringLiteral("%1: %2").arg(title, body);
}

QStringList candidateDeviceKeywords(const DeviceProfile &profile)
{
    QStringList tokens;
    const QString disp = profile.displayName.trimmed().toLower();
    if (!disp.isEmpty()) {
        tokens.append(disp);
        // Extract primary model name before '(' e.g. "samsung a04s"
        const int parenIdx = disp.indexOf(QLatin1Char('('));
        if (parenIdx > 0) {
            const QString base = disp.left(parenIdx).trimmed();
            if (!base.isEmpty()) tokens.append(base);
            const QString inside = disp.mid(parenIdx + 1).remove(QLatin1Char(')')).trimmed();
            if (!inside.isEmpty()) {
                tokens.append(inside);
                const int slashIdx = inside.indexOf(QLatin1Char('/'));
                if (slashIdx > 0) {
                    tokens.append(inside.left(slashIdx).trimmed());
                }
            }
        }
    }
    const QString devId = profile.deviceId.trimmed().toLower();
    if (!devId.isEmpty()) {
        tokens.append(devId);
    }
    tokens.append(QStringLiteral("a04s"));
    tokens.append(QStringLiteral("sm-a047f"));
    tokens.removeDuplicates();
    return tokens;
}

} // namespace

QList<KdeConnectDeviceInfo> ProcessKdeConnectExecutor::parseAvailableOutput(const QString &stdoutText)
{
    QList<KdeConnectDeviceInfo> devices;
    static const QRegularExpression verboseRe(QStringLiteral("^\\s*-\\s+(.+?):\\s+([A-Za-z0-9_:-]+)\\s+\\("));

    const QStringList lines = stdoutText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty()) {
            continue;
        }
        // Format 1: verbose `kdeconnect-cli -a` -> "- Samsung A04S: abc123def456 (paired and reachable)"
        const QRegularExpressionMatch m = verboseRe.match(line);
        if (m.hasMatch()) {
            KdeConnectDeviceInfo info;
            info.name = m.captured(1).trimmed();
            info.id = m.captured(2).trimmed();
            if (!info.id.isEmpty()) {
                devices.append(info);
            }
            continue;
        }
        // Format 2: `kdeconnect-cli -a --id-name-only` -> "<id> <name>"
        const int firstSpace = line.indexOf(QLatin1Char(' '));
        if (firstSpace > 0) {
            const QString id = line.left(firstSpace).trimmed();
            const QString name = line.mid(firstSpace + 1).trimmed();
            if (!id.isEmpty() && !id.startsWith(QLatin1Char('-')) && id.compare(QStringLiteral("0"), Qt::CaseInsensitive) != 0) {
                devices.append(KdeConnectDeviceInfo{id, name});
            }
        }
    }
    return devices;
}

bool ProcessKdeConnectExecutor::listAvailableDevices(QList<KdeConnectDeviceInfo> *outDevices, QString *errorOut) const
{
    if (outDevices) {
        outDevices->clear();
    }
    const QString cli = QStandardPaths::findExecutable(QStringLiteral("kdeconnect-cli"));
    if (cli.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("kdeconnect-cli sistemde bulunamadı.");
        return false;
    }

    QProcess proc;
    proc.start(cli, {QStringLiteral("-a"), QStringLiteral("--id-name-only")});
    if (!proc.waitForFinished(4000)) {
        proc.kill();
        if (errorOut) *errorOut = QStringLiteral("kdeconnect-cli -a zaman aşımına uğradı.");
        return false;
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        if (errorOut) {
            const QString stderrText = QString::fromUtf8(proc.readAllStandardError()).trimmed();
            *errorOut = stderrText.isEmpty()
                ? QStringLiteral("kdeconnect-cli -a başarısız oldu (kod=%1).").arg(proc.exitCode())
                : stderrText;
        }
        return false;
    }

    const QString stdoutText = QString::fromUtf8(proc.readAllStandardOutput());
    const QList<KdeConnectDeviceInfo> parsed = parseAvailableOutput(stdoutText);
    if (outDevices) {
        *outDevices = parsed;
    }
    return true;
}

KdeConnectExecResult ProcessKdeConnectExecutor::sendPingMessage(const QString &deviceId, const QString &message) const
{
    KdeConnectExecResult res;
    const QString cli = QStandardPaths::findExecutable(QStringLiteral("kdeconnect-cli"));
    if (cli.isEmpty()) {
        res.detail = QStringLiteral("kdeconnect-cli sistemde bulunamadı.");
        return res;
    }
    if (deviceId.trimmed().isEmpty()) {
        res.detail = QStringLiteral("KDE Connect cihaz kimliği boş.");
        return res;
    }

    QProcess proc;
    proc.start(cli, {QStringLiteral("-d"), deviceId.trimmed(), QStringLiteral("--ping-msg"), message});
    if (!proc.waitForFinished(5000)) {
        proc.kill();
        res.detail = QStringLiteral("kdeconnect-cli --ping-msg zaman aşımına uğradı.");
        return res;
    }
    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        const QString err = QString::fromUtf8(proc.readAllStandardError()).trimmed();
        res.detail = err.isEmpty()
            ? QStringLiteral("kdeconnect-cli --ping-msg başarısız oldu (kod=%1).").arg(proc.exitCode())
            : err;
        return res;
    }

    res.ok = true;
    res.detail = QStringLiteral("KDE Connect üzerinden iletildi (cihaz=%1).").arg(deviceId.trimmed());
    return res;
}

WebhookExecResult QtNetworkWebhookExecutor::probe(const QString &urlStr) const
{
    WebhookExecResult res;
    const EndpointValidationResult val = validateWebhookEndpoint(urlStr);
    if (!val.valid) {
        res.detail = val.reason;
        return res;
    }

    QNetworkAccessManager nam;
    QNetworkRequest req(QUrl(val.normalizedEndpoint));
    req.setTransferTimeout(3000);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("zethropol-phone-bridge/0.1.0"));

    QNetworkReply *reply = nam.head(req);
    QEventLoop loop;
    QTimer timeoutTimer;
    timeoutTimer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeoutTimer.start(3500);
    loop.exec();

    if (!reply->isFinished()) {
        reply->abort();
        reply->deleteLater();
        res.detail = QStringLiteral("Webhook bağlantı yoklaması zaman aşımına uğradı.");
        return res;
    }

    res.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError && res.httpStatus >= 200 && res.httpStatus < 400) {
        res.ok = true;
        res.detail = QStringLiteral("Webhook erişilebilir (HTTP %1).").arg(res.httpStatus);
    } else if (res.httpStatus == 405) {
        // Many webhook endpoints reject HEAD with 405 Method Not Allowed while accepting POST.
        res.ok = true;
        res.detail = QStringLiteral("Webhook sunucusu yanıt verdi (HTTP 405; POST hazır).");
    } else {
        res.detail = QStringLiteral("Webhook erişilemiyor: %1").arg(reply->errorString());
    }
    reply->deleteLater();
    return res;
}

WebhookExecResult QtNetworkWebhookExecutor::postNotification(const QString &urlStr,
                                                             const DeviceProfile &profile,
                                                             const RelayNotification &notification) const
{
    WebhookExecResult res;
    const EndpointValidationResult val = validateWebhookEndpoint(urlStr);
    if (!val.valid) {
        res.detail = val.reason;
        return res;
    }

    QNetworkAccessManager nam;
    QNetworkRequest req(QUrl(val.normalizedEndpoint));
    req.setTransferTimeout(4500);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("zethropol-phone-bridge/0.1.0"));
    req.setRawHeader("Title", notification.title.toUtf8());
    req.setRawHeader("X-Zethropol-Device", profile.displayName.toUtf8());
    req.setRawHeader("X-Zethropol-Category", categoryToString(notification.category).toUtf8());
    req.setRawHeader("X-Zethropol-Severity", severityToString(notification.severity).toUtf8());

    const QJsonObject bodyObj{
        {QStringLiteral("id"), notification.id},
        {QStringLiteral("title"), notification.title},
        {QStringLiteral("body"), notification.body},
        {QStringLiteral("message"), formatPingMessage(notification)},
        {QStringLiteral("sourceService"), notification.sourceService},
        {QStringLiteral("device"), profile.displayName},
        {QStringLiteral("category"), categoryToString(notification.category)},
        {QStringLiteral("severity"), severityToString(notification.severity)},
        {QStringLiteral("createdAtUtc"), notification.createdAtUtc.toUTC().toString(Qt::ISODateWithMs)}
    };
    const QByteArray payload = QJsonDocument(bodyObj).toJson(QJsonDocument::Compact);

    QNetworkReply *reply = nam.post(req, payload);
    QEventLoop loop;
    QTimer timeoutTimer;
    timeoutTimer.setSingleShot(true);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeoutTimer.start(5000);
    loop.exec();

    if (!reply->isFinished()) {
        reply->abort();
        reply->deleteLater();
        res.detail = QStringLiteral("Webhook POST zaman aşımına uğradı.");
        return res;
    }

    res.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError && res.httpStatus >= 200 && res.httpStatus < 300) {
        res.ok = true;
        res.detail = QStringLiteral("Mobil veri HTTP/webhook ile iletildi (HTTP %1).").arg(res.httpStatus);
    } else {
        res.detail = QStringLiteral("Webhook hatası (HTTP %1): %2").arg(res.httpStatus).arg(reply->errorString());
    }
    reply->deleteLater();
    return res;
}

SystemRelayTransport::SystemRelayTransport(bool allowLiveNetwork,
                                           std::shared_ptr<IKdeConnectExecutor> kdeExecutor,
                                           std::shared_ptr<IWebhookExecutor> webhookExecutor,
                                           std::shared_ptr<IZethropolAgentRelayExecutor> agentExecutor)
    : m_allowLiveNetwork(allowLiveNetwork)
    , m_kdeExecutor(kdeExecutor ? std::move(kdeExecutor) : std::make_shared<ProcessKdeConnectExecutor>())
    , m_webhookExecutor(webhookExecutor ? std::move(webhookExecutor) : std::make_shared<QtNetworkWebhookExecutor>())
    , m_agentExecutor(std::move(agentExecutor))
{
}

KdeConnectDeviceInfo SystemRelayTransport::resolveTargetDevice(const DeviceProfile &profile,
                                                               const QList<KdeConnectDeviceInfo> &availableDevices)
{
    const QString configuredId = profile.kdeConnectDeviceId.trimmed();
    if (!configuredId.isEmpty()) {
        for (const KdeConnectDeviceInfo &dev : availableDevices) {
            if (dev.id.compare(configuredId, Qt::CaseInsensitive) == 0) {
                return dev;
            }
        }
        return {};
    }

    const QStringList keywords = candidateDeviceKeywords(profile);
    for (const KdeConnectDeviceInfo &dev : availableDevices) {
        const QString nameLower = dev.name.trimmed().toLower();
        for (const QString &kw : keywords) {
            if (!kw.isEmpty() && nameLower.contains(kw)) {
                return dev;
            }
        }
    }
    return {};
}

TransportProbeResult SystemRelayTransport::probe(const DeviceProfile &profile) const
{
    TransportProbeResult res;
    const EndpointValidationResult webhookVal = validateWebhookEndpoint(profile.webhookEndpoint);

    if (!m_allowLiveNetwork) {
        res.reachable = false;
        res.activeTransport = webhookVal.valid ? TransportKind::Webhook : TransportKind::LocalKdeConnect;
        res.endpoint = webhookVal.valid ? webhookVal.normalizedEndpoint : profile.tailscaleEndpoint;
        res.detail = QStringLiteral("İzole/çevrimdışı mod: dış KDE Connect veya webhook çağrısı yapılmadı.");
        return res;
    }

    QStringList errors;

    // Stage 3: Prefer Zethropol Android Agent when configured and available (Auto or explicit ZethropolAgent)
    const bool tryAgent = m_agentExecutor
        && !profile.agentDeviceId.trimmed().isEmpty()
        && (profile.preferredTransport == TransportKind::ZethropolAgent
            || profile.preferredTransport == TransportKind::Auto);
    if (tryAgent) {
        const AgentRelayExecResult agRes = m_agentExecutor->probe(profile.agentDeviceId.trimmed());
        if (agRes.ok) {
            res.reachable = true;
            res.activeTransport = TransportKind::ZethropolAgent;
            res.endpoint = QStringLiteral("zethropol-agent://%1").arg(profile.agentDeviceId.trimmed());
            res.detail = agRes.detail.isEmpty() ? QStringLiteral("Zethropol Android Agent erişilebilir.") : agRes.detail;
            return res;
        }
        errors.append(QStringLiteral("Zethropol Agent: %1").arg(agRes.detail));
    }

    const bool tryKde = (profile.preferredTransport != TransportKind::Webhook
                         && profile.preferredTransport != TransportKind::TailscaleRelay
                         && profile.preferredTransport != TransportKind::ZethropolAgent);
    if (tryKde) {
        QList<KdeConnectDeviceInfo> available;
        QString kdeErr;
        if (m_kdeExecutor->listAvailableDevices(&available, &kdeErr)) {
            const KdeConnectDeviceInfo target = resolveTargetDevice(profile, available);
            if (!target.id.isEmpty()) {
                res.reachable = true;
                res.activeTransport = TransportKind::LocalKdeConnect;
                res.resolvedKdeConnectId = target.id;
                res.endpoint = QStringLiteral("kdeconnect://%1 (%2)").arg(target.id, target.name);
                res.detail = QStringLiteral("KDE Connect cihazı erişilebilir: %1 (%2)").arg(target.name, target.id);
                return res;
            }
            errors.append(QStringLiteral("KDE Connect: '%1' şu an ulaşılabilir aygıtlar arasında değil (%2 aktif aygıt).")
                              .arg(profile.kdeConnectDeviceId.isEmpty() ? profile.displayName : profile.kdeConnectDeviceId)
                              .arg(available.size()));
        } else {
            errors.append(QStringLiteral("KDE Connect: %1").arg(kdeErr));
        }
    }

    const bool tryWebhook = (profile.preferredTransport != TransportKind::LocalKdeConnect);
    if (tryWebhook && webhookVal.valid) {
        const WebhookExecResult whRes = m_webhookExecutor->probe(webhookVal.normalizedEndpoint);
        if (whRes.ok) {
            res.reachable = true;
            res.activeTransport = TransportKind::Webhook;
            res.endpoint = webhookVal.normalizedEndpoint;
            res.detail = whRes.detail;
            return res;
        }
        errors.append(QStringLiteral("Webhook: %1").arg(whRes.detail));
    } else if (tryWebhook && !profile.webhookEndpoint.trimmed().isEmpty()) {
        errors.append(QStringLiteral("Webhook: %1").arg(webhookVal.reason));
    } else if (profile.preferredTransport == TransportKind::Webhook
               || profile.preferredTransport == TransportKind::TailscaleRelay) {
        errors.append(QStringLiteral("Mobil veri HTTP/webhook ucu tanımlı değil."));
    }

    res.reachable = false;
    res.activeTransport = webhookVal.valid ? TransportKind::Webhook : TransportKind::LocalKdeConnect;
    res.endpoint = webhookVal.valid ? webhookVal.normalizedEndpoint : profile.tailscaleEndpoint;
    res.detail = errors.isEmpty()
        ? QStringLiteral("Erişilebilir bildirim kanalı bulunamadı.")
        : errors.join(QStringLiteral(" | "));
    return res;
}

TransportSendResult SystemRelayTransport::deliver(const DeviceProfile &profile, const RelayNotification &notification) const
{
    TransportSendResult res;
    const EndpointValidationResult webhookVal = validateWebhookEndpoint(profile.webhookEndpoint);

    if (!m_allowLiveNetwork) {
        res.delivered = false;
        res.usedTransport = webhookVal.valid ? TransportKind::Webhook : TransportKind::LocalKdeConnect;
        res.detail = QStringLiteral("Çevrimdışı/izole mod; bildirim kuyruğa alındı.");
        return res;
    }

    QStringList errors;

    // Stage 3: Prefer Zethropol Android Agent when configured and available (Auto or explicit ZethropolAgent)
    const bool tryAgent = m_agentExecutor
        && !profile.agentDeviceId.trimmed().isEmpty()
        && (profile.preferredTransport == TransportKind::ZethropolAgent
            || profile.preferredTransport == TransportKind::Auto);
    if (tryAgent) {
        const AgentRelayExecResult agRes = m_agentExecutor->sendNotification(profile.agentDeviceId.trimmed(), notification);
        if (agRes.ok) {
            res.delivered = true;
            res.usedTransport = TransportKind::ZethropolAgent;
            res.detail = agRes.detail.isEmpty() ? QStringLiteral("Zethropol Android Agent üzerinden iletildi.") : agRes.detail;
            return res;
        }
        errors.append(QStringLiteral("Zethropol Agent: %1").arg(agRes.detail));
    }

    const bool tryKde = (profile.preferredTransport != TransportKind::Webhook
                         && profile.preferredTransport != TransportKind::TailscaleRelay
                         && profile.preferredTransport != TransportKind::ZethropolAgent);
    if (tryKde) {
        QList<KdeConnectDeviceInfo> available;
        QString kdeErr;
        if (m_kdeExecutor->listAvailableDevices(&available, &kdeErr)) {
            const KdeConnectDeviceInfo target = resolveTargetDevice(profile, available);
            if (!target.id.isEmpty()) {
                const KdeConnectExecResult pingRes = m_kdeExecutor->sendPingMessage(target.id, formatPingMessage(notification));
                if (pingRes.ok) {
                    res.delivered = true;
                    res.usedTransport = TransportKind::LocalKdeConnect;
                    res.resolvedKdeConnectId = target.id;
                    res.detail = pingRes.detail;
                    return res;
                }
                errors.append(QStringLiteral("KDE Connect: %1").arg(pingRes.detail));
            } else {
                errors.append(QStringLiteral("KDE Connect cihazı ulaşılamaz ('%1' aktif değil).")
                                  .arg(profile.kdeConnectDeviceId.isEmpty() ? profile.displayName : profile.kdeConnectDeviceId));
            }
        } else {
            errors.append(QStringLiteral("KDE Connect: %1").arg(kdeErr));
        }
    }

    const bool tryWebhook = (profile.preferredTransport != TransportKind::LocalKdeConnect);
    if (tryWebhook && webhookVal.valid) {
        const WebhookExecResult whRes = m_webhookExecutor->postNotification(webhookVal.normalizedEndpoint, profile, notification);
        if (whRes.ok) {
            res.delivered = true;
            res.usedTransport = TransportKind::Webhook;
            res.detail = whRes.detail;
            return res;
        }
        errors.append(QStringLiteral("Webhook: %1").arg(whRes.detail));
    } else if (tryWebhook && !profile.webhookEndpoint.trimmed().isEmpty()) {
        errors.append(QStringLiteral("Webhook: %1").arg(webhookVal.reason));
    } else if (profile.preferredTransport == TransportKind::Webhook
               || profile.preferredTransport == TransportKind::TailscaleRelay) {
        errors.append(QStringLiteral("Mobil veri HTTP/webhook ucu tanımlı değil."));
    }

    res.delivered = false;
    res.usedTransport = webhookVal.valid ? TransportKind::Webhook : TransportKind::LocalKdeConnect;
    res.detail = errors.isEmpty()
        ? QStringLiteral("Uygun taşıma kanalı erişilebilir değil.")
        : errors.join(QStringLiteral(" | "));
    return res;
}

PhoneRelayEngine::PhoneRelayEngine(const QString &dataDir, std::shared_ptr<IRelayTransport> transport)
    : m_store(dataDir)
    , m_transport(transport ? std::move(transport) : std::make_shared<SystemRelayTransport>(true))
{
    reload(nullptr);
}

void PhoneRelayEngine::setTransport(std::shared_ptr<IRelayTransport> transport)
{
    if (transport) {
        m_transport = std::move(transport);
    }
}

bool PhoneRelayEngine::reload(QString *errorOut)
{
    BridgePersistedState loaded;
    if (!m_store.load(&loaded, errorOut)) {
        return false;
    }
    m_state = loaded;
    syncActiveDeviceIntoList();
    return true;
}

void PhoneRelayEngine::syncActiveDeviceIntoList()
{
    if (m_state.device.deviceId.trimmed().isEmpty()) {
        m_state.device.deviceId = QStringLiteral("sm-a047f-ds");
    }
    m_state.device.passiveOnly = true;
    m_state.activeDeviceId = m_state.device.deviceId;
    for (DeviceProfile &dp : m_state.devices) {
        if (dp.deviceId == m_state.device.deviceId) {
            dp = m_state.device;
            return;
        }
    }
    m_state.devices.append(m_state.device);
}

const DeviceProfile *PhoneRelayEngine::findDeviceProfile(const QString &deviceId) const
{
    const QString target = deviceId.trimmed();
    if (target.isEmpty()) {
        return &m_state.device;
    }
    for (const DeviceProfile &dp : m_state.devices) {
        if (dp.deviceId == target) {
            return &dp;
        }
    }
    return nullptr;
}

bool PhoneRelayEngine::persist(QString *errorOut)
{
    syncActiveDeviceIntoList();
    return m_store.save(m_state, errorOut);
}

void PhoneRelayEngine::appendHistory(const RelayNotification &item)
{
    m_state.history.prepend(item);
    constexpr int kMaxHistory = 200;
    while (m_state.history.size() > kMaxHistory) {
        m_state.history.removeLast();
    }
}

bool PhoneRelayEngine::updateEndpoints(const QString &tailscaleEndpoint,
                                       const QString &localLanEndpoint,
                                       TransportKind preferredTransport,
                                       QString *errorOut)
{
    const QString tsTrim = tailscaleEndpoint.trimmed();
    const QString lanTrim = localLanEndpoint.trimmed();

    if (!tsTrim.isEmpty()) {
        const EndpointValidationResult tsRes = validateRelayEndpoint(tsTrim);
        if (!tsRes.valid || !tsRes.isTailscale) {
            if (errorOut) {
                *errorOut = tsRes.valid
                    ? QStringLiteral("Tailscale uç noktası Tailscale ağına (100.64.0.0/10, fd7a:115c:a1e0::/48 veya *.ts.net) ait olmalıdır.")
                    : tsRes.reason;
            }
            return false;
        }
        m_state.device.tailscaleEndpoint = tsRes.normalizedEndpoint;
    }

    if (!lanTrim.isEmpty()) {
        const EndpointValidationResult lanRes = validateRelayEndpoint(lanTrim);
        if (!lanRes.valid || !lanRes.isLocalLan) {
            if (errorOut) {
                *errorOut = lanRes.valid
                    ? QStringLiteral("Yerel LAN uç noktası özel LAN aralığında olmalıdır (192.168.x.x, 10.x.x.x, 172.16-31.x.x).")
                    : lanRes.reason;
            }
            return false;
        }
        m_state.device.localLanEndpoint = lanRes.normalizedEndpoint;
    }

    m_state.device.preferredTransport = preferredTransport;
    return persist(errorOut);
}

bool PhoneRelayEngine::updateWebhookEndpoint(const QString &webhookUrl, QString *errorOut)
{
    const QString trimmed = webhookUrl.trimmed();
    if (trimmed.isEmpty()) {
        m_state.device.webhookEndpoint.clear();
        return persist(errorOut);
    }

    const EndpointValidationResult res = validateWebhookEndpoint(trimmed);
    if (!res.valid) {
        if (errorOut) *errorOut = res.reason;
        return false;
    }
    m_state.device.webhookEndpoint = res.normalizedEndpoint;
    return persist(errorOut);
}

bool PhoneRelayEngine::updateKdeConnectDeviceId(const QString &kdeDeviceId, QString *errorOut)
{
    m_state.device.kdeConnectDeviceId = kdeDeviceId.trimmed();
    return persist(errorOut);
}

bool PhoneRelayEngine::updateFilterPolicy(const RelayFilterPolicy &policy, QString *errorOut)
{
    m_state.filterPolicy = policy;
    m_state.filterPolicy.maxQueueSize = qBound(10, m_state.filterPolicy.maxQueueSize, 2000);
    return persist(errorOut);
}

bool PhoneRelayEngine::pairDevice(const QString &tailscaleEndpoint,
                                  const QString &kdeConnectDeviceId,
                                  QString *pairingCodeOut,
                                  QString *errorOut)
{
    const QString tsTarget = tailscaleEndpoint.trimmed().isEmpty()
        ? m_state.device.tailscaleEndpoint
        : tailscaleEndpoint.trimmed();

    const EndpointValidationResult tsRes = validateRelayEndpoint(tsTarget);
    if (!tsRes.valid || !tsRes.isTailscale) {
        if (errorOut) {
            *errorOut = tsRes.valid
                ? QStringLiteral("Eşleştirme için geçerli bir Tailscale uç noktası gereklidir.")
                : tsRes.reason;
        }
        return false;
    }

    const quint32 codeNum = QRandomGenerator::system()->bounded(100000u, 999999u);
    const QString code = QString::number(codeNum);

    m_state.device.tailscaleEndpoint = tsRes.normalizedEndpoint;
    if (!kdeConnectDeviceId.trimmed().isEmpty()) {
        m_state.device.kdeConnectDeviceId = kdeConnectDeviceId.trimmed();
    }
    m_state.device.passiveOnly = true;
    m_state.device.paired = true;
    m_state.device.pairingCode = code;
    m_state.device.pairedAtUtc = QDateTime::currentDateTimeUtc();

    if (!persist(errorOut)) {
        return false;
    }
    if (pairingCodeOut) {
        *pairingCodeOut = code;
    }
    return true;
}

bool PhoneRelayEngine::unpairDevice(QString *errorOut)
{
    m_state.device.paired = false;
    m_state.device.pairingCode.clear();
    m_state.device.pairedAtUtc = QDateTime();
    return persist(errorOut);
}

bool PhoneRelayEngine::addOrUpdateDeviceProfile(const DeviceProfile &profile, QString *errorOut)
{
    DeviceProfile clean = profile;
    clean.deviceId = clean.deviceId.trimmed();
    clean.displayName = clean.displayName.trimmed();
    clean.passiveOnly = true; // Passive-only boundary always enforced
    if (clean.deviceId.isEmpty() || clean.displayName.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Cihaz kimliği ve görünen ad boş olamaz.");
        return false;
    }
    if (!clean.tailscaleEndpoint.trimmed().isEmpty()) {
        const EndpointValidationResult tsRes = validateRelayEndpoint(clean.tailscaleEndpoint);
        if (!tsRes.valid || !tsRes.isTailscale) {
            if (errorOut) *errorOut = tsRes.valid ? QStringLiteral("Geçersiz Tailscale uç noktası.") : tsRes.reason;
            return false;
        }
        clean.tailscaleEndpoint = tsRes.normalizedEndpoint;
    }
    if (!clean.localLanEndpoint.trimmed().isEmpty()) {
        const EndpointValidationResult lanRes = validateRelayEndpoint(clean.localLanEndpoint);
        if (!lanRes.valid || !lanRes.isLocalLan) {
            if (errorOut) *errorOut = lanRes.valid ? QStringLiteral("Geçersiz yerel LAN uç noktası.") : lanRes.reason;
            return false;
        }
        clean.localLanEndpoint = lanRes.normalizedEndpoint;
    }
    if (!clean.webhookEndpoint.trimmed().isEmpty()) {
        const EndpointValidationResult whRes = validateWebhookEndpoint(clean.webhookEndpoint);
        if (!whRes.valid) {
            if (errorOut) *errorOut = whRes.reason;
            return false;
        }
        clean.webhookEndpoint = whRes.normalizedEndpoint;
    }

    syncActiveDeviceIntoList();
    bool updated = false;
    for (DeviceProfile &dp : m_state.devices) {
        if (dp.deviceId == clean.deviceId) {
            dp = clean;
            updated = true;
            break;
        }
    }
    if (!updated) {
        m_state.devices.append(clean);
    }
    if (m_state.device.deviceId == clean.deviceId) {
        m_state.device = clean;
    }
    return persist(errorOut);
}

bool PhoneRelayEngine::removeDeviceProfile(const QString &deviceId, QString *errorOut)
{
    syncActiveDeviceIntoList();
    const QString target = deviceId.trimmed();
    if (m_state.devices.size() <= 1) {
        if (errorOut) *errorOut = QStringLiteral("Son kalan cihaz profili silinemez.");
        return false;
    }
    int idx = -1;
    for (int i = 0; i < m_state.devices.size(); ++i) {
        if (m_state.devices[i].deviceId == target) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        if (errorOut) *errorOut = QStringLiteral("Cihaz profili bulunamadı: %1").arg(target);
        return false;
    }
    m_state.devices.removeAt(idx);
    if (m_state.device.deviceId == target) {
        m_state.device = m_state.devices.first();
        m_state.activeDeviceId = m_state.device.deviceId;
    }
    return persist(errorOut);
}

bool PhoneRelayEngine::setActiveDevice(const QString &deviceId, QString *errorOut)
{
    syncActiveDeviceIntoList();
    const QString target = deviceId.trimmed();
    for (const DeviceProfile &dp : m_state.devices) {
        if (dp.deviceId == target) {
            m_state.device = dp;
            m_state.activeDeviceId = dp.deviceId;
            return persist(errorOut);
        }
    }
    if (errorOut) *errorOut = QStringLiteral("Cihaz profili bulunamadı: %1").arg(target);
    return false;
}

bool PhoneRelayEngine::setDeviceEnabled(const QString &deviceId, bool enabled, QString *errorOut)
{
    syncActiveDeviceIntoList();
    const QString target = deviceId.trimmed();
    for (DeviceProfile &dp : m_state.devices) {
        if (dp.deviceId == target) {
            dp.enabled = enabled;
            if (m_state.device.deviceId == target) {
                m_state.device.enabled = enabled;
            }
            return persist(errorOut);
        }
    }
    if (errorOut) *errorOut = QStringLiteral("Cihaz profili bulunamadı: %1").arg(target);
    return false;
}

QList<RelayNotification> PhoneRelayEngine::sendNotificationToAllEnabled(const QString &title,
                                                                        const QString &body,
                                                                        EventCategory category,
                                                                        EventSeverity severity,
                                                                        const QString &sourceService,
                                                                        QString *errorOut)
{
    syncActiveDeviceIntoList();
    QList<RelayNotification> results;
    const QString prevActiveId = m_state.device.deviceId;

    // Collect enabled & paired device IDs first so switching active device doesn't invalidate references
    QStringList targetIds;
    for (const DeviceProfile &dp : m_state.devices) {
        if (dp.enabled && dp.paired) {
            targetIds.append(dp.deviceId);
        }
    }
    for (const QString &id : targetIds) {
        for (const DeviceProfile &dp : m_state.devices) {
            if (dp.deviceId == id) {
                m_state.device = dp;
                m_state.activeDeviceId = dp.deviceId;
                break;
            }
        }
        // Bypass cross-device dedup collision by scoping dedup key per device inside fan-out
        m_recentDedup.clear();
        RelayNotification res = sendNotification(title, body, category, severity, sourceService, errorOut);
        res.targetDeviceId = id;
        if (!m_state.history.isEmpty() && m_state.history.first().id == res.id) {
            m_state.history.first().targetDeviceId = id;
        }
        for (RelayNotification &qItem : m_state.queue) {
            if (qItem.id == res.id) {
                qItem.targetDeviceId = id;
                break;
            }
        }
        results.append(res);
    }

    // Restore original active device
    for (const DeviceProfile &dp : m_state.devices) {
        if (dp.deviceId == prevActiveId) {
            m_state.device = dp;
            m_state.activeDeviceId = dp.deviceId;
            break;
        }
    }
    persist(errorOut);
    return results;
}

FilterDecision PhoneRelayEngine::evaluateFilter(EventCategory category, EventSeverity severity) const
{
    const RelayFilterPolicy &p = m_state.filterPolicy;

    if (category == EventCategory::DesktopControl && (p.blockDesktopControl || m_state.device.passiveOnly)) {
        return {false, QStringLiteral("Pasif köprü politikası: Masaüstü kontrol komutları telefon üzerinden engellenir; tam uzak kontrol için Lenovo G50-80 veya ASUS D515DA (Tailscale + RustDesk) kullanın.")};
    }
    if (category == EventCategory::Noise && p.dropNoise) {
        return {false, QStringLiteral("Düşük öncelikli gürültü/telemetri olayı filtrelendi.")};
    }
    if (category == EventCategory::SystemEvent && !p.allowSystemEvents) {
        return {false, QStringLiteral("Sistem olayları filtresi kapalı.")};
    }
    if (category == EventCategory::ServiceAlert && !p.allowServiceAlerts) {
        return {false, QStringLiteral("Servis uyarıları filtresi kapalı.")};
    }
    if (category == EventCategory::TaskComplete && !p.allowTaskComplete) {
        return {false, QStringLiteral("Görev tamamlanma bildirimleri filtresi kapalı.")};
    }
    if (category == EventCategory::RemoteHandoff && !p.allowRemoteHandoff) {
        return {false, QStringLiteral("Uzaktan erişim aracı bildirimleri filtresi kapalı.")};
    }
    if (static_cast<int>(severity) < static_cast<int>(p.minimumSeverity)) {
        return {false, QStringLiteral("Önem derecesi (%1) minimum eşiğin (%2) altında.")
                           .arg(severityToString(severity), severityToString(p.minimumSeverity))};
    }
    return {true, QStringLiteral("Pasif bildirim filtresinden geçti.")};
}

bool PhoneRelayEngine::isWithinQuietHours(const RelayFilterPolicy &policy, const QTime &timeUtc)
{
    if (!policy.quietHoursEnabled || !timeUtc.isValid()) {
        return false;
    }
    const int hour = timeUtc.hour();
    const int start = qBound(0, policy.quietStartHour, 23);
    const int end = qBound(0, policy.quietEndHour, 23);
    if (start == end) {
        return false;
    }
    if (start < end) {
        return hour >= start && hour < end;
    }
    return hour >= start || hour < end;
}

QString PhoneRelayEngine::sanitizeSensitiveBody(const QString &body, bool maskEnabled)
{
    if (!maskEnabled || body.trimmed().isEmpty()) {
        return body.trimmed();
    }
    QString out = body.trimmed();
    static const QRegularExpression kSensitiveKeywordRx(
        QStringLiteral("(otp|2fa|doğrulama\\s*kodu|dogrulama\\s*kodu|parola|şifre|sifre|password|passcode|pin\\s*kodu|access\\s*token)"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kDigitCodeRx(QStringLiteral("\\b\\d{6,8}\\b"));

    if (kSensitiveKeywordRx.match(out).hasMatch()) {
        return QStringLiteral("[Hassas içerik gizlendi]");
    }
    out.replace(kDigitCodeRx, QStringLiteral("******"));
    return out;
}

RelayNotification PhoneRelayEngine::sendNotification(const QString &title,
                                                     const QString &body,
                                                     EventCategory category,
                                                     EventSeverity severity,
                                                     const QString &sourceService,
                                                     QString *errorOut)
{
    RelayNotification n;
    n.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    n.title = title.trimmed().isEmpty() ? QStringLiteral("Zethropol Bildirimi") : title.trimmed();
    n.body = sanitizeSensitiveBody(body, m_state.filterPolicy.maskSensitiveContent);
    n.sourceService = sourceService.trimmed().isEmpty() ? m_state.device.sourceHost : sourceService.trimmed();
    n.category = category;
    n.severity = severity;
    const QDateTime nowUtc = currentUtc();
    n.createdAtUtc = nowUtc;

    for (const QString &blocked : m_state.filterPolicy.blockedSourceApps) {
        if (!blocked.trimmed().isEmpty()
            && n.sourceService.compare(blocked.trimmed(), Qt::CaseInsensitive) == 0) {
            n.status = DeliveryStatus::Filtered;
            n.statusDetail = QStringLiteral("Kaynak uygulama engelleme listesinde: %1").arg(n.sourceService);
            appendHistory(n);
            persist(errorOut);
            return n;
        }
    }

    if (severity != EventSeverity::Critical && isWithinQuietHours(m_state.filterPolicy, nowUtc.time())) {
        n.status = DeliveryStatus::Filtered;
        n.statusDetail = QStringLiteral("Sessiz saatler (%1:00–%2:00) nedeniyle filtrelendi.")
                             .arg(m_state.filterPolicy.quietStartHour, 2, 10, QLatin1Char('0'))
                             .arg(m_state.filterPolicy.quietEndHour, 2, 10, QLatin1Char('0'));
        appendHistory(n);
        persist(errorOut);
        return n;
    }

    const FilterDecision decision = evaluateFilter(category, severity);
    if (!decision.allowed) {
        n.status = DeliveryStatus::Filtered;
        n.statusDetail = decision.reason;
        appendHistory(n);
        persist(errorOut);
        return n;
    }

    if (!m_state.device.paired) {
        n.status = DeliveryStatus::Queued;
        n.statusDetail = QStringLiteral("Cihaz eşleştirilmediği için çevrimdışı kuyruğa alındı.");
        if (!enqueueWithPriority(n)) {
            n.status = DeliveryStatus::Filtered;
            n.statusDetail = QStringLiteral("Kuyruk dolu; daha yüksek öncelikli bildirimler korundu.");
            appendHistory(n);
        }
        persist(errorOut);
        return n;
    }

    n.attempts = 1;
    const TransportSendResult sendRes = m_transport->deliver(m_state.device, n);
    n.transportUsed = sendRes.usedTransport;
    if (sendRes.delivered) {
        n.status = DeliveryStatus::Delivered;
        n.deliveredAtUtc = nowUtc;
        n.statusDetail = sendRes.detail;
        m_state.device.lastSeenUtc = n.deliveredAtUtc;
        if (m_state.device.kdeConnectDeviceId.isEmpty() && !sendRes.resolvedKdeConnectId.isEmpty()) {
            m_state.device.kdeConnectDeviceId = sendRes.resolvedKdeConnectId;
        }
        appendHistory(n);
    } else {
        n.status = DeliveryStatus::Queued;
        n.statusDetail = QStringLiteral("Çevrimdışı kuyruğa alındı: %1").arg(sendRes.detail);
        if (!enqueueWithPriority(n)) {
            n.status = DeliveryStatus::Filtered;
            n.statusDetail = QStringLiteral("Kuyruk dolu; daha yüksek öncelikli bildirimler korundu.");
            appendHistory(n);
        }
    }

    persist(errorOut);
    return n;
}

RelayNotification PhoneRelayEngine::ingestDesktopNotification(const DesktopNotificationEvent &event,
                                                              QString *errorOut)
{
    const QString sourceApp = event.appName.trimmed().isEmpty()
        ? QStringLiteral("desktop")
        : event.appName.trimmed();
    const QDateTime nowUtc = currentUtc();

    if (DesktopNotificationListener::isLoopBlockedSource(sourceApp)) {
        RelayNotification blocked;
        blocked.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        blocked.title = event.summary.trimmed().isEmpty() ? sourceApp : event.summary.trimmed();
        blocked.body = event.body.trimmed();
        blocked.sourceService = sourceApp;
        blocked.category = EventCategory::Noise;
        blocked.severity = EventSeverity::Low;
        blocked.status = DeliveryStatus::Filtered;
        blocked.statusDetail = QStringLiteral("Bildirim döngüsü koruması: '%1' kaynaklı bildirim engellendi.").arg(sourceApp);
        blocked.createdAtUtc = nowUtc;
        appendHistory(blocked);
        persist(errorOut);
        return blocked;
    }

    // 30-second deduplication keyed on (sourceApp, summary, body) so identical content
    // from different applications is preserved while rapid duplicates are suppressed.
    pruneRecentDedup(nowUtc);
    const QByteArray dedupMaterial = QStringLiteral("%1\x1f%2\x1f%3")
                                         .arg(sourceApp.toLower(), event.summary.trimmed(), event.body.trimmed())
                                         .toUtf8();
    const QString dedupKey = QString::fromLatin1(
        QCryptographicHash::hash(dedupMaterial, QCryptographicHash::Sha256).toHex());
    const auto dedupIt = m_recentDedup.constFind(dedupKey);
    if (dedupIt != m_recentDedup.constEnd() && dedupIt.value().secsTo(nowUtc) < kDedupWindowSeconds) {
        RelayNotification dup;
        dup.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        dup.title = event.summary.trimmed().isEmpty()
            ? sourceApp
            : QStringLiteral("[%1] %2").arg(sourceApp, event.summary.trimmed());
        dup.body = event.body.trimmed();
        dup.sourceService = sourceApp;
        dup.category = DesktopNotificationListener::classifyCategory(event);
        dup.severity = DesktopNotificationListener::classifySeverity(event, dup.category);
        dup.status = DeliveryStatus::Filtered;
        dup.statusDetail = QStringLiteral("Yinelenen bildirim (%1 sn pencere) engellendi.").arg(kDedupWindowSeconds);
        dup.createdAtUtc = nowUtc;
        appendHistory(dup);
        persist(errorOut);
        return dup;
    }
    m_recentDedup.insert(dedupKey, nowUtc);

    const EventCategory cat = DesktopNotificationListener::classifyCategory(event);
    const EventSeverity sev = DesktopNotificationListener::classifySeverity(event, cat);
    const QString title = event.summary.trimmed().isEmpty()
        ? sourceApp
        : QStringLiteral("[%1] %2").arg(sourceApp, event.summary.trimmed());

    return sendNotification(title, event.body, cat, sev, sourceApp, errorOut);
}

RelayNotification PhoneRelayEngine::ingestZciSecurityAlert(const QString &severity,
                                                           const QString &code,
                                                           const QString &agentId,
                                                           const QString &summary,
                                                           QString *errorOut)
{
    DesktopNotificationEvent ev;
    ev.appName = QStringLiteral("Zethropol ZCI Daemon");
    ev.summary = QStringLiteral("ZCI Güvenlik Uyarısı [%1]").arg(code.trimmed().isEmpty() ? QStringLiteral("alert") : code.trimmed());
    ev.body = QStringLiteral("%1: %2").arg(agentId.trimmed().isEmpty() ? QStringLiteral("zci") : agentId.trimmed(), summary.trimmed());
    ev.urgency = (severity.trimmed().compare(QStringLiteral("critical"), Qt::CaseInsensitive) == 0) ? 2 : 1;
    return ingestDesktopNotification(ev, errorOut);
}

int PhoneRelayEngine::flushQueue(QString *errorOut)
{
    if (!m_state.device.paired || m_state.queue.isEmpty()) {
        return 0;
    }

    const QDateTime nowUtc = currentUtc();
    int deliveredNow = 0;
    QList<RelayNotification> remaining;

    for (RelayNotification item : m_state.queue) {
        // 1. TTL check (default 24h)
        if (item.createdAtUtc.isValid() && item.createdAtUtc.secsTo(nowUtc) > kQueueTtlSeconds) {
            item.status = DeliveryStatus::Failed;
            item.statusDetail = QStringLiteral("Kuyruk bekleme süresi (24 saat) dolduğu için düşürüldü.");
            appendHistory(item);
            continue;
        }
        // 2. Max retry cap
        if (item.attempts >= kMaxRetryAttempts) {
            item.status = DeliveryStatus::Failed;
            item.statusDetail = QStringLiteral("Maksimum yeniden deneme sınırına (%1) ulaşıldı.").arg(kMaxRetryAttempts);
            appendHistory(item);
            continue;
        }
        // 3. Exponential backoff wait check
        if (item.nextRetryAtUtc.isValid() && nowUtc < item.nextRetryAtUtc) {
            remaining.append(item);
            continue;
        }

        item.attempts += 1;
        const DeviceProfile *targetProfile = findDeviceProfile(item.targetDeviceId);
        const DeviceProfile &deliveryDevice = targetProfile ? *targetProfile : m_state.device;
        const TransportSendResult sendRes = m_transport->deliver(deliveryDevice, item);
        item.transportUsed = sendRes.usedTransport;
        if (sendRes.delivered) {
            item.status = DeliveryStatus::Delivered;
            item.deliveredAtUtc = nowUtc;
            item.nextRetryAtUtc = QDateTime();
            item.statusDetail = sendRes.detail;
            m_state.device.lastSeenUtc = item.deliveredAtUtc;
            if (m_state.device.kdeConnectDeviceId.isEmpty() && !sendRes.resolvedKdeConnectId.isEmpty()) {
                m_state.device.kdeConnectDeviceId = sendRes.resolvedKdeConnectId;
            }
            appendHistory(item);
            deliveredNow += 1;
        } else if (item.attempts >= kMaxRetryAttempts) {
            item.status = DeliveryStatus::Failed;
            item.statusDetail = QStringLiteral("Maksimum deneme (%1) sonrası başarısız: %2")
                                    .arg(kMaxRetryAttempts)
                                    .arg(sendRes.detail);
            appendHistory(item);
        } else {
            const int backoffSec = computeBackoffSeconds(item.attempts);
            item.status = DeliveryStatus::Queued;
            item.nextRetryAtUtc = nowUtc.addSecs(backoffSec);
            item.statusDetail = QStringLiteral("Beklemede (deneme %1, sonraki=%2 sn): %3")
                                    .arg(item.attempts)
                                    .arg(backoffSec)
                                    .arg(sendRes.detail);
            remaining.append(item);
        }
    }

    m_state.queue = remaining;
    persist(errorOut);
    return deliveredNow;
}

QDateTime PhoneRelayEngine::currentUtc() const
{
    return m_clockFn ? m_clockFn().toUTC() : QDateTime::currentDateTimeUtc();
}

void PhoneRelayEngine::pruneRecentDedup(const QDateTime &nowUtc)
{
    for (auto it = m_recentDedup.begin(); it != m_recentDedup.end();) {
        if (!it.value().isValid() || it.value().secsTo(nowUtc) >= kDedupWindowSeconds) {
            it = m_recentDedup.erase(it);
        } else {
            ++it;
        }
    }
    while (m_recentDedup.size() >= kMaxDedupEntries) {
        auto oldest = m_recentDedup.begin();
        for (auto it = m_recentDedup.begin(); it != m_recentDedup.end(); ++it) {
            if (it.value() < oldest.value()) {
                oldest = it;
            }
        }
        m_recentDedup.erase(oldest);
    }
}

bool PhoneRelayEngine::enqueueWithPriority(const RelayNotification &item)
{
    if (m_state.queue.size() < m_state.filterPolicy.maxQueueSize) {
        m_state.queue.append(item);
        return true;
    }
    int victimIdx = -1;
    for (int i = 0; i < m_state.queue.size(); ++i) {
        if (victimIdx < 0
            || static_cast<int>(m_state.queue[i].severity) < static_cast<int>(m_state.queue[victimIdx].severity)) {
            victimIdx = i;
        }
    }
    if (victimIdx < 0
        || static_cast<int>(item.severity) < static_cast<int>(m_state.queue[victimIdx].severity)) {
        return false;
    }
    m_state.queue.removeAt(victimIdx);
    m_state.queue.append(item);
    return true;
}

int PhoneRelayEngine::computeBackoffSeconds(int attempts)
{
    static constexpr int kSchedule[] = {30, 60, 120, 300, 600};
    const int idx = qBound(0, attempts - 1, 4);
    return kSchedule[idx];
}

RelayTestReport PhoneRelayEngine::testRelay()
{
    RelayTestReport report;
    const EndpointValidationResult tsRes = validateRelayEndpoint(m_state.device.tailscaleEndpoint);
    const EndpointValidationResult lanRes = validateRelayEndpoint(m_state.device.localLanEndpoint);
    const EndpointValidationResult whRes = validateWebhookEndpoint(m_state.device.webhookEndpoint);

    report.tailscaleEndpointValid = tsRes.valid && tsRes.isTailscale;
    report.localLanEndpointValid = lanRes.valid && lanRes.isLocalLan;
    report.webhookEndpointValid = whRes.valid;

    const TransportProbeResult probeRes = m_transport->probe(m_state.device);
    report.reachable = probeRes.reachable;
    report.selectedTransport = probeRes.activeTransport;
    report.resolvedKdeConnectId = probeRes.resolvedKdeConnectId;
    report.ok = probeRes.reachable;

    if (probeRes.reachable) {
        m_state.device.lastSeenUtc = QDateTime::currentDateTimeUtc();
        if (m_state.device.kdeConnectDeviceId.isEmpty() && !probeRes.resolvedKdeConnectId.isEmpty()) {
            m_state.device.kdeConnectDeviceId = probeRes.resolvedKdeConnectId;
        }
        persist(nullptr);
    }

    report.summary = QStringLiteral("Tailscale=%1 | LAN=%2 | Webhook=%3 | Erişim=%4 (%5)")
                         .arg(report.tailscaleEndpointValid ? QStringLiteral("geçerli") : QStringLiteral("geçersiz"),
                              report.localLanEndpointValid ? QStringLiteral("geçerli") : QStringLiteral("geçersiz"),
                              report.webhookEndpointValid ? QStringLiteral("tanımlı") : QStringLiteral("yok"),
                              report.reachable ? QStringLiteral("çevrimiçi") : QStringLiteral("çevrimdışı"),
                              probeRes.detail);
    return report;
}

int PhoneRelayEngine::deliveredCount() const
{
    int count = 0;
    for (const RelayNotification &n : m_state.history) {
        if (n.status == DeliveryStatus::Delivered) {
            ++count;
        }
    }
    return count;
}

int PhoneRelayEngine::filteredCount() const
{
    int count = 0;
    for (const RelayNotification &n : m_state.history) {
        if (n.status == DeliveryStatus::Filtered) {
            ++count;
        }
    }
    return count;
}

int PhoneRelayEngine::queuedCount() const
{
    return m_state.queue.size();
}

} // namespace zethropol::phonebridge

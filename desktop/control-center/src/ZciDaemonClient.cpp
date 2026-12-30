#include "ZciDaemonClient.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>

namespace {
constexpr auto kZciDaemonBus = "org.zethropol.ZciDaemon";
constexpr auto kZciDaemonPath = "/org/zethropol/ZciDaemon";
constexpr auto kZciDaemonIface = "org.zethropol.ZciDaemon.v1";

QVariantMap unwrapDbusMap(const QVariant &v)
{
    if (v.canConvert<QVariantMap>()) {
        return v.toMap();
    }
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        QVariantMap map;
        arg >> map;
        return map;
    }
    return {};
}

QStringList unwrapStringList(const QVariant &v)
{
    if (v.canConvert<QStringList>()) {
        return v.toStringList();
    }
    if (v.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = v.value<QDBusArgument>();
        QStringList list;
        arg >> list;
        return list;
    }
    return {};
}
} // namespace

ZciDaemonClient::ZciDaemonClient(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    if (bus.isConnected()) {
        bus.connect(QString::fromLatin1(kZciDaemonBus),
                    QString::fromLatin1(kZciDaemonPath),
                    QString::fromLatin1(kZciDaemonIface),
                    QStringLiteral("SecurityAlertRaised"),
                    this,
                    SLOT(onSecurityAlertRaised(QString, QString, QString, QString)));
        bus.connect(QString::fromLatin1(kZciDaemonBus),
                    QString::fromLatin1(kZciDaemonPath),
                    QString::fromLatin1(kZciDaemonIface),
                    QStringLiteral("SessionStateChanged"),
                    this,
                    SLOT(refresh()));
    }
    refresh();
}

QVariantMap ZciDaemonClient::callEnvelopeMethod(const QString &method,
                                                const QVariantList &args,
                                                bool *okOut)
{
    if (okOut) {
        *okOut = false;
    }
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.isConnected()) {
        return {};
    }
    QDBusInterface iface(QString::fromLatin1(kZciDaemonBus),
                         QString::fromLatin1(kZciDaemonPath),
                         QString::fromLatin1(kZciDaemonIface),
                         bus);
    if (!iface.isValid()) {
        return {};
    }
    QDBusMessage reply = iface.callWithArgumentList(QDBus::Block, method, args);
    if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty()) {
        return {};
    }
    if (okOut) {
        *okOut = true;
    }
    return unwrapDbusMap(reply.arguments().constFirst());
}

bool ZciDaemonClient::applyDaemonStatusMap(const QVariantMap &data)
{
    if (data.isEmpty()) {
        return false;
    }
    m_serviceAvailable = true;
    m_daemonVersion = data.value(QStringLiteral("daemon_version"), QStringLiteral("0.2.0")).toString();
    m_policyReachable = data.value(QStringLiteral("policy_engine_reachable"), false).toBool();
    m_passiveModelState = data.value(QStringLiteral("passive_model_state"), QStringLiteral("Standby")).toString();
    m_passiveModelVramMb = data.value(QStringLiteral("passive_model_estimated_vram_mb"), 0).toULongLong();
    m_activeSessionCount = data.value(QStringLiteral("active_session_count"), 0).toInt();
    m_lockedOutSessionCount = data.value(QStringLiteral("locked_out_session_count"), 0).toInt();
    m_activeSecurityAlertCount = data.value(QStringLiteral("active_security_alert_count"), 0).toInt();

    const QStringList inlineAlerts = unwrapStringList(data.value(QStringLiteral("recent_security_alerts_json")));
    if (!inlineAlerts.isEmpty()) {
        applySecurityAlertsJsonList(inlineAlerts);
    }
    return true;
}

bool ZciDaemonClient::applySessionsJsonList(const QStringList &items)
{
    QVariantList parsed;
    for (const QString &raw : items) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
        if (!doc.isObject()) {
            continue;
        }
        const QJsonObject obj = doc.object();
        QVariantMap row;
        row.insert(QStringLiteral("sessionId"), obj.value(QStringLiteral("session_id")).toString());
        row.insert(QStringLiteral("agentId"), obj.value(QStringLiteral("agent_id")).toString());
        row.insert(QStringLiteral("state"), obj.value(QStringLiteral("state")).toString());
        row.insert(QStringLiteral("approved"), obj.value(QStringLiteral("approved_actions")).toInt());
        row.insert(QStringLiteral("denied"), obj.value(QStringLiteral("denied_actions")).toInt());
        parsed.append(row);
    }
    m_sessions = parsed;
    return true;
}

bool ZciDaemonClient::applySecurityAlertsJsonList(const QStringList &items)
{
    QVariantList parsed;
    for (const QString &raw : items) {
        const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
        if (!doc.isObject()) {
            continue;
        }
        const QJsonObject obj = doc.object();
        QVariantMap row;
        row.insert(QStringLiteral("severity"), obj.value(QStringLiteral("severity")).toString());
        row.insert(QStringLiteral("code"), obj.value(QStringLiteral("code")).toString());
        row.insert(QStringLiteral("agentId"), obj.value(QStringLiteral("agent_id")).toString());
        row.insert(QStringLiteral("summary"), obj.value(QStringLiteral("summary")).toString());
        parsed.append(row);
    }
    m_securityAlerts = parsed;
    return true;
}

void ZciDaemonClient::refresh()
{
    bool ok = false;
    const QVariantMap env = callEnvelopeMethod(QStringLiteral("GetDaemonStatus"), {}, &ok);
    if (!ok || env.isEmpty()) {
        m_serviceAvailable = false;
        m_policyReachable = false;
        m_lastMessage = QStringLiteral("zethropol-zci-daemon servisi erişilebilir değil (fail-closed)");
        emit stateChanged();
        return;
    }

    const QVariantMap data = unwrapDbusMap(env.value(QStringLiteral("data")));
    applyDaemonStatusMap(data);
    m_lastMessage = env.value(QStringLiteral("message"), QStringLiteral("ZCI Daemon çevrimiçi")).toString();

    bool listOk = false;
    const QVariantMap listEnv = callEnvelopeMethod(QStringLiteral("ListSessions"), {}, &listOk);
    if (listOk) {
        const QVariantMap listData = unwrapDbusMap(listEnv.value(QStringLiteral("data")));
        applySessionsJsonList(unwrapStringList(listData.value(QStringLiteral("sessions_json"))));
    }

    bool alertsOk = false;
    const QVariantMap alertsEnv = callEnvelopeMethod(QStringLiteral("GetSecurityAlerts"), {QVariant::fromValue<uint>(10)}, &alertsOk);
    if (alertsOk) {
        const QVariantMap alertsData = unwrapDbusMap(alertsEnv.value(QStringLiteral("data")));
        applySecurityAlertsJsonList(unwrapStringList(alertsData.value(QStringLiteral("alerts_json"))));
    }

    emit stateChanged();
}

void ZciDaemonClient::terminateSession(const QString &sessionId, const QString &reason)
{
    bool ok = false;
    const QVariantMap env = callEnvelopeMethod(QStringLiteral("TerminateSession"), {sessionId, reason}, &ok);
    if (!ok) {
        m_lastMessage = QStringLiteral("Oturum sonlandırma çağrısı başarısız (servis erişilemiyor)");
        emit stateChanged();
        return;
    }
    m_lastMessage = env.value(QStringLiteral("message"), QStringLiteral("İşlem tamamlandı")).toString();
    refresh();
}

void ZciDaemonClient::onSecurityAlertRaised(const QString &severity,
                                            const QString &code,
                                            const QString &agentId,
                                            const QString &summary)
{
    m_lastMessage = QStringLiteral("[%1] %2 (%3): %4").arg(severity.toUpper(), code, agentId, summary);
    refresh();
}

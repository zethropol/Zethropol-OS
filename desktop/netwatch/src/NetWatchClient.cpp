#include <QUrl>
#include <QFile>
#include "NetWatchClient.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>

namespace {
constexpr auto kServiceName = "org.zethropol.Security";
constexpr auto kObjectPath = "/org/zethropol/Security/Policy";
constexpr auto kInterfaceName = "org.zethropol.Security.Policy.v1";
} // namespace

NetWatchClient::NetWatchClient(QObject *parent)
    : QObject(parent)
{
    m_refreshTimer.setInterval(3000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &NetWatchClient::refresh);
    m_refreshTimer.start();
}

void NetWatchClient::setOnlyUnknown(bool value)
{
    if (m_onlyUnknown == value) {
        return;
    }
    m_onlyUnknown = value;
    emit filterChanged();
}

void NetWatchClient::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    emit filterChanged();
}

void NetWatchClient::setAutoRefresh(bool enabled)
{
    if (m_autoRefresh == enabled) {
        return;
    }
    m_autoRefresh = enabled;
    if (m_autoRefresh) {
        m_refreshTimer.start();
    } else {
        m_refreshTimer.stop();
    }
    emit autoRefreshChanged();
}

QVariantList NetWatchClient::connections() const
{
    const QString needle = m_searchQuery.trimmed().toLower();
    QVariantList filtered;
    for (const QVariant &item : m_allConnections) {
        const QVariantMap map = item.toMap();
        if (m_onlyUnknown && !map.value(QStringLiteral("isUnknown")).toBool()) {
            continue;
        }
        if (!needle.isEmpty()) {
            const QString hay = (map.value(QStringLiteral("processName")).toString() + QLatin1Char(' ')
                                 + map.value(QStringLiteral("remoteAddr")).toString() + QLatin1Char(' ')
                                 + map.value(QStringLiteral("binaryPath")).toString())
                                    .toLower();
            if (!hay.contains(needle)) {
                continue;
            }
        }
        filtered.append(map);
    }
    return filtered;
}

QVariantList NetWatchClient::apps() const
{
    const QString needle = m_searchQuery.trimmed().toLower();
    QVariantList filtered;
    for (const QVariant &item : m_allApps) {
        const QVariantMap map = item.toMap();
        if (m_onlyUnknown && map.value(QStringLiteral("unknownCount")).toInt() == 0) {
            continue;
        }
        if (!needle.isEmpty()) {
            const QString hay = (map.value(QStringLiteral("processName")).toString() + QLatin1Char(' ')
                                 + map.value(QStringLiteral("binaryPath")).toString())
                                    .toLower();
            if (!hay.contains(needle)) {
                continue;
            }
        }
        filtered.append(map);
    }
    return filtered;
}

void NetWatchClient::refresh()
{
    QDBusInterface iface(QString::fromLatin1(kServiceName),
                         QString::fromLatin1(kObjectPath),
                         QString::fromLatin1(kInterfaceName),
                         QDBusConnection::systemBus());
    if (!iface.isValid()) {
        m_serviceAvailable = false;
        m_policySummary = QStringLiteral("zethropol-security D-Bus servisi şu an erişilebilir değil.");
        emit snapshotChanged();
        return;
    }

    QDBusReply<QString> reply = iface.call(QStringLiteral("GetNetwatchSnapshot"));
    if (!reply.isValid()) {
        m_serviceAvailable = false;
        m_statusMessage = QStringLiteral("Snapshot alınamadı: %1").arg(reply.error().message());
        emit snapshotChanged();
        emit statusMessageChanged();
        return;
    }

    m_serviceAvailable = true;
    applySnapshotJson(reply.value());
}

void NetWatchClient::setNetworkProfile(const QString &profileName)
{
    QDBusInterface iface(QString::fromLatin1(kServiceName),
                         QString::fromLatin1(kObjectPath),
                         QString::fromLatin1(kInterfaceName),
                         QDBusConnection::systemBus());
    if (!iface.isValid()) {
        m_statusMessage = QStringLiteral("Servis bağlı değil; profil değiştirilemedi.");
        emit statusMessageChanged();
        return;
    }

    QDBusReply<QString> reply = iface.call(QStringLiteral("SetNetworkProfile"), profileName);
    if (!reply.isValid()) {
        m_statusMessage = QStringLiteral("Profil güncellenemedi: %1").arg(reply.error().message());
        emit statusMessageChanged();
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(reply.value().toUtf8());
    if (doc.isObject()) {
        const QJsonObject obj = doc.object();
        m_statusMessage = obj.value(QStringLiteral("message")).toString();
        emit statusMessageChanged();
    }
    refresh();
}

void NetWatchClient::setAppNetworkRule(const QString &processName,
                                       const QString &action,
                                       const QString &cgroupPath)
{
    QDBusInterface iface(QString::fromLatin1(kServiceName),
                         QString::fromLatin1(kObjectPath),
                         QString::fromLatin1(kInterfaceName),
                         QDBusConnection::systemBus());
    if (!iface.isValid()) {
        m_statusMessage = QStringLiteral("Servis bağlı değil; uygulama kuralı kaydedilemedi.");
        emit statusMessageChanged();
        return;
    }

    QDBusReply<QString> reply =
        iface.call(QStringLiteral("SetAppNetworkRule"), processName, action, cgroupPath);
    if (!reply.isValid()) {
        m_statusMessage = QStringLiteral("Uygulama kuralı uygulanamadı: %1").arg(reply.error().message());
        emit statusMessageChanged();
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(reply.value().toUtf8());
    if (doc.isObject()) {
        const QJsonObject obj = doc.object();
        m_statusMessage = obj.value(QStringLiteral("message")).toString();
        emit statusMessageChanged();
    }
    refresh();
}

bool NetWatchClient::applySnapshotJson(const QString &jsonText)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonObject policy = root.value(QStringLiteral("policy")).toObject();
    m_activeProfile = policy.value(QStringLiteral("active_profile")).toString(QStringLiteral("standard"));
    m_recommendedProfile = policy.value(QStringLiteral("recommended_profile")).toString(QStringLiteral("standard"));
    m_networkTrust = policy.value(QStringLiteral("network_trust")).toString(QStringLiteral("unknown"));
    m_activeConnectionName = policy.value(QStringLiteral("active_connection_name")).toString();
    m_connectionType = policy.value(QStringLiteral("connection_type")).toString();
    m_autoStrictRecommended = policy.value(QStringLiteral("auto_strict_recommended")).toBool(false);
    m_policySummary = policy.value(QStringLiteral("summary")).toString();

    m_totalRxBytes = static_cast<quint64>(root.value(QStringLiteral("total_rx_bytes")).toDouble(0));
    m_totalTxBytes = static_cast<quint64>(root.value(QStringLiteral("total_tx_bytes")).toDouble(0));
    m_totalConnectionCount = root.value(QStringLiteral("total_connection_count")).toInt(0);
    m_unknownConnectionCount = root.value(QStringLiteral("unknown_connection_count")).toInt(0);

    m_allConnections.clear();
    const QJsonArray conns = root.value(QStringLiteral("connections")).toArray();
    for (const QJsonValue &val : conns) {
        const QJsonObject c = val.toObject();
        QVariantMap row;
        row.insert(QStringLiteral("protocol"), c.value(QStringLiteral("protocol")).toString());
        row.insert(QStringLiteral("state"), c.value(QStringLiteral("state")).toString());
        row.insert(QStringLiteral("localAddr"), c.value(QStringLiteral("local_addr")).toString());
        row.insert(QStringLiteral("remoteAddr"), c.value(QStringLiteral("remote_addr")).toString());
        row.insert(QStringLiteral("processName"), c.value(QStringLiteral("process_name")).toString());
        row.insert(QStringLiteral("pid"), c.value(QStringLiteral("pid")).toInt(-1));
        row.insert(QStringLiteral("binaryPath"), c.value(QStringLiteral("binary_path")).toString());
        row.insert(QStringLiteral("isLocalOnly"), c.value(QStringLiteral("is_local_only")).toBool(false));
        row.insert(QStringLiteral("isUnknown"), c.value(QStringLiteral("is_unknown")).toBool(false));
        row.insert(QStringLiteral("riskReason"), c.value(QStringLiteral("risk_reason")).toString());
        m_allConnections.append(row);
    }

    m_allApps.clear();
    const QJsonArray appsArr = root.value(QStringLiteral("apps")).toArray();
    for (const QJsonValue &val : appsArr) {
        const QJsonObject a = val.toObject();
        QVariantMap row;
        const quint64 appRx = static_cast<quint64>(a.value(QStringLiteral("rx_bytes")).toDouble(0));
        const quint64 appTx = static_cast<quint64>(a.value(QStringLiteral("tx_bytes")).toDouble(0));
        row.insert(QStringLiteral("processName"), a.value(QStringLiteral("process_name")).toString());
        row.insert(QStringLiteral("binaryPath"), a.value(QStringLiteral("binary_path")).toString());
        row.insert(QStringLiteral("cgroupPath"), a.value(QStringLiteral("cgroup_v2_path")).toString());
        row.insert(QStringLiteral("connectionCount"), a.value(QStringLiteral("connection_count")).toInt(0));
        row.insert(QStringLiteral("externalCount"), a.value(QStringLiteral("external_count")).toInt(0));
        row.insert(QStringLiteral("unknownCount"), a.value(QStringLiteral("unknown_count")).toInt(0));
        row.insert(QStringLiteral("rxFormatted"), formatBytes(appRx));
        row.insert(QStringLiteral("txFormatted"), formatBytes(appTx));
        row.insert(QStringLiteral("blocked"), a.value(QStringLiteral("blocked")).toBool(false));
        m_allApps.append(row);
    }

    emit snapshotChanged();
    emit filterChanged();
    return true;
}

QString NetWatchClient::formatBytes(quint64 bytes)
{
    constexpr double kKiB = 1024.0;
    constexpr double kMiB = 1024.0 * 1024.0;
    constexpr double kGiB = 1024.0 * 1024.0 * 1024.0;
    if (bytes >= static_cast<quint64>(kGiB)) {
        return QStringLiteral("%1 GiB").arg(bytes / kGiB, 0, 'f', 2);
    }
    if (bytes >= static_cast<quint64>(kMiB)) {
        return QStringLiteral("%1 MiB").arg(bytes / kMiB, 0, 'f', 1);
    }
    if (bytes >= static_cast<quint64>(kKiB)) {
        return QStringLiteral("%1 KiB").arg(bytes / kKiB, 0, 'f', 1);
    }
    return QStringLiteral("%1 B").arg(bytes);
}

bool NetWatchClient::exportConnectionsCsv(const QString &filePathOrUrl)
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) {
        path = QUrl(path).toLocalFile();
    }
    if (path.isEmpty()) return false;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        m_statusMessage = QStringLiteral("CSV dışa aktarılamadı: %1").arg(path);
        emit statusMessageChanged();
        return false;
    }
    QString csv = QStringLiteral("process,pid,protocol,state,remote,unknown\n");
    for (const QVariant &v : connections()) {
        const QVariantMap m = v.toMap();
        csv += QStringLiteral("\"%1\",%2,%3,%4,\"%5\",%6\n")
                   .arg(m.value(QStringLiteral("processName")).toString().replace(QLatin1Char('"'), QStringLiteral("\"\"")))
                   .arg(m.value(QStringLiteral("pid")).toInt())
                   .arg(m.value(QStringLiteral("protocol")).toString())
                   .arg(m.value(QStringLiteral("state")).toString())
                   .arg(m.value(QStringLiteral("remoteAddr")).toString())
                   .arg(m.value(QStringLiteral("isUnknown")).toBool() ? QStringLiteral("true") : QStringLiteral("false"));
    }
    f.write(csv.toUtf8());
    f.close();
    m_statusMessage = QStringLiteral("Bağlantı raporu dışa aktarıldı: %1").arg(path);
    emit statusMessageChanged();
    return true;
}

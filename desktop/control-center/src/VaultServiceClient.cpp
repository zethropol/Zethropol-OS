#include "VaultServiceClient.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {
constexpr auto kVaultService = "org.zethropol.Vault";
constexpr auto kVaultPath = "/org/zethropol/Vault";
constexpr auto kVaultInterface = "org.zethropol.Vault1";
} // namespace

VaultServiceClient::VaultServiceClient(QObject *parent)
    : QObject(parent)
{
    refresh();
}

QString VaultServiceClient::callStringMethod(const QString &method, const QVariantList &args, bool *okOut)
{
    QDBusInterface iface(QString::fromLatin1(kVaultService),
                         QString::fromLatin1(kVaultPath),
                         QString::fromLatin1(kVaultInterface),
                         QDBusConnection::systemBus());
    if (!iface.isValid()) {
        if (okOut) *okOut = false;
        return {};
    }
    QDBusMessage reply = iface.callWithArgumentList(QDBus::Block, method, args);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        if (okOut) *okOut = false;
        return {};
    }
    if (okOut) *okOut = true;
    return reply.arguments().first().toString();
}

bool VaultServiceClient::applyStatusJson(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) {
        return false;
    }
    const QJsonObject o = doc.object();
    m_serviceAvailable = true;
    m_vaultState = o.value(QStringLiteral("state")).toString(QStringLiteral("unknown"));
    m_backend = o.value(QStringLiteral("backend")).toString(QStringLiteral("loopback_container"));
    m_containerPath = o.value(QStringLiteral("container_path")).toString();
    m_sizeGib = static_cast<qulonglong>(o.value(QStringLiteral("size_gib")).toInteger(0));
    m_activeClients = o.value(QStringLiteral("active_clients")).toInt(0);
    m_subvolumeCount = o.value(QStringLiteral("subvolume_count")).toInt(0);
    emit stateChanged();
    return true;
}

bool VaultServiceClient::applyReadinessJson(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) {
        return false;
    }
    const QJsonObject o = doc.object();
    m_recoveryKeyEnrolled = o.value(QStringLiteral("recovery_key_enrolled")).toBool(false);
    m_externalBackups = o.value(QStringLiteral("external_backups_recorded")).toInt(0);
    m_recoveryReady = o.value(QStringLiteral("ready")).toBool(false);
    const QJsonValue coreVal = o.value(QStringLiteral("active_core_version"));
    m_activeCoreVersion = coreVal.isString() && !coreVal.toString().isEmpty()
        ? coreVal.toString()
        : QStringLiteral("—");
    emit stateChanged();
    return true;
}

bool VaultServiceClient::applySubvolumesJson(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray()) {
        return false;
    }
    m_subvolumes = doc.array().toVariantList();
    emit stateChanged();
    return true;
}

bool VaultServiceClient::applySnapshotsJson(const QString &json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray()) {
        return false;
    }
    m_snapshots = doc.array().toVariantList();
    emit stateChanged();
    return true;
}

void VaultServiceClient::refresh()
{
    bool ok = false;
    const QString statusJson = callStringMethod(QStringLiteral("GetStatus"), {}, &ok);
    if (!ok || !applyStatusJson(statusJson)) {
        m_serviceAvailable = false;
        m_vaultState = QStringLiteral("offline");
        m_lastMessage = QStringLiteral("zethropol-vault.service çevrimdışı veya kurulu değil");
        emit stateChanged();
        return;
    }

    m_lastMessage = QStringLiteral("Vault durumu güncellendi");
    applyReadinessJson(callStringMethod(QStringLiteral("GetRecoveryReadiness")));
    applySubvolumesJson(callStringMethod(QStringLiteral("ListSubvolumes")));
    applySnapshotsJson(callStringMethod(QStringLiteral("ListSnapshots")));
}

void VaultServiceClient::unlock(const QString &passphrase)
{
    bool ok = false;
    const QString res = callStringMethod(QStringLiteral("Unlock"), {passphrase}, &ok);
    if (!ok) {
        m_lastMessage = QStringLiteral("Vault servisine ulaşılamadı");
        emit stateChanged();
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(res.toUtf8()).object();
    m_lastMessage = o.value(QStringLiteral("message")).toString(QStringLiteral("İşlem tamamlandı"));
    refresh();
}

void VaultServiceClient::lock()
{
    bool ok = false;
    const QString res = callStringMethod(QStringLiteral("Lock"), {}, &ok);
    if (!ok) {
        m_lastMessage = QStringLiteral("Vault servisine ulaşılamadı");
        emit stateChanged();
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(res.toUtf8()).object();
    m_lastMessage = o.value(QStringLiteral("message")).toString(QStringLiteral("İşlem tamamlandı"));
    refresh();
}

void VaultServiceClient::createSnapshot(const QString &reason)
{
    bool ok = false;
    const QString res = callStringMethod(QStringLiteral("CreateSnapshot"), {reason}, &ok);
    if (!ok) {
        m_lastMessage = QStringLiteral("Snapshot oluşturulamadı (servis çevrimdışı)");
        emit stateChanged();
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(res.toUtf8()).object();
    m_lastMessage = o.contains(QStringLiteral("id"))
        ? QStringLiteral("Snapshot oluşturuldu: %1").arg(o.value(QStringLiteral("id")).toString())
        : o.value(QStringLiteral("message")).toString(QStringLiteral("Snapshot işlemi tamamlandı"));
    refresh();
}

void VaultServiceClient::rollbackCore()
{
    bool ok = false;
    const QString res = callStringMethod(QStringLiteral("RollbackCore"), {}, &ok);
    if (!ok) {
        m_lastMessage = QStringLiteral("Core geri alma başarısız (servis çevrimdışı)");
        emit stateChanged();
        return;
    }
    const QJsonObject o = QJsonDocument::fromJson(res.toUtf8()).object();
    m_lastMessage = o.value(QStringLiteral("message")).toString(QStringLiteral("Core geri alındı"));
    refresh();
}

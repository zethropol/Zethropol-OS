#include "transfer/TransferManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>

namespace zethropol::devicecenter {

TransferManager::TransferManager(DeviceRegistry *registry,
                                 ConnectionManager *connectionManager,
                                 QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_connectionManager(connectionManager)
{
    if (m_connectionManager) {
        connect(m_connectionManager, &ConnectionManager::activeTransferConnectionLost,
                this, &TransferManager::onConnectionLost);
    }
}

TransferManager::~TransferManager()
{
    cancelAllActive();
}

void TransferManager::registerTransferAdapter(ITransferAdapter *adapter)
{
    if (!adapter) {
        return;
    }
    if (m_adapters.value(adapter->transportType(), nullptr) == adapter) {
        return;
    }
    m_adapters.insert(adapter->transportType(), adapter);
}

ITransferAdapter *TransferManager::transferAdapter(TransportType transport) const
{
    return m_adapters.value(transport, nullptr);
}

DeviceError TransferManager::validateSafePath(const QString &path, bool allowEmpty)
{
    const QString clean = path.trimmed();
    if (clean.isEmpty()) {
        return allowEmpty
            ? DeviceError::ok()
            : DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Dosya yolu boş olamaz."));
    }
    if (clean.contains(QChar(0))) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Dosya yolunda geçersiz karakter tespit edildi."));
    }
    QString normalized = clean;
    normalized.replace(QLatin1Char('\\'), QLatin1Char('/'));
    const QStringList parts = normalized.split(QLatin1Char('/'));
    for (const QString &p : parts) {
        if (p == QStringLiteral("..")) {
            return DeviceError::make(
                DeviceErrorCode::InvalidArgument,
                QStringLiteral("Güvensiz dosya yolu (path traversal '..') engellendi."));
        }
    }
    return DeviceError::ok();
}

int TransferManager::indexOfTransfer(const QString &transferId) const
{
    for (int i = 0; i < m_transfers.size(); ++i) {
        if (m_transfers.at(i).transferId == transferId) {
            return i;
        }
    }
    return -1;
}

std::optional<TransferItem> TransferManager::findTransfer(const QString &transferId) const
{
    const int idx = indexOfTransfer(transferId);
    if (idx < 0) {
        return std::nullopt;
    }
    return m_transfers.at(idx);
}

bool TransferManager::hasActiveTransfers() const
{
    for (const TransferItem &t : m_transfers) {
        if (isTransferActiveState(t.state)) {
            return true;
        }
    }
    return false;
}

bool TransferManager::hasActiveTransfersForDevice(const QString &deviceId) const
{
    const QString id = deviceId.trimmed();
    for (const TransferItem &t : m_transfers) {
        if (t.targetDeviceId == id && isTransferActiveState(t.state)) {
            return true;
        }
    }
    return false;
}

void TransferManager::syncConnectionTransferLock(const QString &deviceId)
{
    if (m_connectionManager) {
        m_connectionManager->setActiveTransfer(deviceId, hasActiveTransfersForDevice(deviceId));
    }
}

DeviceError TransferManager::enqueueFileTransfer(const QString &targetDeviceId,
                                                 const QString &localFilePath,
                                                 const QString &remoteTargetPath,
                                                 bool destinationExists,
                                                 bool overwriteConfirmed,
                                                 QString *assignedTransferIdOut)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }

    const DeviceError localPathErr = validateSafePath(localFilePath, false);
    if (!localPathErr.isOk()) {
        return localPathErr;
    }
    const DeviceError remotePathErr = validateSafePath(remoteTargetPath, true);
    if (!remotePathErr.isOk()) {
        return remotePathErr;
    }

    const QFileInfo fi(localFilePath.trimmed());
    if (fi.isSymLink()) {
        return DeviceError::make(
            DeviceErrorCode::InvalidArgument,
            QStringLiteral("Sembolik bağlantılar güvenlik nedeniyle doğrudan aktarılamaz."));
    }
    if (!fi.exists() || !fi.isFile() || !fi.isReadable()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Kaynak dosya bulunamadı veya okunamıyor."));
    }
    const QString canonical = fi.canonicalFilePath();
    if (canonical.isEmpty() || fi.fileName().isEmpty()
        || fi.fileName() == QStringLiteral(".") || fi.fileName() == QStringLiteral("..")) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Geçersiz dosya adı veya yolu."));
    }

    const auto recOpt = m_registry->findByDeviceId(targetDeviceId);
    if (!recOpt.has_value()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Hedef cihaz bulunamadı."));
    }
    if (recOpt->trustState != TrustState::Trusted) {
        return DeviceError::make(
            DeviceErrorCode::AuthenticationFailed,
            QStringLiteral("Güvenilir olmayan veya güveni iptal edilmiş cihaza dosya aktarımı yapılamaz."));
    }
    // Use ONLY user-selected preferredTransport (NEVER auto-switch!)
    const TransportType preferred = recOpt->preferredTransport;
    ITransferAdapter *adapter = m_adapters.value(preferred, nullptr);
    const bool receiverDecides = (adapter && adapter->receiverDecidesFileTransferPermission());
    if (!receiverDecides && !PermissionPolicy::isGranted(recOpt->permissions, Capability::FileTransfer)) {
        return DeviceError::make(
            DeviceErrorCode::UnsupportedCapability,
            QStringLiteral("Bu cihaz için Dosya Aktarımı izni verilmemiş."));
    }
    if (destinationExists && !overwriteConfirmed) {
        return DeviceError::make(
            DeviceErrorCode::InvalidArgument,
            QStringLiteral("Hedefte aynı adda dosya mevcut; üzerine yazma onayı gerekli."));
    }

    QString boundTransportId;
    for (const DeviceConnectionInfo &c : recOpt->connections) {
        if (c.transport == preferred && c.enabled && !c.transportDeviceId.trimmed().isEmpty()) {
            boundTransportId = c.transportDeviceId.trimmed();
            break;
        }
    }
    if (boundTransportId.isEmpty()) {
        return DeviceError::make(
            DeviceErrorCode::NotFound,
            QStringLiteral("Seçili taşıma yöntemi (%1) için kayıtlı uç nokta bulunamadı; otomatik geçiş yapılmadı.")
                .arg(transportTypeToString(preferred)));
    }

    if (!adapter) {
        return DeviceError::make(
            DeviceErrorCode::NotFound,
            QStringLiteral("Seçili taşıma yöntemi (%1) için aktarım adaptörü kayıtlı değil.")
                .arg(transportTypeToString(preferred)));
    }

    TransferItem item;
    item.transferId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.sourceDeviceId = QStringLiteral("local");
    item.targetDeviceId = recOpt->deviceId;
    item.transport = preferred;
    item.transportDeviceId = boundTransportId;
    item.localFilePath = fi.canonicalFilePath();
    item.remoteTargetPath = remoteTargetPath.trimmed();
    item.fileName = fi.fileName();
    item.totalBytes = fi.size();
    item.state = TransferState::Pending;
    item.supportsResume = adapter->supportsResume();
    item.overwriteConfirmed = overwriteConfirmed;
    item.createdAtUtc = QDateTime::currentDateTimeUtc();
    item.updatedAtUtc = item.createdAtUtc;

    m_transfers.append(item);
    syncConnectionTransferLock(item.targetDeviceId);
    if (assignedTransferIdOut) {
        *assignedTransferIdOut = item.transferId;
    }
    emit transfersChanged();

    processQueue();
    return DeviceError::ok();
}

void TransferManager::processQueue()
{
    if (!m_activeTransferId.isEmpty()) {
        return;
    }

    int nextIdx = -1;
    for (int i = 0; i < m_transfers.size(); ++i) {
        if (m_transfers.at(i).state == TransferState::Pending) {
            nextIdx = i;
            break;
        }
    }
    if (nextIdx < 0) {
        return;
    }

    TransferItem &item = m_transfers[nextIdx];
    ITransferAdapter *adapter = m_adapters.value(item.transport, nullptr);
    if (!adapter) {
        item.state = TransferState::Failed;
        item.errorMessage = QStringLiteral("Aktarım adaptörü bulunamadı.");
        item.updatedAtUtc = QDateTime::currentDateTimeUtc();
        syncConnectionTransferLock(item.targetDeviceId);
        emit transfersChanged();
        emit transferFailed(item.transferId, item.errorMessage);
        processQueue();
        return;
    }

    const QString tid = item.transferId;
    m_activeTransferId = tid;
    item.state = TransferState::Transferring;
    item.updatedAtUtc = QDateTime::currentDateTimeUtc();
    emit transfersChanged();

    adapter->startSend(item, 60000, [this, tid](const TransferExecutionResult &res) {
        const int idx = indexOfTransfer(tid);
        if (idx >= 0) {
            TransferItem &cur = m_transfers[idx];
            const QFileInfo verifySrc(cur.localFilePath);
            if (res.cancelled || cur.state == TransferState::Cancelling) {
                cur.state = TransferState::Cancelled;
                cur.errorMessage = res.errorMessage;
            } else if (res.success && (!verifySrc.exists() || verifySrc.size() != cur.totalBytes)) {
                cur.state = TransferState::Failed;
                cur.errorMessage = QStringLiteral("Kaynak dosya aktarım sırasında değişti veya silindi.");
            } else if (res.success) {
                cur.state = TransferState::Completed;
                cur.transferredBytes = cur.totalBytes;
                cur.errorMessage.clear();
            } else {
                cur.state = TransferState::Failed;
                cur.errorMessage = res.errorMessage;
            }
            cur.updatedAtUtc = QDateTime::currentDateTimeUtc();
            if (m_activeTransferId == tid) {
                m_activeTransferId.clear();
            }
            syncConnectionTransferLock(cur.targetDeviceId);
            saveHistory();
            emit transfersChanged();
            if (cur.state == TransferState::Completed) {
                emit transferCompleted(tid);
            } else if (cur.state == TransferState::Failed) {
                emit transferFailed(tid, cur.errorMessage);
            }
        }
        processQueue();
    });
}

DeviceError TransferManager::cancelTransfer(const QString &transferId)
{
    const int idx = indexOfTransfer(transferId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Aktarım bulunamadı."));
    }
    TransferItem &item = m_transfers[idx];
    if (!isTransferActiveState(item.state)) {
        return DeviceError::ok();
    }

    if (item.state == TransferState::Pending || item.state == TransferState::WaitingForConnection) {
        item.state = TransferState::Cancelled;
        item.errorMessage = QStringLiteral("Aktarım kullanıcı tarafından iptal edildi.");
        item.updatedAtUtc = QDateTime::currentDateTimeUtc();
        syncConnectionTransferLock(item.targetDeviceId);
        emit transfersChanged();
        return DeviceError::ok();
    }

    item.state = TransferState::Cancelling;
    item.updatedAtUtc = QDateTime::currentDateTimeUtc();
    emit transfersChanged();

    if (ITransferAdapter *ad = m_adapters.value(item.transport, nullptr)) {
        ad->cancel();
    }
    // If adapter already finished synchronously, ensure state is finalized
    const int afterIdx = indexOfTransfer(transferId);
    if (afterIdx >= 0 && m_transfers[afterIdx].state == TransferState::Cancelling) {
        m_transfers[afterIdx].state = TransferState::Cancelled;
        m_transfers[afterIdx].errorMessage = QStringLiteral("Aktarım kullanıcı tarafından iptal edildi.");
        m_transfers[afterIdx].updatedAtUtc = QDateTime::currentDateTimeUtc();
        if (m_activeTransferId == transferId) {
            m_activeTransferId.clear();
        }
        syncConnectionTransferLock(m_transfers[afterIdx].targetDeviceId);
        emit transfersChanged();
    }
    return DeviceError::ok();
}

void TransferManager::cancelAllActive()
{
    QStringList activeIds;
    for (const TransferItem &t : m_transfers) {
        if (isTransferActiveState(t.state)) {
            activeIds.append(t.transferId);
        }
    }
    for (const QString &id : activeIds) {
        cancelTransfer(id);
    }
}

void TransferManager::onConnectionLost(const QString &deviceId,
                                       TransportType transport,
                                       const ConnectionError &error)
{
    bool anyChanged = false;
    for (TransferItem &t : m_transfers) {
        if (t.targetDeviceId == deviceId && t.transport == transport && isTransferActiveState(t.state)) {
            t.state = t.supportsResume ? TransferState::WaitingForConnection : TransferState::Failed;
            t.errorMessage = error.userMessage.isEmpty()
                ? QStringLiteral("Bağlantı kesildi; bu protokol otomatik devam ettirmeyi desteklemiyor.")
                : error.userMessage + QStringLiteral(" (Otomatik taşıma değişikliği yapılmadı.)");
            t.updatedAtUtc = QDateTime::currentDateTimeUtc();
            if (m_activeTransferId == t.transferId) {
                if (ITransferAdapter *ad = m_adapters.value(t.transport, nullptr)) {
                    ad->cancel();
                }
                m_activeTransferId.clear();
            }
            anyChanged = true;
            emit transferFailed(t.transferId, t.errorMessage);
        }
    }
    if (anyChanged) {
        syncConnectionTransferLock(deviceId);
        saveHistory();
        emit transfersChanged();
    }
}

QString TransferManager::historyFilePath() const
{
    const QString base = m_registry ? m_registry->store().baseDir() : QDir::tempPath();
    return QDir(base).filePath(QStringLiteral("transfers.json"));
}

DeviceError TransferManager::saveHistory() const
{
    const QString path = historyFilePath();
    const QFileInfo fi(path);
    if (!QDir().mkpath(fi.absolutePath())) {
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("Transfer geçmiş dizini oluşturulamadı."));
    }
    QJsonArray arr;
    for (const TransferItem &t : m_transfers) {
        arr.append(QJsonObject{
            {QStringLiteral("transferId"), t.transferId},
            {QStringLiteral("sourceDeviceId"), t.sourceDeviceId},
            {QStringLiteral("targetDeviceId"), t.targetDeviceId},
            {QStringLiteral("transport"), transportTypeToString(t.transport)},
            {QStringLiteral("transportDeviceId"), t.transportDeviceId},
            {QStringLiteral("fileName"), t.fileName},
            {QStringLiteral("totalBytes"), t.totalBytes},
            {QStringLiteral("transferredBytes"), t.transferredBytes},
            {QStringLiteral("state"), transferStateToString(t.state)},
            {QStringLiteral("errorMessage"), t.errorMessage},
            {QStringLiteral("updatedAtUtc"), t.updatedAtUtc.toUTC().toString(Qt::ISODateWithMs)}
        });
    }
    const QJsonObject root{
        {QStringLiteral("schemaVersion"), 1},
        {QStringLiteral("transfers"), arr}
    };
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return DeviceError::make(DeviceErrorCode::StorageWriteError, file.errorString());
    }
    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size() || !file.commit()) {
        file.cancelWriting();
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("transfers.json kaydedilemedi."));
    }
    return DeviceError::ok();
}

DeviceError TransferManager::reloadHistory()
{
    QFile file(historyFilePath());
    if (!file.exists()) {
        return DeviceError::ok();
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return DeviceError::make(DeviceErrorCode::StorageReadError, file.errorString());
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return DeviceError::make(DeviceErrorCode::CorruptedData, QStringLiteral("transfers.json bozuk."));
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("transfers")).toArray();
    m_transfers.clear();
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) continue;
        const QJsonObject o = v.toObject();
        TransferItem t;
        t.transferId = o.value(QStringLiteral("transferId")).toString();
        t.sourceDeviceId = o.value(QStringLiteral("sourceDeviceId")).toString();
        t.targetDeviceId = o.value(QStringLiteral("targetDeviceId")).toString();
        bool trOk = false;
        t.transport = transportTypeFromString(o.value(QStringLiteral("transport")).toString(), &trOk);
        t.transportDeviceId = o.value(QStringLiteral("transportDeviceId")).toString();
        t.fileName = o.value(QStringLiteral("fileName")).toString();
        t.totalBytes = o.value(QStringLiteral("totalBytes")).toInteger(0);
        t.transferredBytes = o.value(QStringLiteral("transferredBytes")).toInteger(0);
        const QString stStr = o.value(QStringLiteral("state")).toString();
        if (stStr == QStringLiteral("completed")) {
            t.state = TransferState::Completed;
        } else if (stStr == QStringLiteral("cancelled")) {
            t.state = TransferState::Cancelled;
        } else if (stStr == QStringLiteral("failed")) {
            t.state = TransferState::Failed;
            t.errorMessage = o.value(QStringLiteral("errorMessage")).toString();
        } else {
            // Any active state from a previous app session is NEVER assumed running or auto-resumed
            t.state = TransferState::Failed;
            t.errorMessage = QStringLiteral("Önceki oturum kapandığı için aktarım kesintiye uğradı; otomatik devam ettirme desteklenmiyor.");
        }
        m_transfers.append(t);
    }
    emit transfersChanged();
    return DeviceError::ok();
}

} // namespace zethropol::devicecenter

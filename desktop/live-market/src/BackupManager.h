#pragma once

#include "ISecretStore.h"
#include "MarketStore.h"
#include <QString>
#include <QVector>

namespace Zethropol::LiveMarket {

// Encrypted local backup manager using SQLite Online Backup API + OpenSSL AES-256-GCM.
// Fail-closed: refuses to create unencrypted backups when ISecretStore is unavailable.
// Atomic writes (.tmp -> rename) and 8-step safe restore with automatic rollback on error.
class BackupManager {
public:
    static constexpr const char *kMagicHeader = "ZLMBAK01"; // 8 bytes
    static constexpr const char *kBackupKeyName = "live_market_backup_key";

    BackupManager(MarketStore *store, ISecretStore *secrets);

    bool createEncryptedBackup(const QString &backupDir, BackupRecord *outRecord = nullptr, QString *errorOut = nullptr);
    bool verifyBackupFile(const QString &backupPath, QString *errorOut = nullptr) const;
    bool restoreFromBackup(const QString &backupPath, QString *errorOut = nullptr);
    QVector<BackupRecord> listValidBackups(const QString &backupDir) const;
    int pruneOldBackups(const QString &backupDir, int maxBackupCount);
    bool deleteBackup(const QString &backupPath, const QString &backupId = {}, QString *errorOut = nullptr);

private:
    QByteArray loadOrCreateKey(bool createIfMissing, QString *errorOut) const;
    static bool onlineSqliteBackup(const QString &srcPath, const QString &dstPath, QString *errorOut);
    static bool encryptAes256Gcm(const QByteArray &plaintext, const QByteArray &key, QByteArray &outBlob, QString *errorOut);
    static bool decryptAes256Gcm(const QByteArray &blob, const QByteArray &key, QByteArray &outPlaintext, QString *errorOut);
    static bool verifySqliteFile(const QString &dbPath, int *outUserVersion, QString *errorOut);

    MarketStore *m_store = nullptr;
    ISecretStore *m_secrets = nullptr;
};

} // namespace Zethropol::LiveMarket

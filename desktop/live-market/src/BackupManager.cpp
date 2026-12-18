#include "BackupManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QUuid>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sqlite3.h>
#include <cstring>

namespace Zethropol::LiveMarket {

BackupManager::BackupManager(MarketStore *store, ISecretStore *secrets)
    : m_store(store), m_secrets(secrets)
{
}

QByteArray BackupManager::loadOrCreateKey(bool createIfMissing, QString *errorOut) const
{
    if (!m_secrets || !m_secrets->isAvailable()) {
        if (errorOut) *errorOut = QStringLiteral("Güvenli anahtar deposu (KWallet) kullanılamıyor; şifresiz yedek oluşturulmaz.");
        return {};
    }
    const QString existingHex = m_secrets->readSecret(QString::fromLatin1(kBackupKeyName)).trimmed();
    if (!existingHex.isEmpty()) {
        const QByteArray raw = QByteArray::fromHex(existingHex.toLatin1());
        if (raw.size() == 32)
            return raw;
    }
    if (!createIfMissing) {
        if (errorOut) *errorOut = QStringLiteral("Yedekleme şifreleme anahtarı bulunamadı.");
        return {};
    }
    QByteArray newKey(32, 0);
    if (RAND_bytes(reinterpret_cast<unsigned char *>(newKey.data()), 32) != 1) {
        if (errorOut) *errorOut = QStringLiteral("Güvenli rastgele anahtar üretilemedi.");
        return {};
    }
    if (!m_secrets->storeSecret(QString::fromLatin1(kBackupKeyName), QString::fromLatin1(newKey.toHex()), errorOut)) {
        return {};
    }
    return newKey;
}

bool BackupManager::onlineSqliteBackup(const QString &srcPath, const QString &dstPath, QString *errorOut)
{
    sqlite3 *srcDb = nullptr;
    sqlite3 *dstDb = nullptr;
    if (sqlite3_open_v2(srcPath.toUtf8().constData(), &srcDb, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        if (errorOut) *errorOut = QStringLiteral("Kaynak SQLite açılamadı.");
        if (srcDb) sqlite3_close(srcDb);
        return false;
    }
    if (sqlite3_open_v2(dstPath.toUtf8().constData(), &dstDb, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        if (errorOut) *errorOut = QStringLiteral("Geçici yedek SQLite açılamadı.");
        sqlite3_close(srcDb);
        if (dstDb) sqlite3_close(dstDb);
        return false;
    }
    sqlite3_backup *bk = sqlite3_backup_init(dstDb, "main", srcDb, "main");
    if (!bk) {
        if (errorOut) *errorOut = QString::fromUtf8(sqlite3_errmsg(dstDb));
        sqlite3_close(dstDb);
        sqlite3_close(srcDb);
        return false;
    }
    int rc = sqlite3_backup_step(bk, -1);
    int finishRc = sqlite3_backup_finish(bk);
    sqlite3_close(dstDb);
    sqlite3_close(srcDb);
    if (rc != SQLITE_DONE || finishRc != SQLITE_OK) {
        if (errorOut) *errorOut = QStringLiteral("SQLite Online Backup tamamlanamadı.");
        return false;
    }
    return true;
}

bool BackupManager::encryptAes256Gcm(const QByteArray &plaintext, const QByteArray &key, QByteArray &outBlob, QString *errorOut)
{
    if (key.size() != 32) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz AES-256 anahtar boyutu.");
        return false;
    }
    unsigned char iv[12];
    if (RAND_bytes(iv, sizeof(iv)) != 1) {
        if (errorOut) *errorOut = QStringLiteral("IV üretilemedi.");
        return false;
    }
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;

    QByteArray ciphertext(plaintext.size() + 16, 0);
    int len = 0, totalLen = 0;
    unsigned char tag[16];
    bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1
        && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, sizeof(iv), nullptr) == 1
        && EVP_EncryptInit_ex(ctx, nullptr, nullptr, reinterpret_cast<const unsigned char *>(key.constData()), iv) == 1
        && EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char *>(ciphertext.data()), &len,
                             reinterpret_cast<const unsigned char *>(plaintext.constData()), plaintext.size()) == 1;
    totalLen = len;
    if (ok) {
        ok = EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(ciphertext.data()) + totalLen, &len) == 1;
        totalLen += len;
    }
    if (ok) {
        ok = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag) == 1;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) {
        if (errorOut) *errorOut = QStringLiteral("AES-256-GCM şifreleme hatası.");
        return false;
    }
    ciphertext.resize(totalLen);
    outBlob.clear();
    outBlob.append(kMagicHeader, 8);
    outBlob.append(reinterpret_cast<const char *>(iv), sizeof(iv));
    outBlob.append(reinterpret_cast<const char *>(tag), sizeof(tag));
    outBlob.append(ciphertext);
    return true;
}

bool BackupManager::decryptAes256Gcm(const QByteArray &blob, const QByteArray &key, QByteArray &outPlaintext, QString *errorOut)
{
    if (key.size() != 32 || blob.size() < 8 + 12 + 16 || std::memcmp(blob.constData(), kMagicHeader, 8) != 0) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz yedek dosya biçimi veya sürümü.");
        return false;
    }
    const unsigned char *iv = reinterpret_cast<const unsigned char *>(blob.constData() + 8);
    const unsigned char *tag = reinterpret_cast<const unsigned char *>(blob.constData() + 20);
    const unsigned char *ct = reinterpret_cast<const unsigned char *>(blob.constData() + 36);
    const int ctLen = blob.size() - 36;

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;
    outPlaintext.resize(ctLen);
    int len = 0, totalLen = 0;
    bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1
        && EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, 12, nullptr) == 1
        && EVP_DecryptInit_ex(ctx, nullptr, nullptr, reinterpret_cast<const unsigned char *>(key.constData()), iv) == 1
        && EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char *>(outPlaintext.data()), &len, ct, ctLen) == 1;
    totalLen = len;
    if (ok) {
        ok = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, const_cast<unsigned char *>(tag)) == 1
            && EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char *>(outPlaintext.data()) + totalLen, &len) == 1;
        totalLen += len;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) {
        outPlaintext.clear();
        if (errorOut) *errorOut = QStringLiteral("Şifre çözme veya bütünlük doğrulaması başarısız (yanlış anahtar veya bozuk yedek).");
        return false;
    }
    outPlaintext.resize(totalLen);
    return true;
}

bool BackupManager::verifySqliteFile(const QString &dbPath, int *outUserVersion, QString *errorOut)
{
    sqlite3 *db = nullptr;
    if (sqlite3_open_v2(dbPath.toUtf8().constData(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        if (errorOut) *errorOut = QStringLiteral("Yedek SQLite dosyası açılamadı.");
        if (db) sqlite3_close(db);
        return false;
    }
    sqlite3_stmt *stmt = nullptr;
    bool integrityOk = false;
    if (sqlite3_prepare_v2(db, "PRAGMA integrity_check;", -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *txt = reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0));
            integrityOk = (txt && std::strcmp(txt, "ok") == 0);
        }
        sqlite3_finalize(stmt);
    }
    int userVer = 0;
    if (integrityOk && sqlite3_prepare_v2(db, "PRAGMA user_version;", -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW)
            userVer = sqlite3_column_int(stmt, 0);
        sqlite3_finalize(stmt);
    }
    sqlite3_close(db);
    if (!integrityOk) {
        if (errorOut) *errorOut = QStringLiteral("Yedek veritabanı integrity_check başarısız.");
        return false;
    }
    if (outUserVersion) *outUserVersion = userVer;
    return true;
}

bool BackupManager::createEncryptedBackup(const QString &backupDir, BackupRecord *outRecord, QString *errorOut)
{
    if (!m_store || !m_store->isOpen() || m_store->dbPath() == QStringLiteral(":memory:")) {
        if (errorOut) *errorOut = QStringLiteral("Kalıcı veritabanı açık değil.");
        return false;
    }
    const QByteArray key = loadOrCreateKey(true, errorOut);
    if (key.isEmpty())
        return false;

    if (!QDir().mkpath(backupDir)) {
        if (errorOut) *errorOut = QStringLiteral("Yedek dizini oluşturulamadı.");
        return false;
    }

    const QString id = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-"))
        + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    const QString stageSqlite = backupDir + QLatin1Char('/') + id + QStringLiteral(".sqlite.stage");
    const QString tmpEnc = backupDir + QLatin1Char('/') + id + QStringLiteral(".zlmbak.tmp");
    const QString finalEnc = backupDir + QLatin1Char('/') + id + QStringLiteral(".zlmbak");

    if (!onlineSqliteBackup(m_store->dbPath(), stageSqlite, errorOut)) {
        QFile::remove(stageSqlite);
        return false;
    }

    QFile sf(stageSqlite);
    if (!sf.open(QIODevice::ReadOnly)) {
        QFile::remove(stageSqlite);
        if (errorOut) *errorOut = QStringLiteral("Geçici yedek okunamadı.");
        return false;
    }
    const QByteArray rawDb = sf.readAll();
    sf.close();
    QFile::remove(stageSqlite);

    QByteArray encrypted;
    if (!encryptAes256Gcm(rawDb, key, encrypted, errorOut))
        return false;

    QFile tf(tmpEnc);
    if (!tf.open(QIODevice::WriteOnly | QIODevice::Truncate) || tf.write(encrypted) != encrypted.size() || !tf.flush()) {
        tf.close();
        QFile::remove(tmpEnc);
        if (errorOut) *errorOut = QStringLiteral("Şifreli yedek diske yazılamadı.");
        return false;
    }
    tf.close();
    QFile::setPermissions(tmpEnc, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

    if (!QFile::rename(tmpEnc, finalEnc)) {
        QFile::remove(tmpEnc);
        if (errorOut) *errorOut = QStringLiteral("Yedek atomik olarak sonlandırılamadı.");
        return false;
    }

    BackupRecord rec{id, finalEnc, QDateTime::currentDateTimeUtc(), QFileInfo(finalEnc).size(), QStringLiteral("verified")};
    m_store->recordBackupMetadata(rec);
    if (outRecord) *outRecord = rec;
    return true;
}

bool BackupManager::verifyBackupFile(const QString &backupPath, QString *errorOut) const
{
    const QByteArray key = loadOrCreateKey(false, errorOut);
    if (key.isEmpty()) return false;

    QFile f(backupPath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("Yedek dosyası açılamadı.");
        return false;
    }
    QByteArray plain;
    if (!decryptAes256Gcm(f.readAll(), key, plain, errorOut))
        return false;

    QTemporaryFile tmp;
    if (!tmp.open() || tmp.write(plain) != plain.size() || !tmp.flush()) {
        if (errorOut) *errorOut = QStringLiteral("Doğrulama geçici dosyası yazılamadı.");
        return false;
    }
    int ver = 0;
    if (!verifySqliteFile(tmp.fileName(), &ver, errorOut))
        return false;
    if (ver < 1 || ver > MarketStore::kSchemaVersion) {
        if (errorOut) *errorOut = QStringLiteral("Desteklenmeyen yedek şema sürümü: %1").arg(ver);
        return false;
    }
    return true;
}

bool BackupManager::restoreFromBackup(const QString &backupPath, QString *errorOut)
{
    if (!m_store || m_store->dbPath() == QStringLiteral(":memory:")) {
        if (errorOut) *errorOut = QStringLiteral("Kalıcı veritabanı yolu mevcut değil.");
        return false;
    }
    // Steps 1-4: Verify header, decrypt AES-256-GCM, check SQLite integrity_check & schema version
    const QByteArray key = loadOrCreateKey(false, errorOut);
    if (key.isEmpty()) return false;

    QFile bf(backupPath);
    if (!bf.open(QIODevice::ReadOnly)) {
        if (errorOut) *errorOut = QStringLiteral("Yedek dosyası açılamadı.");
        return false;
    }
    QByteArray plain;
    if (!decryptAes256Gcm(bf.readAll(), key, plain, errorOut))
        return false;

    const QString livePath = m_store->dbPath();
    const QString stagePath = livePath + QStringLiteral(".restore.stage");
    QFile sf(stagePath);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate) || sf.write(plain) != plain.size() || !sf.flush()) {
        sf.close();
        QFile::remove(stagePath);
        if (errorOut) *errorOut = QStringLiteral("Geri yükleme sahne dosyası yazılamadı.");
        return false;
    }
    sf.close();

    int ver = 0;
    if (!verifySqliteFile(stagePath, &ver, errorOut) || ver < 1 || ver > MarketStore::kSchemaVersion) {
        QFile::remove(stagePath);
        if (errorOut && errorOut->isEmpty())
            *errorOut = QStringLiteral("Desteklenmeyen veya bozuk yedek veritabanı.");
        return false;
    }

    // Step 5-6: Create safety recovery backup of current live DB before replacing
    const QString safetyPath = livePath + QStringLiteral(".pre-restore.bak");
    QFile::remove(safetyPath);
    if (!onlineSqliteBackup(livePath, safetyPath, errorOut)) {
        QFile::remove(stagePath);
        return false;
    }

    // Step 7: Atomic swap + reopen (runs backward-compatible migration if older schema)
    m_store->close();
    QFile::remove(livePath + QStringLiteral("-wal"));
    QFile::remove(livePath + QStringLiteral("-shm"));
    QFile::remove(livePath);

    bool swapped = QFile::rename(stagePath, livePath);
    QString reopenErr;
    bool reopened = swapped && m_store->open(&reopenErr) && m_store->integrityCheckOk();
    if (!reopened) {
        // Automatic rollback from safety backup
        m_store->close();
        QFile::remove(livePath);
        QFile::rename(safetyPath, livePath);
        m_store->open();
        if (errorOut) *errorOut = reopenErr.isEmpty() ? QStringLiteral("Geri yükleme başarısız; mevcut veritabanı korundu.") : reopenErr;
        return false;
    }

    QFile::remove(safetyPath);
    return true;
}

QVector<BackupRecord> BackupManager::listValidBackups(const QString &backupDir) const
{
    QVector<BackupRecord> out;
    QDir dir(backupDir);
    // Strictly ignore incomplete .tmp or .stage files
    const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.zlmbak")}, QDir::Files, QDir::Time);
    for (const auto &fi : files) {
        out.push_back({fi.completeBaseName(), fi.absoluteFilePath(), fi.lastModified().toUTC(), fi.size(), QStringLiteral("available")});
    }
    return out;
}

int BackupManager::pruneOldBackups(const QString &backupDir, int maxBackupCount)
{
    const int keep = qMax(1, maxBackupCount);
    const auto all = listValidBackups(backupDir); // sorted newest-first by QDir::Time
    int removed = 0;
    for (int i = keep; i < all.size(); ++i) {
        if (deleteBackup(all[i].filePath, all[i].backupId))
            ++removed;
    }
    return removed;
}

bool BackupManager::deleteBackup(const QString &backupPath, const QString &backupId, QString *errorOut)
{
    if (!QFile::remove(backupPath)) {
        if (errorOut) *errorOut = QStringLiteral("Yedek dosyası silinemedi.");
        return false;
    }
    if (m_store && m_store->isOpen() && !backupId.isEmpty())
        m_store->removeBackupMetadata(backupId);
    return true;
}

} // namespace Zethropol::LiveMarket

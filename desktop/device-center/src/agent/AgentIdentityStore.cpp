#include "agent/AgentIdentityStore.h"

#include <QDir>
#include <QStandardPaths>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <openssl/bio.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>

namespace zethropol::devicecenter::agent {

namespace {

bool extractP256SpkiDer(EVP_PKEY *pkey, QByteArray *outSpki)
{
    if (!pkey || EVP_PKEY_base_id(pkey) != EVP_PKEY_EC) {
        return false;
    }
    char groupName[64] = {};
    size_t groupLen = 0;
    if (EVP_PKEY_get_utf8_string_param(pkey, "group", groupName, sizeof(groupName), &groupLen) != 1) {
        return false;
    }
    if (std::strcmp(groupName, "prime256v1") != 0 && std::strcmp(groupName, "P-256") != 0) {
        return false;
    }
    int len = i2d_PUBKEY(pkey, nullptr);
    if (len != 91) {
        return false;
    }
    QByteArray der(len, '\0');
    unsigned char *ptr = reinterpret_cast<unsigned char *>(der.data());
    if (i2d_PUBKEY(pkey, &ptr) != len) {
        return false;
    }
    *outSpki = der;
    return true;
}

} // namespace

AgentIdentityStore::AgentIdentityStore(const QString &baseDirOverride)
{
    if (!baseDirOverride.trimmed().isEmpty()) {
        m_baseDir = baseDirOverride.trimmed();
    } else {
        const QString dataHome = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        m_baseDir = QDir(dataHome).filePath(QStringLiteral("zethropol-device-center"));
    }
}

AgentIdentityStore::~AgentIdentityStore()
{
    if (!m_privatePem.isEmpty()) {
        OPENSSL_cleanse(m_privatePem.data(), static_cast<size_t>(m_privatePem.size()));
        m_privatePem.clear();
    }
}

QString AgentIdentityStore::identityKeyPath() const
{
    return QDir(m_baseDir).filePath(QStringLiteral("identity_p256.pem"));
}

DeviceError AgentIdentityStore::ensureOrLoad()
{
    const QByteArray dirUtf8 = m_baseDir.toUtf8();
    struct stat dirSt{};
    if (::lstat(dirUtf8.constData(), &dirSt) != 0) {
        if (errno != ENOENT) {
            return DeviceError::make(DeviceErrorCode::StorageReadError, QStringLiteral("Kimlik dizini denetlenemedi."));
        }
        if (!QDir().mkpath(m_baseDir)) {
            return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("Kimlik dizini oluşturulamadı."));
        }
    } else if (!S_ISDIR(dirSt.st_mode) || S_ISLNK(dirSt.st_mode)) {
        return DeviceError::make(DeviceErrorCode::StorageReadError, QStringLiteral("Kimlik dizini geçersiz veya sembolik bağlantı."));
    }
    if (::chmod(dirUtf8.constData(), 0700) != 0) {
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("Kimlik dizini 0700 izni ayarlanamadı."));
    }

    const QString path = identityKeyPath();
    struct stat st{};
    if (::lstat(path.toUtf8().constData(), &st) == 0) {
        if (S_ISLNK(st.st_mode) || !S_ISREG(st.st_mode)) {
            return DeviceError::make(DeviceErrorCode::CorruptedData, QStringLiteral("Kimlik anahtarı dosyası sembolik bağlantı veya normal dosya değil; üzerine yazılmadı."));
        }
        return loadExistingKey(path);
    }
    if (errno != ENOENT) {
        return DeviceError::make(DeviceErrorCode::StorageReadError, QStringLiteral("Kimlik anahtarı dosyasına erişilemedi; üzerine yazılmadı."));
    }
    return createNewKeyAtomic(path);
}

DeviceError AgentIdentityStore::loadExistingKey(const QString &path)
{
    const int fd = ::open(path.toUtf8().constData(), O_RDONLY | O_NOFOLLOW);
    if (fd < 0) {
        return DeviceError::make(DeviceErrorCode::StorageReadError, QStringLiteral("Mevcut kimlik anahtarı açılamadı; üzerine yazılmadı."));
    }
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 16384) {
        ::close(fd);
        return DeviceError::make(DeviceErrorCode::CorruptedData, QStringLiteral("Mevcut kimlik anahtarı bozuk; üzerine yazılmadı."));
    }
    QByteArray pem(static_cast<int>(st.st_size), '\0');
    ssize_t total = 0;
    while (total < st.st_size) {
        const ssize_t n = ::read(fd, pem.data() + total, static_cast<size_t>(st.st_size - total));
        if (n <= 0) {
            ::close(fd);
            OPENSSL_cleanse(pem.data(), static_cast<size_t>(pem.size()));
            return DeviceError::make(DeviceErrorCode::StorageReadError, QStringLiteral("Kimlik anahtarı okunamadı."));
        }
        total += n;
    }
    ::close(fd);

    BIO *bio = BIO_new_mem_buf(pem.constData(), pem.size());
    EVP_PKEY *pkey = bio ? PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr) : nullptr;
    if (bio) BIO_free(bio);
    if (!pkey) {
        OPENSSL_cleanse(pem.data(), static_cast<size_t>(pem.size()));
        return DeviceError::make(DeviceErrorCode::CorruptedData, QStringLiteral("Mevcut kimlik anahtarı PEM ayrıştırılamadı; orijinal dosya korundu."));
    }

    QByteArray spki;
    const bool ok = extractP256SpkiDer(pkey, &spki);
    EVP_PKEY_free(pkey);
    if (!ok) {
        OPENSSL_cleanse(pem.data(), static_cast<size_t>(pem.size()));
        return DeviceError::make(DeviceErrorCode::CorruptedData, QStringLiteral("Mevcut kimlik anahtarı geçerli P-256 değil; orijinal dosya korundu."));
    }

    if (!m_privatePem.isEmpty()) {
        OPENSSL_cleanse(m_privatePem.data(), static_cast<size_t>(m_privatePem.size()));
    }
    m_privatePem = pem;
    m_spkiDer = spki;
    return DeviceError::ok();
}

DeviceError AgentIdentityStore::createNewKeyAtomic(const QString &path)
{
    EVP_PKEY_CTX *kctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
    EVP_PKEY *pkey = nullptr;
    if (!kctx || EVP_PKEY_keygen_init(kctx) <= 0
        || EVP_PKEY_CTX_set_ec_paramgen_curve_nid(kctx, NID_X9_62_prime256v1) <= 0
        || EVP_PKEY_keygen(kctx, &pkey) <= 0) {
        if (kctx) EVP_PKEY_CTX_free(kctx);
        if (pkey) EVP_PKEY_free(pkey);
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("P-256 kimlik anahtarı üretilemedi."));
    }
    EVP_PKEY_CTX_free(kctx);

    QByteArray spki;
    if (!extractP256SpkiDer(pkey, &spki)) {
        EVP_PKEY_free(pkey);
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("P-256 SPKI DER çıkarılamadı."));
    }

    BIO *bio = BIO_new(BIO_s_mem());
    if (!bio || PEM_write_bio_PrivateKey(bio, pkey, nullptr, nullptr, 0, nullptr, nullptr) != 1) {
        if (bio) BIO_free(bio);
        EVP_PKEY_free(pkey);
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("P-256 PEM yazılamadı."));
    }
    EVP_PKEY_free(pkey);

    char *pemData = nullptr;
    const long pemLen = BIO_get_mem_data(bio, &pemData);
    QByteArray pem(pemData, static_cast<int>(pemLen));
    BIO_free(bio);

    const int fd = ::open(path.toUtf8().constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd < 0) {
        OPENSSL_cleanse(pem.data(), static_cast<size_t>(pem.size()));
        return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("Kimlik anahtarı atomik oluşturulamadı (O_EXCL/O_NOFOLLOW)."));
    }
    ::fchmod(fd, 0600);

    ssize_t written = 0;
    while (written < pem.size()) {
        const ssize_t n = ::write(fd, pem.constData() + written, static_cast<size_t>(pem.size() - written));
        if (n <= 0) {
            ::close(fd);
            ::unlink(path.toUtf8().constData());
            OPENSSL_cleanse(pem.data(), static_cast<size_t>(pem.size()));
            return DeviceError::make(DeviceErrorCode::StorageWriteError, QStringLiteral("Kimlik anahtarı diske yazılamadı."));
        }
        written += n;
    }
    ::fsync(fd);
    ::close(fd);

    m_privatePem = pem;
    m_spkiDer = spki;
    return DeviceError::ok();
}

DeviceError AgentIdentityStore::signSha256Ecdsa(const QByteArray &rawMessage, QByteArray *outSignatureDer) const
{
    if (!outSignatureDer || m_privatePem.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Kimlik anahtarı yüklü değil."));
    }
    BIO *bio = BIO_new_mem_buf(m_privatePem.constData(), m_privatePem.size());
    EVP_PKEY *pkey = bio ? PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr) : nullptr;
    if (bio) BIO_free(bio);
    if (!pkey) {
        return DeviceError::make(DeviceErrorCode::CorruptedData, QStringLiteral("Özel anahtar yüklenemedi."));
    }

    EVP_MD_CTX *mctx = EVP_MD_CTX_new();
    size_t sigLen = 0;
    bool ok = mctx
        && EVP_DigestSignInit(mctx, nullptr, EVP_sha256(), nullptr, pkey) == 1
        && EVP_DigestSign(mctx, nullptr, &sigLen,
                          reinterpret_cast<const unsigned char *>(rawMessage.constData()),
                          static_cast<size_t>(rawMessage.size())) == 1;
    QByteArray sig;
    if (ok && sigLen > 0 && sigLen <= 72) {
        sig.resize(static_cast<int>(sigLen));
        ok = EVP_DigestSign(mctx,
                            reinterpret_cast<unsigned char *>(sig.data()),
                            &sigLen,
                            reinterpret_cast<const unsigned char *>(rawMessage.constData()),
                            static_cast<size_t>(rawMessage.size())) == 1;
        if (ok) {
            sig.resize(static_cast<int>(sigLen));
        }
    } else {
        ok = false;
    }
    if (mctx) EVP_MD_CTX_free(mctx);
    EVP_PKEY_free(pkey);
    if (!ok) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("ECDSA imzalama başarısız."));
    }
    *outSignatureDer = sig;
    return DeviceError::ok();
}

} // namespace zethropol::devicecenter::agent

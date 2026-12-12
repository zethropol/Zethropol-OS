#include "core/PairingManager.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QUrlQuery>

#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <openssl/rand.h>

namespace zethropol::devicecenter {

QString pairingMethodToString(PairingMethod method)
{
    switch (method) {
    case PairingMethod::QrCode:
        return QStringLiteral("qr");
    case PairingMethod::LocalNetwork:
        return QStringLiteral("lan");
    case PairingMethod::ManualCode:
        return QStringLiteral("manual_code");
    }
    return QStringLiteral("qr");
}

PairingManager::PairingManager(DeviceRegistry *registry, QObject *parent)
    : QObject(parent)
    , m_registry(registry)
    , m_clock([]() { return QDateTime::currentDateTimeUtc(); })
{
}

PairingManager::~PairingManager()
{
    for (auto it = m_ephemeralPrivateKeys.begin(); it != m_ephemeralPrivateKeys.end(); ++it) {
        secureZero(it.value());
    }
    m_ephemeralPrivateKeys.clear();
}

void PairingManager::setClock(ClockFn clockFn)
{
    m_clock = clockFn ? std::move(clockFn) : []() { return QDateTime::currentDateTimeUtc(); };
}

QDateTime PairingManager::nowUtc() const
{
    return m_clock ? m_clock() : QDateTime::currentDateTimeUtc();
}

void PairingManager::secureZero(QByteArray &buf)
{
    if (!buf.isEmpty()) {
        OPENSSL_cleanse(buf.data(), static_cast<size_t>(buf.size()));
        buf.clear();
    }
}

QByteArray PairingManager::randomBytes(int count)
{
    QByteArray out(count, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char *>(out.data()), count) != 1) {
        auto *rng = QRandomGenerator::system();
        for (int i = 0; i < count; ++i) {
            out[i] = static_cast<char>(rng->bounded(256));
        }
    }
    return out;
}

QString PairingManager::generateManualCode()
{
    static const char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    constexpr int kAlphaLen = 32;
    auto *rng = QRandomGenerator::system();
    QString code;
    code.reserve(9);
    for (int i = 0; i < 8; ++i) {
        if (i == 4) {
            code.append(QLatin1Char('-'));
        }
        code.append(QLatin1Char(kAlphabet[rng->bounded(kAlphaLen)]));
    }
    return code;
}

bool PairingManager::constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size()) {
        return false;
    }
    return CRYPTO_memcmp(a.constData(), b.constData(), static_cast<size_t>(a.size())) == 0;
}

EphemeralKeyPair PairingManager::generateX25519KeyPair()
{
    EphemeralKeyPair kp;
    EVP_PKEY_CTX *pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_X25519, nullptr);
    if (!pctx) {
        return kp;
    }
    EVP_PKEY *pkey = nullptr;
    if (EVP_PKEY_keygen_init(pctx) == 1 && EVP_PKEY_keygen(pctx, &pkey) == 1 && pkey) {
        size_t pubLen = 32;
        size_t privLen = 32;
        kp.publicKey.resize(32);
        kp.privateKey.resize(32);
        if (EVP_PKEY_get_raw_public_key(pkey, reinterpret_cast<unsigned char *>(kp.publicKey.data()), &pubLen) != 1
            || EVP_PKEY_get_raw_private_key(pkey, reinterpret_cast<unsigned char *>(kp.privateKey.data()), &privLen) != 1
            || pubLen != 32 || privLen != 32) {
            secureZero(kp.privateKey);
            kp.publicKey.clear();
        }
        EVP_PKEY_free(pkey);
    }
    EVP_PKEY_CTX_free(pctx);
    return kp;
}

QByteArray PairingManager::computeX25519SharedSecret(const QByteArray &localPrivateKey,
                                                     const QByteArray &peerPublicKey)
{
    if (localPrivateKey.size() != 32 || peerPublicKey.size() != 32) {
        return {};
    }
    EVP_PKEY *priv = EVP_PKEY_new_raw_private_key(
        EVP_PKEY_X25519, nullptr,
        reinterpret_cast<const unsigned char *>(localPrivateKey.constData()), 32);
    EVP_PKEY *pub = EVP_PKEY_new_raw_public_key(
        EVP_PKEY_X25519, nullptr,
        reinterpret_cast<const unsigned char *>(peerPublicKey.constData()), 32);
    if (!priv || !pub) {
        EVP_PKEY_free(priv);
        EVP_PKEY_free(pub);
        return {};
    }

    QByteArray secret;
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(priv, nullptr);
    if (ctx && EVP_PKEY_derive_init(ctx) == 1 && EVP_PKEY_derive_set_peer(ctx, pub) == 1) {
        size_t secretLen = 0;
        if (EVP_PKEY_derive(ctx, nullptr, &secretLen) == 1 && secretLen == 32) {
            secret.resize(static_cast<int>(secretLen));
            if (EVP_PKEY_derive(ctx, reinterpret_cast<unsigned char *>(secret.data()), &secretLen) != 1) {
                secureZero(secret);
            }
        }
    }
    EVP_PKEY_CTX_free(ctx);
    EVP_PKEY_free(priv);
    EVP_PKEY_free(pub);

    // Reject all-zero low-order X25519 shared secret
    if (secret.size() == 32) {
        unsigned char acc = 0;
        for (char c : secret) {
            acc |= static_cast<unsigned char>(c);
        }
        if (acc == 0) {
            secureZero(secret);
        }
    }
    return secret;
}

DerivedSessionKeys PairingManager::deriveSessionKeys(const QByteArray &x25519SharedSecret,
                                                     const QString &sessionId,
                                                     PairingMethod method,
                                                     const QByteArray &localPublicKey,
                                                     const QByteArray &peerPublicKey,
                                                     const QString &localNonce,
                                                     const QString &peerNonce,
                                                     const QString &localIdentity,
                                                     const QString &peerIdentity,
                                                     const QString &manualCode)
{
    DerivedSessionKeys out;
    if (x25519SharedSecret.size() != 32 || localPublicKey.size() != 32 || peerPublicKey.size() != 32) {
        return out;
    }

    // IKM = X25519_shared_secret [ || normalized_manual_code ]
    QByteArray ikm = x25519SharedSecret;
    if (method == PairingMethod::ManualCode && !manualCode.trimmed().isEmpty()) {
        ikm.append('|');
        ikm.append(manualCode.trimmed().toUpper().toUtf8());
    }

    const QByteArray salt = (sessionId + QLatin1Char('|') + localNonce + QLatin1Char('|') + peerNonce).toUtf8();
    const QByteArray info = (QStringLiteral("zethropol-device-center-pair-v2|")
                             + pairingMethodToString(method) + QLatin1Char('|')
                             + localIdentity + QLatin1Char('|') + peerIdentity + QLatin1Char('|')
                             + QString::fromLatin1(localPublicKey.toHex()) + QLatin1Char('|')
                             + QString::fromLatin1(peerPublicKey.toHex()))
                                .toUtf8();

    // Derive 68 bytes via OpenSSL HKDF-SHA256:
    //   [0..31]  authKey (32 bytes)
    //   [32..35] sasBytes (4 bytes -> 6-digit SAS)
    //   [36..67] fingerprintBytes (32 bytes -> 64-hex sessionFingerprint)
    QByteArray okm(68, Qt::Uninitialized);
    EVP_KDF *kdf = EVP_KDF_fetch(nullptr, "HKDF", nullptr);
    if (kdf) {
        EVP_KDF_CTX *kctx = EVP_KDF_CTX_new(kdf);
        if (kctx) {
            char digestName[] = "SHA256";
            OSSL_PARAM params[5];
            params[0] = OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, digestName, 0);
            params[1] = OSSL_PARAM_construct_octet_string(
                OSSL_KDF_PARAM_KEY, const_cast<char *>(ikm.constData()), static_cast<size_t>(ikm.size()));
            params[2] = OSSL_PARAM_construct_octet_string(
                OSSL_KDF_PARAM_SALT, const_cast<char *>(salt.constData()), static_cast<size_t>(salt.size()));
            params[3] = OSSL_PARAM_construct_octet_string(
                OSSL_KDF_PARAM_INFO, const_cast<char *>(info.constData()), static_cast<size_t>(info.size()));
            params[4] = OSSL_PARAM_construct_end();

            if (EVP_KDF_derive(kctx, reinterpret_cast<unsigned char *>(okm.data()),
                               static_cast<size_t>(okm.size()), params) == 1) {
                out.authKey = okm.left(32);
                const quint32 sasNum = (static_cast<quint8>(okm[32]) << 24)
                                       | (static_cast<quint8>(okm[33]) << 16)
                                       | (static_cast<quint8>(okm[34]) << 8)
                                       | static_cast<quint8>(okm[35]);
                out.sasCode = QStringLiteral("%1").arg(sasNum % 1000000u, 6, 10, QLatin1Char('0'));
                out.sessionFingerprint = QString::fromLatin1(okm.mid(36, 32).toHex());
            }
            EVP_KDF_CTX_free(kctx);
        }
        EVP_KDF_free(kdf);
    }

    secureZero(ikm);
    secureZero(okm);
    return out;
}

QString PairingManager::computeChallengeProof(const QByteArray &authKey,
                                              const QString &sessionId,
                                              const QString &localNonce,
                                              const QString &peerNonce,
                                              const QString &signerIdentity,
                                              const QByteArray &signerPublicKey)
{
    const QByteArray msg = (sessionId + QLatin1Char('|') + localNonce + QLatin1Char('|')
                            + peerNonce + QLatin1Char('|') + signerIdentity + QLatin1Char('|')
                            + QString::fromLatin1(signerPublicKey.toHex()))
                               .toUtf8();
    return QString::fromLatin1(
        QMessageAuthenticationCode::hash(msg, authKey, QCryptographicHash::Sha256).toHex());
}

void PairingManager::wipeSessionSecrets(const QString &sessionId)
{
    auto privIt = m_ephemeralPrivateKeys.find(sessionId);
    if (privIt != m_ephemeralPrivateKeys.end()) {
        secureZero(privIt.value());
        m_ephemeralPrivateKeys.erase(privIt);
    }
    auto sessIt = m_sessions.find(sessionId);
    if (sessIt != m_sessions.end()) {
        sessIt->manualCodeDisplay.clear();
    }
}

void PairingManager::recordSourceFailure(const QString &sourceKey)
{
    if (!sourceKey.isEmpty()) {
        m_sourceFailures[sourceKey] += 1;
    }
}

bool PairingManager::isSourceRateLimited(const QString &sourceKey) const
{
    return !sourceKey.isEmpty() && m_sourceFailures.value(sourceKey, 0) >= kMaxSourceFailures;
}

DeviceError PairingManager::validateSessionActive(const PairingSession &s) const
{
    if (s.cancelled) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Eşleştirme oturumu iptal edilmiş."));
    }
    if (s.completed || m_consumedSessions.contains(s.sessionId)) {
        return DeviceError::make(DeviceErrorCode::ReplayDetected,
                                 QStringLiteral("Bu eşleştirme oturumu zaten kullanılmış (tekrar oynatma reddedildi)."));
    }
    if (nowUtc() > s.expiresAtUtc) {
        return DeviceError::make(DeviceErrorCode::SessionExpired,
                                 QStringLiteral("Eşleştirme oturumunun süresi doldu."));
    }
    if (s.failedAttempts >= s.maxFailedAttempts || isSourceRateLimited(s.sourceKey)) {
        return DeviceError::make(DeviceErrorCode::RateLimited,
                                 QStringLiteral("Çok fazla hatalı deneme; oturum kilitlendi."));
    }
    return DeviceError::ok();
}

PairingSession PairingManager::startQrSession(const QString &localEndpointLabel,
                                              TransportType transport,
                                              int ttlSeconds)
{
    EphemeralKeyPair kp = generateX25519KeyPair();

    PairingSession s;
    s.sessionId = QString::fromLatin1(randomBytes(16).toHex());
    s.method = PairingMethod::QrCode;
    s.transport = transport;
    s.endpointLabel = localEndpointLabel.trimmed();
    s.sourceKey = QStringLiteral("qr:") + s.endpointLabel;
    s.localPublicKey = kp.publicKey;
    s.localNonce = QString::fromLatin1(randomBytes(16).toHex());
    s.createdAtUtc = nowUtc();
    s.expiresAtUtc = s.createdAtUtc.addSecs(qBound(10, ttlSeconds, 600));

    // Ephemeral QR URI carries sessionId, transport, endpoint, nonce, ephemeral X25519 public key, expiry.
    // NEVER carries private keys or long-lived secrets.
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("sid"), s.sessionId);
    q.addQueryItem(QStringLiteral("tr"), transportTypeToString(s.transport));
    q.addQueryItem(QStringLiteral("ep"), s.endpointLabel);
    q.addQueryItem(QStringLiteral("pk"), QString::fromLatin1(s.localPublicKey.toHex()));
    q.addQueryItem(QStringLiteral("nonce"), s.localNonce);
    q.addQueryItem(QStringLiteral("exp"), QString::number(s.expiresAtUtc.toSecsSinceEpoch()));
    s.qrPayload = QStringLiteral("zethropol-pair://v1?") + q.toString(QUrl::FullyEncoded);

    m_sessions.insert(s.sessionId, s);
    m_ephemeralPrivateKeys.insert(s.sessionId, kp.privateKey);
    secureZero(kp.privateKey);
    emit sessionUpdated(s.sessionId);
    return s;
}

PairingSession PairingManager::startLanSession(const DiscoveredEndpoint &endpoint,
                                               const QString &existingDeviceId,
                                               int ttlSeconds)
{
    EphemeralKeyPair kp = generateX25519KeyPair();

    PairingSession s;
    s.sessionId = QString::fromLatin1(randomBytes(16).toHex());
    s.method = PairingMethod::LocalNetwork;
    s.targetDeviceId = existingDeviceId.trimmed();
    s.peerDisplayName = endpoint.displayName.trimmed();
    s.transport = endpoint.transport;
    s.transportDeviceId = endpoint.transportDeviceId.trimmed();
    s.endpointLabel = endpoint.endpointLabel.trimmed();
    s.sourceKey = QStringLiteral("lan:") + s.transportDeviceId;
    s.localPublicKey = kp.publicKey;
    s.localNonce = QString::fromLatin1(randomBytes(16).toHex());
    s.createdAtUtc = nowUtc();
    s.expiresAtUtc = s.createdAtUtc.addSecs(qBound(10, ttlSeconds, 600));

    if (m_registry && !s.targetDeviceId.isEmpty()) {
        m_registry->setTrustState(s.targetDeviceId, TrustState::PendingPairing);
    }

    m_sessions.insert(s.sessionId, s);
    m_ephemeralPrivateKeys.insert(s.sessionId, kp.privateKey);
    secureZero(kp.privateKey);
    emit sessionUpdated(s.sessionId);
    return s;
}

PairingSession PairingManager::startManualCodeSession(const QString &peerDisplayName,
                                                      TransportType transport,
                                                      const QString &transportDeviceId,
                                                      int ttlSeconds)
{
    EphemeralKeyPair kp = generateX25519KeyPair();

    PairingSession s;
    s.sessionId = QString::fromLatin1(randomBytes(16).toHex());
    s.method = PairingMethod::ManualCode;
    s.peerDisplayName = peerDisplayName.trimmed();
    s.transport = transport;
    s.transportDeviceId = transportDeviceId.trimmed();
    s.sourceKey = QStringLiteral("manual:") + (s.transportDeviceId.isEmpty() ? s.peerDisplayName : s.transportDeviceId);
    s.localPublicKey = kp.publicKey;
    s.localNonce = QString::fromLatin1(randomBytes(16).toHex());
    s.manualCodeDisplay = generateManualCode();
    s.createdAtUtc = nowUtc();
    s.expiresAtUtc = s.createdAtUtc.addSecs(qBound(10, ttlSeconds, 600));

    m_sessions.insert(s.sessionId, s);
    m_ephemeralPrivateKeys.insert(s.sessionId, kp.privateKey);
    secureZero(kp.privateKey);
    emit sessionUpdated(s.sessionId);
    return s;
}

DeviceError PairingManager::verifyManualCode(const QString &sessionId, const QString &submittedCode)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    const DeviceError activeErr = validateSessionActive(*it);
    if (!activeErr.isOk()) {
        if (activeErr.code == DeviceErrorCode::SessionExpired) {
            wipeSessionSecrets(sessionId);
        }
        return activeErr;
    }
    if (it->method != PairingMethod::ManualCode) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Bu oturum manuel kod yöntemi için değil."));
    }

    const QByteArray expected = it->manualCodeDisplay.trimmed().toUpper().toUtf8();
    const QByteArray actual = submittedCode.trimmed().toUpper().toUtf8();
    if (!constantTimeEquals(expected, actual)) {
        it->failedAttempts += 1;
        recordSourceFailure(it->sourceKey);
        emit sessionUpdated(sessionId);
        if (it->failedAttempts >= it->maxFailedAttempts || isSourceRateLimited(it->sourceKey)) {
            wipeSessionSecrets(sessionId);
            emit pairingFailed(sessionId, QStringLiteral("Çok fazla hatalı kod denemesi."));
            return DeviceError::make(DeviceErrorCode::RateLimited,
                                     QStringLiteral("Çok fazla hatalı deneme; oturum kilitlendi."));
        }
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Eşleştirme kodu hatalı."));
    }

    return DeviceError::ok();
}

DeviceError PairingManager::verifyPeerMutualAuth(const QString &sessionId,
                                                 const QString &peerIdentity,
                                                 const QByteArray &peerPublicKey,
                                                 const QString &peerNonce,
                                                 const QString &peerProofHex,
                                                 QString *localProofOut,
                                                 QString *sasCodeOut)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    const DeviceError activeErr = validateSessionActive(*it);
    if (!activeErr.isOk()) {
        if (activeErr.code == DeviceErrorCode::SessionExpired) {
            wipeSessionSecrets(sessionId);
        }
        return activeErr;
    }

    const QString cleanPeerId = peerIdentity.trimmed();
    const QString cleanPeerNonce = peerNonce.trimmed();
    if (cleanPeerId.isEmpty() || cleanPeerNonce.isEmpty() || peerPublicKey.size() != 32) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Karşı cihaz kimliği, açık anahtar veya nonce eksik."));
    }

    const QString nonceKey = sessionId + QLatin1Char(':') + cleanPeerNonce;
    if (m_consumedNonces.contains(nonceKey)) {
        return DeviceError::make(DeviceErrorCode::ReplayDetected,
                                 QStringLiteral("Tekrarlanan nonce tespit edildi (replay saldırısı engellendi)."));
    }

    const QByteArray localPriv = m_ephemeralPrivateKeys.value(sessionId);
    QByteArray sharedSecret = computeX25519SharedSecret(localPriv, peerPublicKey);
    if (sharedSecret.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("X25519 anahtar anlaşması başarısız."));
    }

    DerivedSessionKeys keys = deriveSessionKeys(
        sharedSecret,
        sessionId,
        it->method,
        it->localPublicKey,
        peerPublicKey,
        it->localNonce,
        cleanPeerNonce,
        QStringLiteral("local-zethropol"),
        cleanPeerId,
        it->method == PairingMethod::ManualCode ? it->manualCodeDisplay : QString());
    secureZero(sharedSecret);

    if (keys.authKey.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("HKDF oturum anahtarı türetilemedi."));
    }

    const QString expectedProof = computeChallengeProof(
        keys.authKey, sessionId, it->localNonce, cleanPeerNonce, cleanPeerId, peerPublicKey);
    const bool valid = constantTimeEquals(expectedProof.toLatin1(), peerProofHex.trimmed().toLower().toLatin1());
    if (!valid) {
        secureZero(keys.authKey);
        it->failedAttempts += 1;
        recordSourceFailure(it->sourceKey);
        emit sessionUpdated(sessionId);
        if (it->failedAttempts >= it->maxFailedAttempts || isSourceRateLimited(it->sourceKey)) {
            wipeSessionSecrets(sessionId);
            emit pairingFailed(sessionId, QStringLiteral("Karşılıklı kimlik doğrulama başarısız (deneme sınırı aşıldı)."));
            return DeviceError::make(DeviceErrorCode::RateLimited,
                                     QStringLiteral("Deneme sınırı aşıldı; oturum kilitlendi."));
        }
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Karşılıklı kimlik doğrulama başarısız."));
    }

    m_consumedNonces.insert(nonceKey);
    it->peerPublicKey = peerPublicKey;
    it->peerNonce = cleanPeerNonce;
    if (it->transportDeviceId.isEmpty()) {
        it->transportDeviceId = cleanPeerId;
    }
    it->sasCode = keys.sasCode;
    it->verifiedFingerprint = keys.sessionFingerprint;
    it->mutualAuthVerified = true;

    if (localProofOut) {
        *localProofOut = computeChallengeProof(
            keys.authKey, sessionId, cleanPeerNonce, it->localNonce,
            QStringLiteral("local-zethropol"), it->localPublicKey);
    }
    if (sasCodeOut) {
        *sasCodeOut = keys.sasCode;
    }

    secureZero(keys.authKey);
    emit sessionUpdated(sessionId);
    return DeviceError::ok();
}

DeviceError PairingManager::confirmSasMatch(const QString &sessionId, const QString &observedSasCode)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    const DeviceError activeErr = validateSessionActive(*it);
    if (!activeErr.isOk()) {
        if (activeErr.code == DeviceErrorCode::SessionExpired) {
            wipeSessionSecrets(sessionId);
        }
        return activeErr;
    }
    if (!it->mutualAuthVerified || it->sasCode.isEmpty()) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("SAS doğrulaması için önce karşılıklı kimlik doğrulama tamamlanmalıdır."));
    }
    if (!constantTimeEquals(it->sasCode.toUtf8(), observedSasCode.trimmed().toUtf8())) {
        it->failedAttempts += 1;
        recordSourceFailure(it->sourceKey);
        emit sessionUpdated(sessionId);
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("SAS kodu uyuşmuyor; olası ortadaki adam (MITM) saldırısı nedeniyle reddedildi."));
    }
    it->sasConfirmed = true;
    emit sessionUpdated(sessionId);
    return DeviceError::ok();
}

DeviceError PairingManager::confirmLocal(const QString &sessionId)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    const DeviceError activeErr = validateSessionActive(*it);
    if (!activeErr.isOk()) {
        if (activeErr.code == DeviceErrorCode::SessionExpired) {
            wipeSessionSecrets(sessionId);
        }
        return activeErr;
    }
    it->localConfirmed = true;
    emit sessionUpdated(sessionId);
    return DeviceError::ok();
}

DeviceError PairingManager::confirmRemote(const QString &sessionId)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    const DeviceError activeErr = validateSessionActive(*it);
    if (!activeErr.isOk()) {
        if (activeErr.code == DeviceErrorCode::SessionExpired) {
            wipeSessionSecrets(sessionId);
        }
        return activeErr;
    }
    it->remoteConfirmed = true;
    emit sessionUpdated(sessionId);
    return DeviceError::ok();
}

DeviceError PairingManager::finalizePairing(const QString &sessionId, QString *pairedDeviceIdOut)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    const DeviceError activeErr = validateSessionActive(*it);
    if (!activeErr.isOk()) {
        if (activeErr.code == DeviceErrorCode::SessionExpired) {
            wipeSessionSecrets(sessionId);
        }
        return activeErr;
    }
    if (!it->mutualAuthVerified) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("Karşılıklı kimlik doğrulama tamamlanmadan güven ilişkisi kurulamaz."));
    }
    if (!it->sasConfirmed) {
        return DeviceError::make(DeviceErrorCode::AuthenticationFailed,
                                 QStringLiteral("İki cihazdaki SAS kodu kullanıcı tarafından doğrulanmadan güven ilişkisi kurulamaz."));
    }
    if (!it->localConfirmed || !it->remoteConfirmed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Her iki cihazın da açık onayı olmadan eşleştirme tamamlanamaz."));
    }
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }

    QString targetId = it->targetDeviceId;
    if (targetId.isEmpty() && !it->transportDeviceId.isEmpty()) {
        if (const auto existing = m_registry->findByTransportId(it->transport, it->transportDeviceId)) {
            targetId = existing->deviceId;
        }
    }

    if (targetId.isEmpty()) {
        DeviceRecord rec;
        rec.displayName = it->peerDisplayName.isEmpty() ? QStringLiteral("Eşleştirilmiş Cihaz") : it->peerDisplayName;
        rec.type = DeviceType::Phone;
        rec.preferredTransport = it->transport;
        rec.trustState = TrustState::PendingPairing;
        if (!it->transportDeviceId.isEmpty()) {
            DeviceConnectionInfo conn;
            conn.transport = it->transport;
            conn.transportDeviceId = it->transportDeviceId;
            conn.endpointLabel = it->endpointLabel;
            conn.enabled = true;
            conn.lastSeenUtc = nowUtc();
            conn.linkEvidence = {
                IdentityEvidenceTier::UserConfirmed,
                QStringLiteral("pairing_confirmed"),
                it->transportDeviceId,
                pairingMethodToString(it->method),
                nowUtc()
            };
            rec.connections.append(conn);
        }
        const DeviceError addErr = m_registry->addDevice(rec, &targetId);
        if (!addErr.isOk()) {
            return addErr;
        }
    } else {
        const auto cur = m_registry->findByDeviceId(targetId);
        if (cur.has_value() && cur->trustState == TrustState::Revoked) {
            const DeviceError pendErr = m_registry->setTrustState(targetId, TrustState::PendingPairing);
            if (!pendErr.isOk()) {
                return pendErr;
            }
        }
    }

    const IdentityEvidence cryptoEv{
        IdentityEvidenceTier::TrustedUnique,
        QStringLiteral("pairing_fingerprint"),
        it->verifiedFingerprint,
        QStringLiteral("pairing_mutual_auth"),
        nowUtc()
    };
    const DeviceError evErr = m_registry->addIdentityEvidence(targetId, cryptoEv);
    if (!evErr.isOk()) {
        return evErr;
    }

    const DeviceError trustErr = m_registry->setTrustState(targetId, TrustState::Trusted, it->verifiedFingerprint);
    if (!trustErr.isOk()) {
        return trustErr;
    }

    it->completed = true;
    it->targetDeviceId = targetId;
    m_consumedSessions.insert(sessionId);
    wipeSessionSecrets(sessionId);

    if (pairedDeviceIdOut) {
        *pairedDeviceIdOut = targetId;
    }
    emit sessionUpdated(sessionId);
    emit pairingCompleted(targetId);
    return DeviceError::ok();
}

DeviceError PairingManager::cancelSession(const QString &sessionId)
{
    auto it = m_sessions.find(sessionId);
    if (it == m_sessions.end()) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Eşleştirme oturumu bulunamadı."));
    }
    it->cancelled = true;
    wipeSessionSecrets(sessionId);
    emit sessionUpdated(sessionId);
    return DeviceError::ok();
}

void PairingManager::handleNetworkChange()
{
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it->method == PairingMethod::LocalNetwork && !it->completed && !it->cancelled) {
            it->cancelled = true;
            wipeSessionSecrets(it.key());
            emit pairingFailed(it.key(), QStringLiteral("Ağ değişikliği nedeniyle yerel ağ eşleştirme oturumu sonlandırıldı."));
            emit sessionUpdated(it.key());
        }
    }
}

DeviceError PairingManager::revokeDeviceTrust(const QString &deviceId)
{
    if (!m_registry) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("DeviceRegistry bağlı değil."));
    }
    const DeviceError err = m_registry->revokeTrust(deviceId);
    if (!err.isOk()) {
        return err;
    }
    // Invalidate and wipe all sessions & ephemeral secrets associated with this device
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        if (it->targetDeviceId == deviceId) {
            it->cancelled = true;
            m_consumedSessions.insert(it.key());
            wipeSessionSecrets(it.key());
        }
    }
    return DeviceError::ok();
}

std::optional<PairingSession> PairingManager::session(const QString &sessionId) const
{
    const auto it = m_sessions.constFind(sessionId);
    if (it == m_sessions.constEnd()) {
        return std::nullopt;
    }
    return it.value();
}

QList<PairingSession> PairingManager::activeSessions() const
{
    QList<PairingSession> out;
    for (const PairingSession &s : m_sessions) {
        if (!s.completed && !s.cancelled && nowUtc() <= s.expiresAtUtc) {
            out.append(s);
        }
    }
    return out;
}

} // namespace zethropol::devicecenter

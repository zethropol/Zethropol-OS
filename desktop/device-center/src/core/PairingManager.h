#pragma once

#include "core/DeviceRegistry.h"
#include "core/DeviceTypes.h"
#include "transports/IConnectionAdapter.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>
#include <optional>

namespace zethropol::devicecenter {

enum class PairingMethod {
    QrCode,
    LocalNetwork,
    ManualCode
};

QString pairingMethodToString(PairingMethod method);

struct EphemeralKeyPair {
    QByteArray publicKey;  // 32-byte raw X25519 public key
    QByteArray privateKey; // 32-byte raw X25519 private key (must be zeroized after use)
};

struct DerivedSessionKeys {
    QByteArray authKey;         // 32-byte HKDF-SHA256 key for mutual HMAC-SHA256 confirmation
    QString sasCode;            // 6-digit Short Authentication String for out-of-band MITM verification
    QString sessionFingerprint; // 64-hex SHA-256 transcript-bound peer fingerprint
};

struct PairingSession {
    QString sessionId;
    PairingMethod method = PairingMethod::QrCode;
    QString targetDeviceId;        // optional existing DeviceRecord::deviceId
    QString peerDisplayName;
    QString peerModelHint;
    TransportType transport = TransportType::KdeConnect;
    QString transportDeviceId;
    QString endpointLabel;
    QString sourceKey;             // rate-limiting source identifier

    QByteArray localPublicKey;     // ephemeral 32-byte X25519 public key
    QByteArray peerPublicKey;      // peer's ephemeral 32-byte X25519 public key
    QString localNonce;            // ephemeral 128-bit hex nonce
    QString peerNonce;             // received from peer
    QString qrPayload;             // ephemeral QR URI (includes sid, nonce, localPublicKey, exp; NO secrets)
    QString manualCodeDisplay;     // ephemeral display-only code (never logged or persisted)
    QString sasCode;               // 6-digit Short Authentication String derived via HKDF-SHA256
    QString verifiedFingerprint;   // derived ONLY after X25519 + HKDF-SHA256 + mutual HMAC-SHA256

    QDateTime createdAtUtc;
    QDateTime expiresAtUtc;

    int failedAttempts = 0;
    int maxFailedAttempts = 5;

    bool mutualAuthVerified = false;
    bool sasConfirmed = false;
    bool localConfirmed = false;
    bool remoteConfirmed = false;
    bool cancelled = false;
    bool completed = false;
};

class PairingManager : public QObject {
    Q_OBJECT

public:
    using ClockFn = std::function<QDateTime()>;

    explicit PairingManager(DeviceRegistry *registry, QObject *parent = nullptr);
    ~PairingManager() override;

    /// Injectable UTC clock for deterministic TTL/expiration unit tests.
    void setClock(ClockFn clockFn);
    QDateTime nowUtc() const;

    /// OpenSSL X25519 & HKDF-SHA256 primitives (no custom cryptography).
    static EphemeralKeyPair generateX25519KeyPair();
    static QByteArray computeX25519SharedSecret(const QByteArray &localPrivateKey,
                                                const QByteArray &peerPublicKey);
    static DerivedSessionKeys deriveSessionKeys(const QByteArray &x25519SharedSecret,
                                                const QString &sessionId,
                                                PairingMethod method,
                                                const QByteArray &localPublicKey,
                                                const QByteArray &peerPublicKey,
                                                const QString &localNonce,
                                                const QString &peerNonce,
                                                const QString &localIdentity,
                                                const QString &peerIdentity,
                                                const QString &manualCode = QString());

    /// Compute standard HMAC-SHA256 mutual confirmation tag over the session transcript.
    static QString computeChallengeProof(const QByteArray &authKey,
                                         const QString &sessionId,
                                         const QString &localNonce,
                                         const QString &peerNonce,
                                         const QString &signerIdentity,
                                         const QByteArray &signerPublicKey);

    /// Securely zeroize a QByteArray in-place using OPENSSL_cleanse.
    static void secureZero(QByteArray &buf);

    /// 1. Start ephemeral QR code pairing session (default 120s TTL).
    PairingSession startQrSession(const QString &localEndpointLabel,
                                  TransportType transport = TransportType::KdeConnect,
                                  int ttlSeconds = 120);

    /// 2. Start local network pairing session for a user-selected discovered endpoint.
    PairingSession startLanSession(const DiscoveredEndpoint &endpoint,
                                   const QString &existingDeviceId = QString(),
                                   int ttlSeconds = 120);

    /// 3. Start manual connection code pairing session (CSPRNG code + X25519, default 180s TTL).
    PairingSession startManualCodeSession(const QString &peerDisplayName,
                                          TransportType transport = TransportType::KdeConnect,
                                          const QString &transportDeviceId = QString(),
                                          int ttlSeconds = 180);

    /// Verify a manual pairing code submitted by the user/peer (rate-limited, never logged).
    DeviceError verifyManualCode(const QString &sessionId, const QString &submittedCode);

    /// Perform X25519 key agreement + HKDF-SHA256 derivation + mutual HMAC-SHA256 verification
    /// with anti-replay and per-source rate-limit protection.
    DeviceError verifyPeerMutualAuth(const QString &sessionId,
                                     const QString &peerIdentity,
                                     const QByteArray &peerPublicKey,
                                     const QString &peerNonce,
                                     const QString &peerProofHex,
                                     QString *localProofOut = nullptr,
                                     QString *sasCodeOut = nullptr);

    /// Mandatory Short Authentication String (SAS) verification:
    /// user must compare the 6-digit SAS on both devices before Trusted transition.
    DeviceError confirmSasMatch(const QString &sessionId, const QString &observedSasCode);

    /// Two-sided explicit user confirmation (after visual SAS / identity verification).
    DeviceError confirmLocal(const QString &sessionId);
    DeviceError confirmRemote(const QString &sessionId);

    /// Finalize pairing ONLY when mutualAuthVerified && localConfirmed && remoteConfirmed.
    DeviceError finalizePairing(const QString &sessionId, QString *pairedDeviceIdOut = nullptr);

    /// Cancel an in-flight pairing session cleanly and wipe ephemeral secrets.
    DeviceError cancelSession(const QString &sessionId);

    /// Abort any active LAN pairing sessions safely on network change/disconnect.
    void handleNetworkChange();

    /// Revoke trust for a physical device, clear its pairing_fingerprint evidence,
    /// and invalidate any active/pending pairing sessions for that device.
    DeviceError revokeDeviceTrust(const QString &deviceId);

    std::optional<PairingSession> session(const QString &sessionId) const;
    QList<PairingSession> activeSessions() const;

signals:
    void sessionUpdated(const QString &sessionId);
    void pairingCompleted(const QString &deviceId);
    void pairingFailed(const QString &sessionId, const QString &reason);

private:
    static QByteArray randomBytes(int count);
    static QString generateManualCode();
    static bool constantTimeEquals(const QByteArray &a, const QByteArray &b);
    DeviceError validateSessionActive(const PairingSession &s) const;
    void wipeSessionSecrets(const QString &sessionId);
    void recordSourceFailure(const QString &sourceKey);
    bool isSourceRateLimited(const QString &sourceKey) const;

    static constexpr int kMaxSourceFailures = 10;

    DeviceRegistry *m_registry = nullptr;
    ClockFn m_clock;
    QHash<QString, PairingSession> m_sessions;
    QHash<QString, QByteArray> m_ephemeralPrivateKeys; // 32-byte X25519 private keys, wiped with OPENSSL_cleanse
    QHash<QString, int> m_sourceFailures;              // per-source failure counter
    QSet<QString> m_consumedSessions;                  // anti-replay
    QSet<QString> m_consumedNonces;                    // anti-replay
};

} // namespace zethropol::devicecenter

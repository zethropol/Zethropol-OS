#pragma once

#include <QByteArray>
#include <QString>

namespace zethropol::devicecenter::agent {

struct SasResult {
    bool ok = false;
    QByteArray prk;
    QByteArray sasConfirmKey;
    QString sasCode;
    QByteArray sasConfirmationTag;
};

struct SelfSignedTlsMaterial {
    bool ok = false;
    QByteArray certPem;
    QByteArray keyPem;
    QByteArray certDer;
    QByteArray certSha256Pin;
};

class AgentCrypto {
public:
    static QByteArray sha256(const QByteArray &data);
    static QByteArray hmacSha256(const QByteArray &key, const QByteArray &data);
    static bool constantTimeEquals(const QByteArray &a, const QByteArray &b);
    static void secureCleanse(QByteArray &buf);

    static QByteArray computeClientQrHmac(const QByteArray &qrSecret, const QByteArray &t1Hash);
    static QByteArray computeServerQrHmac(const QByteArray &qrSecret, const QByteArray &t1Hash, const QByteArray &clientQrHmac);

    static QByteArray hkdfExtract(const QByteArray &salt, const QByteArray &ikm);
    static QByteArray hkdfExpand(const QByteArray &prk, const QByteArray &info, int length);
    static SasResult deriveSasAndTag(const QByteArray &qrSecret,
                                     const QByteArray &serverNonce,
                                     const QByteArray &clientNonce,
                                     const QByteArray &t2Hash);

    /// Single-hash SHA256withECDSA verification over rawMessage using 91-byte P-256 SPKI DER.
    /// Rejects oversized (>72B), malformed, or trailing-byte DER signatures.
    static bool verifyP256EcdsaDer(const QByteArray &spkiDer,
                                   const QByteArray &rawMessage,
                                   const QByteArray &signatureDer);

    /// Generates a self-signed P-256 TLS server certificate (separate from identity key)
    /// with CA:FALSE, KeyUsage: digitalSignature, ExtendedKeyUsage: serverAuth.
    static SelfSignedTlsMaterial generateSelfSignedTlsCertP256(const QString &commonName,
                                                               int validDays = 365);
};

} // namespace zethropol::devicecenter::agent

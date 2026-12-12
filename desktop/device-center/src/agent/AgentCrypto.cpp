#include "agent/AgentCrypto.h"

#include <cstring>

#include <openssl/bio.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

namespace zethropol::devicecenter::agent {

namespace {
constexpr int kMaxEcdsaDerBytes = 72;
constexpr quint64 kSasRejectionLimit = 2147000000ULL;
constexpr int kMaxSasRounds = 16;

bool addX509Ext(X509 *cert, int nid, const char *value)
{
    X509V3_CTX ctx;
    X509V3_set_ctx_nodb(&ctx);
    X509V3_set_ctx(&ctx, cert, cert, nullptr, nullptr, 0);
    X509_EXTENSION *ext = X509V3_EXT_conf_nid(nullptr, &ctx, nid, value);
    if (!ext) {
        return false;
    }
    const int ok = X509_add_ext(cert, ext, -1);
    X509_EXTENSION_free(ext);
    return ok == 1;
}
} // namespace

QByteArray AgentCrypto::sha256(const QByteArray &data)
{
    QByteArray out(32, '\0');
    unsigned int outLen = 0;
    EVP_Digest(data.constData(), static_cast<size_t>(data.size()),
               reinterpret_cast<unsigned char *>(out.data()), &outLen,
               EVP_sha256(), nullptr);
    return out;
}

QByteArray AgentCrypto::hmacSha256(const QByteArray &key, const QByteArray &data)
{
    QByteArray out(32, '\0');
    unsigned int outLen = 0;
    HMAC(EVP_sha256(),
         key.constData(), key.size(),
         reinterpret_cast<const unsigned char *>(data.constData()),
         static_cast<size_t>(data.size()),
         reinterpret_cast<unsigned char *>(out.data()), &outLen);
    return out;
}

bool AgentCrypto::constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size()) {
        return false;
    }
    if (a.isEmpty()) {
        return true;
    }
    return CRYPTO_memcmp(a.constData(), b.constData(), static_cast<size_t>(a.size())) == 0;
}

void AgentCrypto::secureCleanse(QByteArray &buf)
{
    if (!buf.isEmpty()) {
        OPENSSL_cleanse(buf.data(), static_cast<size_t>(buf.size()));
        buf.clear();
    }
}

QByteArray AgentCrypto::computeClientQrHmac(const QByteArray &qrSecret, const QByteArray &t1Hash)
{
    QByteArray msg = QByteArrayLiteral("ZETHROPOL-QR-CLIENT-V1");
    msg.append(t1Hash);
    return hmacSha256(qrSecret, msg);
}

QByteArray AgentCrypto::computeServerQrHmac(const QByteArray &qrSecret,
                                            const QByteArray &t1Hash,
                                            const QByteArray &clientQrHmac)
{
    QByteArray msg = QByteArrayLiteral("ZETHROPOL-QR-SERVER-V1");
    msg.append(t1Hash);
    msg.append(clientQrHmac);
    return hmacSha256(qrSecret, msg);
}

QByteArray AgentCrypto::hkdfExtract(const QByteArray &salt, const QByteArray &ikm)
{
    return hmacSha256(salt, ikm);
}

QByteArray AgentCrypto::hkdfExpand(const QByteArray &prk, const QByteArray &info, int length)
{
    if (length <= 0 || length > 255 * 32) {
        return {};
    }
    QByteArray out;
    out.reserve(length);
    QByteArray t;
    unsigned char counter = 1;
    while (out.size() < length) {
        QByteArray input = t;
        input.append(info);
        input.append(static_cast<char>(counter));
        t = hmacSha256(prk, input);
        out.append(t);
        ++counter;
    }
    out.truncate(length);
    return out;
}

SasResult AgentCrypto::deriveSasAndTag(const QByteArray &qrSecret,
                                       const QByteArray &serverNonce,
                                       const QByteArray &clientNonce,
                                       const QByteArray &t2Hash)
{
    SasResult res;
    if (qrSecret.size() != 32 || serverNonce.size() != 32 || clientNonce.size() != 32 || t2Hash.size() != 32) {
        return res;
    }
    QByteArray salt = serverNonce;
    salt.append(clientNonce);
    res.prk = hkdfExtract(salt, qrSecret);

    QByteArray keyInfo = QByteArrayLiteral("ZETHROPOL-SAS-KEY-V1");
    keyInfo.append(t2Hash);
    res.sasConfirmKey = hkdfExpand(res.prk, keyInfo, 32);

    for (int round = 0; round < kMaxSasRounds; ++round) {
        QByteArray codeInfo = QByteArrayLiteral("ZETHROPOL-SAS-CODE-V1");
        codeInfo.append(t2Hash);
        codeInfo.append(static_cast<char>(round));
        const QByteArray block = hkdfExpand(res.prk, codeInfo, 32);
        for (int i = 0; i < 8; ++i) {
            const quint32 raw = (static_cast<quint32>(static_cast<unsigned char>(block[4 * i])) << 24)
                | (static_cast<quint32>(static_cast<unsigned char>(block[4 * i + 1])) << 16)
                | (static_cast<quint32>(static_cast<unsigned char>(block[4 * i + 2])) << 8)
                | static_cast<quint32>(static_cast<unsigned char>(block[4 * i + 3]));
            const quint64 u = static_cast<quint64>(raw & 0x7FFFFFFFU);
            if (u < kSasRejectionLimit) {
                res.sasCode = QString::number(u % 1000000ULL).rightJustified(6, QLatin1Char('0'));
                break;
            }
        }
        if (!res.sasCode.isEmpty()) {
            break;
        }
    }
    if (res.sasCode.isEmpty()) {
        return res;
    }

    QByteArray tagMsg = QByteArrayLiteral("ZETHROPOL-SAS-TAG-V1");
    tagMsg.append(t2Hash);
    tagMsg.append(res.sasCode.toLatin1());
    res.sasConfirmationTag = hmacSha256(res.sasConfirmKey, tagMsg);
    res.ok = true;
    return res;
}

bool AgentCrypto::verifyP256EcdsaDer(const QByteArray &spkiDer,
                                     const QByteArray &rawMessage,
                                     const QByteArray &signatureDer)
{
    if (spkiDer.size() != 91 || signatureDer.size() < 8 || signatureDer.size() > kMaxEcdsaDerBytes) {
        return false;
    }
    // Strict ASN.1 SEQUENCE length check (rejects trailing bytes)
    if (static_cast<unsigned char>(signatureDer[0]) != 0x30) {
        return false;
    }
    const int seqLen = static_cast<unsigned char>(signatureDer[1]);
    if (seqLen >= 0x80 || 2 + seqLen != signatureDer.size()) {
        return false;
    }

    const unsigned char *p = reinterpret_cast<const unsigned char *>(spkiDer.constData());
    EVP_PKEY *pkey = d2i_PUBKEY(nullptr, &p, spkiDer.size());
    if (!pkey) {
        return false;
    }
    bool validCurve = false;
    if (EVP_PKEY_base_id(pkey) == EVP_PKEY_EC) {
        char grp[64] = {};
        size_t glen = 0;
        if (EVP_PKEY_get_utf8_string_param(pkey, "group", grp, sizeof(grp), &glen) == 1) {
            validCurve = (std::strcmp(grp, "prime256v1") == 0 || std::strcmp(grp, "P-256") == 0);
        }
    }
    if (!validCurve) {
        EVP_PKEY_free(pkey);
        return false;
    }

    EVP_MD_CTX *mctx = EVP_MD_CTX_new();
    const bool ok = mctx
        && EVP_DigestVerifyInit(mctx, nullptr, EVP_sha256(), nullptr, pkey) == 1
        && EVP_DigestVerify(mctx,
                            reinterpret_cast<const unsigned char *>(signatureDer.constData()),
                            static_cast<size_t>(signatureDer.size()),
                            reinterpret_cast<const unsigned char *>(rawMessage.constData()),
                            static_cast<size_t>(rawMessage.size())) == 1;
    if (mctx) EVP_MD_CTX_free(mctx);
    EVP_PKEY_free(pkey);
    return ok;
}

SelfSignedTlsMaterial AgentCrypto::generateSelfSignedTlsCertP256(const QString &commonName, int validDays)
{
    SelfSignedTlsMaterial out;
    EVP_PKEY_CTX *kctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
    EVP_PKEY *pkey = nullptr;
    if (!kctx || EVP_PKEY_keygen_init(kctx) <= 0
        || EVP_PKEY_CTX_set_ec_paramgen_curve_nid(kctx, NID_X9_62_prime256v1) <= 0
        || EVP_PKEY_keygen(kctx, &pkey) <= 0) {
        if (kctx) EVP_PKEY_CTX_free(kctx);
        if (pkey) EVP_PKEY_free(pkey);
        return out;
    }
    EVP_PKEY_CTX_free(kctx);

    X509 *x509 = X509_new();
    if (!x509) {
        EVP_PKEY_free(pkey);
        return out;
    }
    X509_set_version(x509, 2); // v3
    unsigned char serialBytes[8] = {};
    RAND_bytes(serialBytes, sizeof(serialBytes));
    serialBytes[0] &= 0x7F;
    ASN1_INTEGER *serial = ASN1_INTEGER_new();
    BIGNUM *bn = BN_bin2bn(serialBytes, sizeof(serialBytes), nullptr);
    BN_to_ASN1_INTEGER(bn, serial);
    X509_set_serialNumber(x509, serial);
    BN_free(bn);
    ASN1_INTEGER_free(serial);

    X509_gmtime_adj(X509_getm_notBefore(x509), -60);
    X509_gmtime_adj(X509_getm_notAfter(x509), static_cast<long>(validDays) * 86400L);
    X509_set_pubkey(x509, pkey);

    X509_NAME *name = X509_NAME_new();
    const QByteArray cn = commonName.toUtf8();
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_UTF8,
                               reinterpret_cast<const unsigned char *>(cn.constData()), cn.size(), -1, 0);
    X509_set_subject_name(x509, name);
    X509_set_issuer_name(x509, name);
    X509_NAME_free(name);

    const bool extOk = addX509Ext(x509, NID_basic_constraints, "critical,CA:FALSE")
        && addX509Ext(x509, NID_key_usage, "critical,digitalSignature")
        && addX509Ext(x509, NID_ext_key_usage, "serverAuth");

    if (!extOk || X509_sign(x509, pkey, EVP_sha256()) <= 0) {
        X509_free(x509);
        EVP_PKEY_free(pkey);
        return out;
    }

    int derLen = i2d_X509(x509, nullptr);
    out.certDer.resize(derLen);
    unsigned char *derPtr = reinterpret_cast<unsigned char *>(out.certDer.data());
    i2d_X509(x509, &derPtr);
    out.certSha256Pin = sha256(out.certDer);

    BIO *cbio = BIO_new(BIO_s_mem());
    PEM_write_bio_X509(cbio, x509);
    char *cp = nullptr;
    long cl = BIO_get_mem_data(cbio, &cp);
    out.certPem = QByteArray(cp, static_cast<int>(cl));
    BIO_free(cbio);

    BIO *kbio = BIO_new(BIO_s_mem());
    PEM_write_bio_PrivateKey(kbio, pkey, nullptr, nullptr, 0, nullptr, nullptr);
    char *kp = nullptr;
    long kl = BIO_get_mem_data(kbio, &kp);
    out.keyPem = QByteArray(kp, static_cast<int>(kl));
    BIO_free(kbio);

    X509_free(x509);
    EVP_PKEY_free(pkey);
    out.ok = true;
    return out;
}

} // namespace zethropol::devicecenter::agent

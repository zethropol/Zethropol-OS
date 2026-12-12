#pragma once

#include "core/DeviceTypes.h"

#include <QByteArray>
#include <QString>

namespace zethropol::devicecenter::agent {

/**
 * Persistent P-256 ECDSA device identity key store for Linux Device Center.
 * - Directory: ~/.local/share/zethropol-device-center/ (0700)
 * - Key file:  identity_p256.pem (0600, O_NOFOLLOW | O_CREAT | O_EXCL)
 * - NEVER overwrites an existing key automatically or silently replaces a corrupt key.
 * - Strictly separate from TLS server certificate/private key.
 */
class AgentIdentityStore {
public:
    explicit AgentIdentityStore(const QString &baseDirOverride = QString());

    QString baseDirectory() const { return m_baseDir; }
    QString identityKeyPath() const;

    /// Ensures a valid P-256 identity key exists.
    /// If the file exists but is corrupt, a symlink, or inaccessible, returns error WITHOUT overwriting it.
    DeviceError ensureOrLoad();

    bool isLoaded() const { return !m_spkiDer.isEmpty(); }
    QByteArray publicKeySpkiDer() const { return m_spkiDer; }

    /// Single-hash SHA256withECDSA signature (ASN.1 DER) over rawMessage.
    DeviceError signSha256Ecdsa(const QByteArray &rawMessage, QByteArray *outSignatureDer) const;

private:
    DeviceError loadExistingKey(const QString &path);
    DeviceError createNewKeyAtomic(const QString &path);

    QString m_baseDir;
    QByteArray m_spkiDer;
    QByteArray m_privatePem; // Kept in memory only when loaded; cleansed in destructor
public:
    ~AgentIdentityStore();
};

} // namespace zethropol::devicecenter::agent

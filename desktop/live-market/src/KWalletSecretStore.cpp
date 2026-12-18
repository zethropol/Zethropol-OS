#include "KWalletSecretStore.h"

#ifdef ZETHROPOL_HAS_KWALLET
#include <KWallet>
#endif

namespace Zethropol::LiveMarket {

KWalletSecretStore::KWalletSecretStore(QString folderName)
    : m_folderName(std::move(folderName))
{
}

bool KWalletSecretStore::isAvailable() const
{
#ifdef ZETHROPOL_HAS_KWALLET
    return KWallet::Wallet::isEnabled();
#else
    return false;
#endif
}

bool KWalletSecretStore::storeSecret(const QString &key, const QString &value, QString *errorOut)
{
    if (key.trimmed().isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Secret key cannot be empty.");
        return false;
    }
#ifdef ZETHROPOL_HAS_KWALLET
    if (!KWallet::Wallet::isEnabled()) {
        if (errorOut) *errorOut = QStringLiteral("KDE Wallet is disabled; refusing plaintext fallback.");
        return false;
    }
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (!wallet || !wallet->isOpen()) {
        if (errorOut) *errorOut = QStringLiteral("KDE Wallet could not be opened.");
        return false;
    }
    if (!wallet->hasFolder(m_folderName))
        wallet->createFolder(m_folderName);
    wallet->setFolder(m_folderName);
    if (wallet->writePassword(key, value) != 0) {
        if (errorOut) *errorOut = QStringLiteral("KDE Wallet failed to store secret.");
        return false;
    }
    return true;
#else
    Q_UNUSED(value);
    if (errorOut) *errorOut = QStringLiteral("Built without KF6::Wallet support; refusing plaintext storage.");
    return false;
#endif
}

QString KWalletSecretStore::readSecret(const QString &key, QString *errorOut) const
{
    if (key.trimmed().isEmpty())
        return {};
#ifdef ZETHROPOL_HAS_KWALLET
    if (!KWallet::Wallet::isEnabled()) {
        if (errorOut) *errorOut = QStringLiteral("KDE Wallet is disabled.");
        return {};
    }
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (!wallet || !wallet->isOpen() || !wallet->hasFolder(m_folderName)) {
        return {};
    }
    wallet->setFolder(m_folderName);
    QString password;
    if (wallet->readPassword(key, password) == 0)
        return password;
    return {};
#else
    if (errorOut) *errorOut = QStringLiteral("Built without KF6::Wallet support.");
    return {};
#endif
}

bool KWalletSecretStore::removeSecret(const QString &key, QString *errorOut)
{
    if (key.trimmed().isEmpty())
        return false;
#ifdef ZETHROPOL_HAS_KWALLET
    std::unique_ptr<KWallet::Wallet> wallet(
        KWallet::Wallet::openWallet(KWallet::Wallet::NetworkWallet(), 0, KWallet::Wallet::Synchronous));
    if (!wallet || !wallet->isOpen() || !wallet->hasFolder(m_folderName)) {
        if (errorOut) *errorOut = QStringLiteral("KDE Wallet unavailable.");
        return false;
    }
    wallet->setFolder(m_folderName);
    return wallet->removeEntry(key) == 0;
#else
    if (errorOut) *errorOut = QStringLiteral("Built without KF6::Wallet support.");
    return false;
#endif
}

} // namespace Zethropol::LiveMarket

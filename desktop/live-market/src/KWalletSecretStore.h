#pragma once

#include "ISecretStore.h"

namespace Zethropol::LiveMarket {

// KDE Wallet (KF6::Wallet) backed secret store.
// Fail-closed: never writes API keys to SQLite or plaintext config files.
class KWalletSecretStore final : public ISecretStore {
public:
    explicit KWalletSecretStore(QString folderName = QStringLiteral("ZethropolLiveMarket"));
    bool isAvailable() const override;
    bool storeSecret(const QString &key, const QString &value, QString *errorOut = nullptr) override;
    QString readSecret(const QString &key, QString *errorOut = nullptr) const override;
    bool removeSecret(const QString &key, QString *errorOut = nullptr) override;

private:
    QString m_folderName;
};

} // namespace Zethropol::LiveMarket

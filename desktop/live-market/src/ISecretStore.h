#pragma once

#include <QHash>
#include <QString>

namespace Zethropol::LiveMarket {

class ISecretStore {
public:
    virtual ~ISecretStore() = default;
    virtual bool isAvailable() const = 0;
    virtual bool storeSecret(const QString &key, const QString &value, QString *errorOut = nullptr) = 0;
    virtual QString readSecret(const QString &key, QString *errorOut = nullptr) const = 0;
    virtual bool removeSecret(const QString &key, QString *errorOut = nullptr) = 0;
};

class InMemorySecretStore final : public ISecretStore {
public:
    bool isAvailable() const override { return true; }
    bool storeSecret(const QString &key, const QString &value, QString * = nullptr) override
    {
        if (key.trimmed().isEmpty())
            return false;
        m_map.insert(key, value);
        return true;
    }
    QString readSecret(const QString &key, QString * = nullptr) const override
    {
        return m_map.value(key);
    }
    bool removeSecret(const QString &key, QString * = nullptr) override
    {
        return m_map.remove(key) > 0;
    }

private:
    QHash<QString, QString> m_map;
};

} // namespace Zethropol::LiveMarket

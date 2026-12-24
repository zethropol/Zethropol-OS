#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class VaultServiceClient : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool serviceAvailable READ serviceAvailable NOTIFY stateChanged)
    Q_PROPERTY(QString vaultState READ vaultState NOTIFY stateChanged)
    Q_PROPERTY(QString backend READ backend NOTIFY stateChanged)
    Q_PROPERTY(QString containerPath READ containerPath NOTIFY stateChanged)
    Q_PROPERTY(qulonglong sizeGib READ sizeGib NOTIFY stateChanged)
    Q_PROPERTY(int activeClients READ activeClients NOTIFY stateChanged)
    Q_PROPERTY(int subvolumeCount READ subvolumeCount NOTIFY stateChanged)
    Q_PROPERTY(QString activeCoreVersion READ activeCoreVersion NOTIFY stateChanged)
    Q_PROPERTY(bool recoveryKeyEnrolled READ recoveryKeyEnrolled NOTIFY stateChanged)
    Q_PROPERTY(int externalBackups READ externalBackups NOTIFY stateChanged)
    Q_PROPERTY(bool recoveryReady READ recoveryReady NOTIFY stateChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY stateChanged)
    Q_PROPERTY(QVariantList subvolumes READ subvolumes NOTIFY stateChanged)
    Q_PROPERTY(QVariantList snapshots READ snapshots NOTIFY stateChanged)

public:
    explicit VaultServiceClient(QObject *parent = nullptr);

    bool serviceAvailable() const { return m_serviceAvailable; }
    QString vaultState() const { return m_vaultState; }
    QString backend() const { return m_backend; }
    QString containerPath() const { return m_containerPath; }
    qulonglong sizeGib() const { return m_sizeGib; }
    int activeClients() const { return m_activeClients; }
    int subvolumeCount() const { return m_subvolumeCount; }
    QString activeCoreVersion() const { return m_activeCoreVersion; }
    bool recoveryKeyEnrolled() const { return m_recoveryKeyEnrolled; }
    int externalBackups() const { return m_externalBackups; }
    bool recoveryReady() const { return m_recoveryReady; }
    QString lastMessage() const { return m_lastMessage; }
    QVariantList subvolumes() const { return m_subvolumes; }
    QVariantList snapshots() const { return m_snapshots; }

    // Deterministic JSON parsers (also used by QTest)
    bool applyStatusJson(const QString &json);
    bool applyReadinessJson(const QString &json);
    bool applySubvolumesJson(const QString &json);
    bool applySnapshotsJson(const QString &json);

public slots:
    void refresh();
    void unlock(const QString &passphrase);
    void lock();
    void createSnapshot(const QString &reason);
    void rollbackCore();

signals:
    void stateChanged();

private:
    QString callStringMethod(const QString &method, const QVariantList &args = {}, bool *okOut = nullptr);

    bool m_serviceAvailable = false;
    QString m_vaultState = QStringLiteral("offline");
    QString m_backend = QStringLiteral("loopback_container");
    QString m_containerPath = QStringLiteral("/var/lib/zethropol/vault.luks");
    qulonglong m_sizeGib = 0;
    int m_activeClients = 0;
    int m_subvolumeCount = 0;
    QString m_activeCoreVersion = QStringLiteral("—");
    bool m_recoveryKeyEnrolled = false;
    int m_externalBackups = 0;
    bool m_recoveryReady = false;
    QString m_lastMessage = QStringLiteral("zethropol-vault servisi bekleniyor");
    QVariantList m_subvolumes;
    QVariantList m_snapshots;
};

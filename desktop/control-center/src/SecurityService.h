#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class SecurityService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString firewall READ firewall NOTIFY stateChanged)
    Q_PROPERTY(QString secureBoot READ secureBoot NOTIFY stateChanged)
    Q_PROPERTY(QString kernelLockdown READ kernelLockdown NOTIFY stateChanged)
    Q_PROPERTY(QStringList lsm READ lsm NOTIFY stateChanged)
    Q_PROPERTY(QString appArmor READ appArmor NOTIFY stateChanged)
    Q_PROPERTY(int failedServices READ failedServices NOTIFY stateChanged)
    Q_PROPERTY(QString firewallPreviewSummary READ firewallPreviewSummary NOTIFY stateChanged)
    Q_PROPERTY(QString contentPolicySummary READ contentPolicySummary NOTIFY stateChanged)
    Q_PROPERTY(QString aiGateSummary READ aiGateSummary NOTIFY stateChanged)

public:
    explicit SecurityService(QObject *parent = nullptr);

    QString firewall() const;
    QString secureBoot() const;
    QString kernelLockdown() const;
    QStringList lsm() const;
    QString appArmor() const;
    int failedServices() const;
    QString firewallPreviewSummary() const { return m_firewallPreviewSummary; }
    QString contentPolicySummary() const { return m_contentPolicySummary; }
    QString aiGateSummary() const { return m_aiGateSummary; }

public slots:
    void refresh();
    void previewFirewallProfile(const QString &profileName);
    void evaluateContentPolicy(const QString &target, const QString &profileName);
    void evaluateAiGate(const QString &agentId, const QString &payload, const QString &subvolume);

signals:
    void stateChanged();

private:
    QString m_firewall;
    QString m_secureBoot;
    QString m_kernelLockdown;
    QStringList m_lsm;
    QString m_appArmor;
    int m_failedServices = 0;
    QString m_firewallPreviewSummary = QStringLiteral("Önizleme için profil seçin (Standard / Strict / Offline-AI)");
    QString m_contentPolicySummary = QStringLiteral("S4 İçerik Politikası hazır (Strict / Standard)");
    QString m_aiGateSummary = QStringLiteral("S5 4-katmanlı AI Güvenlik Kapısı hazır");
    QTimer m_refreshTimer;
};

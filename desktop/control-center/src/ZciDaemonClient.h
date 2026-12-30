#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class ZciDaemonClient : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool serviceAvailable READ serviceAvailable NOTIFY stateChanged)
    Q_PROPERTY(QString daemonVersion READ daemonVersion NOTIFY stateChanged)
    Q_PROPERTY(bool policyReachable READ policyReachable NOTIFY stateChanged)
    Q_PROPERTY(QString passiveModelState READ passiveModelState NOTIFY stateChanged)
    Q_PROPERTY(qulonglong passiveModelVramMb READ passiveModelVramMb NOTIFY stateChanged)
    Q_PROPERTY(int activeSessionCount READ activeSessionCount NOTIFY stateChanged)
    Q_PROPERTY(int lockedOutSessionCount READ lockedOutSessionCount NOTIFY stateChanged)
    Q_PROPERTY(int activeSecurityAlertCount READ activeSecurityAlertCount NOTIFY stateChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY stateChanged)
    Q_PROPERTY(QVariantList sessions READ sessions NOTIFY stateChanged)
    Q_PROPERTY(QVariantList securityAlerts READ securityAlerts NOTIFY stateChanged)

public:
    explicit ZciDaemonClient(QObject *parent = nullptr);

    bool serviceAvailable() const { return m_serviceAvailable; }
    QString daemonVersion() const { return m_daemonVersion; }
    bool policyReachable() const { return m_policyReachable; }
    QString passiveModelState() const { return m_passiveModelState; }
    qulonglong passiveModelVramMb() const { return m_passiveModelVramMb; }
    int activeSessionCount() const { return m_activeSessionCount; }
    int lockedOutSessionCount() const { return m_lockedOutSessionCount; }
    int activeSecurityAlertCount() const { return m_activeSecurityAlertCount; }
    QString lastMessage() const { return m_lastMessage; }
    QVariantList sessions() const { return m_sessions; }
    QVariantList securityAlerts() const { return m_securityAlerts; }

    // Deterministic parsers (also used by QTest offline)
    bool applyDaemonStatusMap(const QVariantMap &data);
    bool applySessionsJsonList(const QStringList &items);
    bool applySecurityAlertsJsonList(const QStringList &items);

public slots:
    void refresh();
    void terminateSession(const QString &sessionId, const QString &reason = QStringLiteral("control-center-admin"));

private slots:
    void onSecurityAlertRaised(const QString &severity,
                               const QString &code,
                               const QString &agentId,
                               const QString &summary);

signals:
    void stateChanged();

private:
    QVariantMap callEnvelopeMethod(const QString &method, const QVariantList &args = {}, bool *okOut = nullptr);

    bool m_serviceAvailable = false;
    QString m_daemonVersion = QStringLiteral("—");
    bool m_policyReachable = false;
    QString m_passiveModelState = QStringLiteral("Standby");
    qulonglong m_passiveModelVramMb = 0;
    int m_activeSessionCount = 0;
    int m_lockedOutSessionCount = 0;
    int m_activeSecurityAlertCount = 0;
    QString m_lastMessage = QStringLiteral("zethropol-zci-daemon servisi bekleniyor");
    QVariantList m_sessions;
    QVariantList m_securityAlerts;
};

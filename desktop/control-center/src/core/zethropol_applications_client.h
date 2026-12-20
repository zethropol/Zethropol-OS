#pragma once
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QDBusInterface>

class ZethropolApplicationsClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList applicationsList READ applicationsList NOTIFY applicationsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)
public:
    explicit ZethropolApplicationsClient(QObject *parent = nullptr);
    QVariantList applicationsList() const { return m_applicationsList; }
    QString lastError() const { return m_lastError; }

    static QVariantList parseApplicationsEnvelope(const QString &json, bool *ok = nullptr, QString *errorOut = nullptr);

public slots:
    void refreshApplications();
    void searchApplications(const QString &query);
    QVariantMap getApplication(const QString &appId);
    void uninstallApplication(const QString &appId);
    void checkOperationStatus(const QString &operationId);
signals:
    void applicationsChanged();
    void errorOccurred(const QString &message);
    void operationInitiated(const QString &operationId);
    void operationStatusReceived(const QString &operationId, const QString &status, const QString &message);
private slots:
    void handleAppsSignal(const QVariantList &apps);
private:
    QDBusInterface *m_interface;
    QVariantList m_applicationsList;
    QString m_lastError;
};

#pragma once

#include <QDBusInterface>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class ZethropolUpdateClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    Q_PROPERTY(QVariantList availableUpdates READ availableUpdates NOTIFY updatesChecked)
    Q_PROPERTY(QVariantMap currentPlan READ currentPlan NOTIFY planBuilt)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)

public:
    explicit ZethropolUpdateClient(QObject *parent = nullptr);

    QVariantMap state() const { return m_state; }
    QVariantList availableUpdates() const { return m_availableUpdates; }
    QVariantMap currentPlan() const { return m_currentPlan; }
    QString lastError() const { return m_lastError; }

    static QVariantMap parseEnvelope(
        const QString &json,
        bool *ok = nullptr,
        QString *codeOut = nullptr,
        QString *messageOut = nullptr
    );

public slots:
    void refreshState();
    void checkUpdates();
    QVariantMap buildPlan(const QStringList &packages, bool snapshotVerified);
    QVariantMap applyPlan(const QString &planId, bool approved);

signals:
    void stateChanged();
    void updatesChecked();
    void planBuilt();
    void planApplied(const QVariantMap &result);
    void errorOccurred(const QString &code, const QString &message);

private slots:
    void handleDbusStateChanged(const QString &stateJson);

private:
    QDBusInterface *m_interface;
    QVariantMap m_state;
    QVariantList m_availableUpdates;
    QVariantMap m_currentPlan;
    QString m_lastError;
};

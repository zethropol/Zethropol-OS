#pragma once

#include <QDBusInterface>
#include <QObject>
#include <QVariantMap>

class ZethropolConfigurationClient : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)

public:
    explicit ZethropolConfigurationClient(QObject *parent = nullptr);

    QVariantMap state() const { return m_state; }
    QString lastError() const { return m_lastError; }

    static QVariantMap parseEnvelope(
        const QString &json,
        bool *ok = nullptr,
        QString *codeOut = nullptr,
        QString *messageOut = nullptr
    );

public slots:
    void refreshState();
    QVariantMap getValue(const QString &key);
    QVariantMap validateChanges(const QVariantMap &changes);
    QVariantMap applyChanges(const QVariantMap &changes);

signals:
    void stateChanged();
    void errorOccurred(const QString &code, const QString &message);

private slots:
    void handleDbusStateChanged(const QString &stateJson);

private:
    QDBusInterface *m_interface;
    QVariantMap m_state;
    QString m_lastError;
};

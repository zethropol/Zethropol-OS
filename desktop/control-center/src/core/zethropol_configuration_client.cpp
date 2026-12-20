#include "zethropol_configuration_client.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QJsonDocument>
#include <QJsonObject>

ZethropolConfigurationClient::ZethropolConfigurationClient(QObject *parent)
    : QObject(parent)
{
    m_interface = new QDBusInterface(
        QStringLiteral("org.zethropol.Configuration"),
        QStringLiteral("/org/zethropol/Configuration"),
        QStringLiteral("org.zethropol.Configuration.v1"),
        QDBusConnection::systemBus(),
        this
    );
    if (m_interface->isValid()) {
        QDBusConnection::systemBus().connect(
            QStringLiteral("org.zethropol.Configuration"),
            QStringLiteral("/org/zethropol/Configuration"),
            QStringLiteral("org.zethropol.Configuration.v1"),
            QStringLiteral("StateChanged"),
            this,
            SLOT(handleDbusStateChanged(QString))
        );
        refreshState();
    }
}

QVariantMap ZethropolConfigurationClient::parseEnvelope(
    const QString &json,
    bool *ok,
    QString *codeOut,
    QString *messageOut
) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (ok) *ok = false;
        if (codeOut) *codeOut = QStringLiteral("INVALID_JSON");
        if (messageOut) *messageOut = QStringLiteral("Invalid JSON response");
        return {};
    }
    const QJsonObject root = doc.object();
    const bool success = root.value(QStringLiteral("success")).toBool(false);
    if (ok) *ok = success;
    if (codeOut) *codeOut = root.value(QStringLiteral("code")).toString();
    if (messageOut) *messageOut = root.value(QStringLiteral("message")).toString();
    return root.value(QStringLiteral("data")).toObject().toVariantMap();
}

void ZethropolConfigurationClient::refreshState() {
    if (!m_interface || !m_interface->isValid()) return;
    QDBusMessage reply = m_interface->call(QStringLiteral("GetState"));
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return;
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (ok) {
        m_state = data;
        m_lastError.clear();
        emit stateChanged();
    } else {
        m_lastError = msg;
        emit errorOccurred(code, msg);
    }
}

QVariantMap ZethropolConfigurationClient::getValue(const QString &key) {
    if (!m_interface || !m_interface->isValid()) return {};
    QDBusMessage reply = m_interface->call(QStringLiteral("GetValue"), key);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (!ok) {
        m_lastError = msg;
        emit errorOccurred(code, msg);
        return {};
    }
    return data;
}

QVariantMap ZethropolConfigurationClient::validateChanges(const QVariantMap &changes) {
    if (!m_interface || !m_interface->isValid()) return {};
    const QString payload = QString::fromUtf8(
        QJsonDocument(QJsonObject::fromVariantMap(changes)).toJson(QJsonDocument::Compact)
    );
    QDBusMessage reply = m_interface->call(QStringLiteral("ValidateChanges"), payload);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (!ok) {
        m_lastError = msg;
        emit errorOccurred(code, msg);
        return {};
    }
    return data;
}

QVariantMap ZethropolConfigurationClient::applyChanges(const QVariantMap &changes) {
    if (!m_interface || !m_interface->isValid()) return {};
    const QString payload = QString::fromUtf8(
        QJsonDocument(QJsonObject::fromVariantMap(changes)).toJson(QJsonDocument::Compact)
    );
    QDBusMessage reply = m_interface->call(QStringLiteral("ApplyChanges"), payload);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (!ok) {
        m_lastError = msg;
        emit errorOccurred(code, msg);
        return {};
    }
    return data;
}

void ZethropolConfigurationClient::handleDbusStateChanged(const QString &stateJson) {
    const QJsonDocument doc = QJsonDocument::fromJson(stateJson.toUtf8());
    if (doc.isObject()) {
        m_state = doc.object().toVariantMap();
        emit stateChanged();
    }
}

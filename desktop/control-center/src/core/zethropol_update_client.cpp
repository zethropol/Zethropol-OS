#include "zethropol_update_client.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

ZethropolUpdateClient::ZethropolUpdateClient(QObject *parent)
    : QObject(parent)
{
    m_interface = new QDBusInterface(
        QStringLiteral("org.zethropol.Update"),
        QStringLiteral("/org/zethropol/Update"),
        QStringLiteral("org.zethropol.Update.v1"),
        QDBusConnection::systemBus(),
        this
    );
    if (m_interface->isValid()) {
        QDBusConnection::systemBus().connect(
            QStringLiteral("org.zethropol.Update"),
            QStringLiteral("/org/zethropol/Update"),
            QStringLiteral("org.zethropol.Update.v1"),
            QStringLiteral("StateChanged"),
            this,
            SLOT(handleDbusStateChanged(QString))
        );
        refreshState();
    }
}

QVariantMap ZethropolUpdateClient::parseEnvelope(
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

void ZethropolUpdateClient::refreshState() {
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

void ZethropolUpdateClient::checkUpdates() {
    if (!m_interface || !m_interface->isValid()) return;
    QDBusMessage reply = m_interface->call(QStringLiteral("CheckUpdates"));
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return;
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (ok) {
        m_availableUpdates = data.value(QStringLiteral("updates")).toList();
        m_lastError.clear();
        emit updatesChecked();
    } else {
        m_lastError = msg;
        emit errorOccurred(code, msg);
    }
}

QVariantMap ZethropolUpdateClient::buildPlan(const QStringList &packages, bool snapshotVerified) {
    if (!m_interface || !m_interface->isValid()) return {};
    QJsonObject req;
    req.insert(QStringLiteral("packages"), QJsonArray::fromStringList(packages));
    req.insert(QStringLiteral("snapshot_verified"), snapshotVerified);
    const QString payload = QString::fromUtf8(QJsonDocument(req).toJson(QJsonDocument::Compact));

    QDBusMessage reply = m_interface->call(QStringLiteral("BuildPlan"), payload);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (ok) {
        m_currentPlan = data;
        m_lastError.clear();
        emit planBuilt();
        return data;
    }
    m_lastError = msg;
    emit errorOccurred(code, msg);
    return {};
}

QVariantMap ZethropolUpdateClient::applyPlan(const QString &planId, bool approved) {
    if (!m_interface || !m_interface->isValid()) return {};
    QJsonObject req;
    req.insert(QStringLiteral("plan_id"), planId);
    req.insert(QStringLiteral("approved"), approved);
    const QString payload = QString::fromUtf8(QJsonDocument(req).toJson(QJsonDocument::Compact));

    QDBusMessage reply = m_interface->call(QStringLiteral("ApplyPlan"), payload);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    bool ok = false;
    QString code, msg;
    QVariantMap data = parseEnvelope(reply.arguments().at(0).toString(), &ok, &code, &msg);
    if (ok) {
        m_lastError.clear();
        emit planApplied(data);
        return data;
    }
    m_lastError = msg;
    emit errorOccurred(code, msg);
    return {};
}

void ZethropolUpdateClient::handleDbusStateChanged(const QString &stateJson) {
    const QJsonDocument doc = QJsonDocument::fromJson(stateJson.toUtf8());
    if (doc.isObject()) {
        m_state = doc.object().toVariantMap();
        emit stateChanged();
    }
}

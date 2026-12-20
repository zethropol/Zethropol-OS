#include "zethropol_applications_client.h"
#include <QDBusMessage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

ZethropolApplicationsClient::ZethropolApplicationsClient(QObject *parent) : QObject(parent) {
    m_interface = new QDBusInterface(
        "org.zethropol.Applications",
        "/org/zethropol/Applications",
        "org.zethropol.Applications.v1",
        QDBusConnection::systemBus(),
        this
    );
    if (m_interface->isValid()) {
        QDBusConnection::systemBus().connect(
            "org.zethropol.Applications",
            "/org/zethropol/Applications",
            "org.zethropol.Applications.v1",
            "applications_list_changed",
            this,
            SLOT(handleAppsSignal(QVariantList))
        );
        refreshApplications();
    }
}

QVariantList ZethropolApplicationsClient::parseApplicationsEnvelope(const QString &json, bool *ok, QString *errorOut) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (ok) *ok = false;
        if (errorOut) *errorOut = QStringLiteral("Invalid JSON response");
        return {};
    }
    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("success")).toBool(false)) {
        if (ok) *ok = false;
        if (errorOut) *errorOut = root.value(QStringLiteral("message")).toString();
        return {};
    }
    const QJsonObject data = root.value(QStringLiteral("data")).toObject();
    const QJsonArray apps = data.value(QStringLiteral("applications")).toArray();
    if (ok) *ok = true;
    return apps.toVariantList();
}

void ZethropolApplicationsClient::refreshApplications() {
    if (!m_interface || !m_interface->isValid()) return;
    QDBusMessage reply = m_interface->call("ListApplications");
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
        const QVariant first = reply.arguments().at(0);
        if (first.typeId() == QMetaType::QString) {
            bool ok = false;
            QString errMsg;
            QVariantList parsed = parseApplicationsEnvelope(first.toString(), &ok, &errMsg);
            if (ok) {
                m_applicationsList = parsed;
                m_lastError.clear();
                emit applicationsChanged();
            } else {
                m_lastError = errMsg;
                emit errorOccurred(errMsg);
            }
        } else {
            m_applicationsList = first.value<QVariantList>();
            emit applicationsChanged();
        }
    }
}

void ZethropolApplicationsClient::searchApplications(const QString &query) {
    if (!m_interface || !m_interface->isValid()) return;
    QDBusMessage reply = m_interface->call("SearchApplications", query);
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
        bool ok = false;
        QString errMsg;
        QVariantList parsed = parseApplicationsEnvelope(reply.arguments().at(0).toString(), &ok, &errMsg);
        if (ok) {
            m_applicationsList = parsed;
            m_lastError.clear();
            emit applicationsChanged();
        } else {
            m_lastError = errMsg;
            emit errorOccurred(errMsg);
        }
    }
}

QVariantMap ZethropolApplicationsClient::getApplication(const QString &appId) {
    if (!m_interface || !m_interface->isValid()) return {};
    QDBusMessage reply = m_interface->call("GetApplication", appId);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(reply.arguments().at(0).toString().toUtf8());
    if (!doc.isObject() || !doc.object().value(QStringLiteral("success")).toBool(false)) return {};
    return doc.object().value(QStringLiteral("data")).toObject().toVariantMap();
}

void ZethropolApplicationsClient::uninstallApplication(const QString &appId) {
    if (!m_interface || !m_interface->isValid()) return;
    QDBusMessage reply = m_interface->call("UninstallApplication", appId);
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
        emit operationInitiated(reply.arguments().at(0).value<QVariantMap>().value("operation_id").toString());
    }
}

void ZethropolApplicationsClient::checkOperationStatus(const QString &operationId) {
    if (!m_interface || !m_interface->isValid()) return;
    QDBusMessage reply = m_interface->call("GetOperationState", operationId);
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
        QVariantMap result = reply.arguments().at(0).value<QVariantMap>();
        emit operationStatusReceived(operationId, result.value("status").toString(), result.value("message").toString());
    }
}

void ZethropolApplicationsClient::handleAppsSignal(const QVariantList &apps) {
    m_applicationsList = apps;
    emit applicationsChanged();
}

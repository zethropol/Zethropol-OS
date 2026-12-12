#pragma once

#include "notifications/NotificationTypes.h"

#include <QList>
#include <QSet>
#include <QString>

namespace zethropol::devicecenter {

struct NotificationStoreLoadResult {
    bool ok = true;
    bool fileMissing = false;
    bool corruptOrUnsupported = false;
    QString errorMessage;
};

class NotificationStore {
public:
    static constexpr int kSchemaVersion = 1;

    explicit NotificationStore(const QString &storageDir = QString());

    [[nodiscard]] QString storageDir() const { return m_storageDir; }
    [[nodiscard]] QString notificationsFilePath() const;
    [[nodiscard]] QString securityEventsFilePath() const;
    [[nodiscard]] QString policyFilePath() const;

    NotificationStoreLoadResult loadNormalEvents(QList<NotificationEvent> &outEvents);
    NotificationStoreLoadResult loadSecurityEvents(QList<NotificationEvent> &outEvents);
    NotificationStoreLoadResult loadPolicy(NotificationPolicyState &outPolicy);

    bool saveNormalEvents(const QList<NotificationEvent> &events, QString *errorOut = nullptr, bool forceOverwrite = false);
    bool saveSecurityEvents(const QList<NotificationEvent> &events, QString *errorOut = nullptr, bool forceOverwrite = false);
    bool savePolicy(const NotificationPolicyState &policy, QString *errorOut = nullptr, bool forceOverwrite = false);

    [[nodiscard]] bool isFileProtectedDueToError(const QString &path) const
    {
        return m_protectedFiles.contains(path);
    }

private:
    NotificationStoreLoadResult loadEventsFile(const QString &path, QList<NotificationEvent> &outEvents);
    bool saveEventsFile(const QString &path, const QList<NotificationEvent> &events, QString *errorOut, bool forceOverwrite);
    bool writeJsonAtomic(const QString &path, const QByteArray &data, QString *errorOut, bool forceOverwrite);

    QString m_storageDir;
    QSet<QString> m_protectedFiles;
};

} // namespace zethropol::devicecenter

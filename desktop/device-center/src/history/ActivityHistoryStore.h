#pragma once

#include "history/ActivityHistoryTypes.h"

#include <QList>
#include <QString>

namespace zethropol::devicecenter {

struct ActivityStoreLoadResult {
    bool ok = true;
    bool fileMissing = false;
    bool corruptOrUnsupported = false;
    QString errorMessage;
};

class ActivityHistoryStore {
public:
    static constexpr int kSchemaVersion = 1;

    explicit ActivityHistoryStore(const QString &storageDir = QString());

    [[nodiscard]] QString storageDir() const { return m_storageDir; }
    [[nodiscard]] QString historyFilePath() const;

    ActivityStoreLoadResult load(QList<ActivityRecord> &outRecords);
    bool save(const QList<ActivityRecord> &records, QString *errorOut = nullptr, bool forceOverwrite = false);

    [[nodiscard]] bool isProtectedDueToError() const noexcept { return m_protected; }

private:
    QString m_storageDir;
    bool m_protected = false;
};

} // namespace zethropol::devicecenter

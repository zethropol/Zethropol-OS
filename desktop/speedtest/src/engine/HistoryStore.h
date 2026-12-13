#pragma once

#include "MeasurementTypes.h"

#include <QDateTime>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

namespace zethropol::speedtest {

struct HistoryRecord {
    qint64 id = 0;
    QDateTime timestampUtc;
    QString status; // "completed", "cancelled", "error"
    QString errorMessage;

    double downloadMbps = 0.0;
    double downloadMinMbps = 0.0;
    double downloadMaxMbps = 0.0;
    double uploadMbps = 0.0;
    double uploadMinMbps = 0.0;
    double uploadMaxMbps = 0.0;
    double pingMs = 0.0;
    double jitterMs = 0.0;
    double loadedPingDlMs = 0.0;
    double loadedPingUlMs = 0.0;
    qint64 bytesDownloaded = 0;
    qint64 bytesUploaded = 0;

    QString serverId;
    QString serverName;
    QString serverLocation;
    QString serverProvider;

    QString interfaceName;
    QString connectionType;
    QString ipProtocol;
    bool vpnDetected = false;
};

struct HistoryFilter {
    QDateTime fromUtc;
    QDateTime toUtc;
    QString serverQuery;   // matches serverName, serverLocation, or serverProvider
    bool onlyCompleted = false;
    int limit = 100;       // incremental paging; <= 0 means all
    int offset = 0;
};

struct HistorySummaryStats {
    int totalRecords = 0;
    int completedCount = 0;
    int cancelledCount = 0;
    int errorCount = 0;

    double avgDownloadMbps = 0.0;
    double medianDownloadMbps = 0.0;
    double maxDownloadMbps = 0.0;
    double minDownloadMbps = 0.0;

    double avgUploadMbps = 0.0;
    double medianUploadMbps = 0.0;
    double maxUploadMbps = 0.0;
    double minUploadMbps = 0.0;

    double avgPingMs = 0.0;
    double medianPingMs = 0.0;
    double avgJitterMs = 0.0;
    QDateTime lastTestUtc;
};

/// Persistent, unlimited SQLite (WAL mode) history store.
/// Completely independent of MeasurementEngine and Qt Quick UI.
class HistoryStore
{
public:
    explicit HistoryStore(const QString &dbPathOverride = QString());
    ~HistoryStore();

    bool open();
    void close();
    bool isOpen() const { return m_open; }
    QString databasePath() const { return m_dbPath; }
    QString lastError() const { return m_lastError; }

    qint64 insertRecord(const HistoryRecord &rec);
    QVector<HistoryRecord> queryRecords(const HistoryFilter &filter = {}) const;
    HistorySummaryStats computeSummary(const HistoryFilter &filter = {}) const;
    bool deleteRecord(qint64 id);
    bool clearAll();

    /// Streaming export to UTF-8 CSV (RFC 4180 escaping) or structured JSON (schemaVersion: 1).
    bool exportCsv(const QString &filePath, const HistoryFilter &filter = {}) const;
    bool exportJson(const QString &filePath, const HistoryFilter &filter = {}) const;

    static QString escapeCsvField(const QString &field);
    static QVariantMap recordToVariantMap(const HistoryRecord &rec);
    static QVariantMap summaryToVariantMap(const HistorySummaryStats &s);

private:
    static QString resolveDefaultDbPath();
    QString buildWhereClause(const HistoryFilter &filter, QVariantList &bindValues) const;

    QString m_dbPath;
    QString m_connectionName;
    bool m_open = false;
    mutable QString m_lastError;
};

} // namespace zethropol::speedtest

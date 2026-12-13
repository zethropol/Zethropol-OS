#include "HistoryStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTextStream>
#include <QUuid>
#include <algorithm>

namespace zethropol::speedtest {

namespace {

double medianOf(QVector<double> v)
{
    if (v.isEmpty()) return 0.0;
    std::sort(v.begin(), v.end());
    const int n = v.size();
    return (n % 2 == 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

HistoryRecord recordFromQuery(const QSqlQuery &q)
{
    HistoryRecord r;
    r.id = q.value(0).toLongLong();
    r.timestampUtc = QDateTime::fromString(q.value(1).toString(), Qt::ISODateWithMs);
    r.status = q.value(2).toString();
    r.errorMessage = q.value(3).toString();
    r.downloadMbps = q.value(4).toDouble();
    r.downloadMinMbps = q.value(5).toDouble();
    r.downloadMaxMbps = q.value(6).toDouble();
    r.uploadMbps = q.value(7).toDouble();
    r.uploadMinMbps = q.value(8).toDouble();
    r.uploadMaxMbps = q.value(9).toDouble();
    r.pingMs = q.value(10).toDouble();
    r.jitterMs = q.value(11).toDouble();
    r.loadedPingDlMs = q.value(12).toDouble();
    r.loadedPingUlMs = q.value(13).toDouble();
    r.bytesDownloaded = q.value(14).toLongLong();
    r.bytesUploaded = q.value(15).toLongLong();
    r.serverId = q.value(16).toString();
    r.serverName = q.value(17).toString();
    r.serverLocation = q.value(18).toString();
    r.serverProvider = q.value(19).toString();
    r.interfaceName = q.value(20).toString();
    r.connectionType = q.value(21).toString();
    r.ipProtocol = q.value(22).toString();
    r.vpnDetected = q.value(23).toInt() != 0;
    return r;
}

} // namespace

HistoryStore::HistoryStore(const QString &dbPathOverride)
    : m_dbPath(dbPathOverride.isEmpty() ? resolveDefaultDbPath() : dbPathOverride)
    , m_connectionName(QStringLiteral("zst_hist_") + QUuid::createUuid().toString(QUuid::Id128))
{
}

HistoryStore::~HistoryStore()
{
    close();
}

QString HistoryStore::resolveDefaultDbPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/zethropol_speedtest.db");
}

bool HistoryStore::open()
{
    if (m_open) {
        return true;
    }
    const QFileInfo fi(m_dbPath);
    if (!fi.dir().exists() && !QDir().mkpath(fi.dir().absolutePath())) {
        m_lastError = QStringLiteral("Veritabanı dizini oluşturulamadı: ") + fi.dir().absolutePath();
        return false;
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbPath);
    if (!db.open()) {
        m_lastError = QStringLiteral("SQLite veritabanı açılamadı: ") + db.lastError().text();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }

    QSqlQuery pragma(db);
    pragma.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    pragma.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));
    pragma.exec(QStringLiteral("PRAGMA busy_timeout=5000;"));

    QSqlQuery ddl(db);
    const bool ok = ddl.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS test_runs ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  timestamp_utc TEXT NOT NULL,"
        "  status TEXT NOT NULL,"
        "  error_message TEXT DEFAULT '',"
        "  download_mbps REAL DEFAULT 0,"
        "  download_min_mbps REAL DEFAULT 0,"
        "  download_max_mbps REAL DEFAULT 0,"
        "  upload_mbps REAL DEFAULT 0,"
        "  upload_min_mbps REAL DEFAULT 0,"
        "  upload_max_mbps REAL DEFAULT 0,"
        "  ping_ms REAL DEFAULT 0,"
        "  jitter_ms REAL DEFAULT 0,"
        "  loaded_ping_dl_ms REAL DEFAULT 0,"
        "  loaded_ping_ul_ms REAL DEFAULT 0,"
        "  bytes_downloaded INTEGER DEFAULT 0,"
        "  bytes_uploaded INTEGER DEFAULT 0,"
        "  server_id TEXT DEFAULT '',"
        "  server_name TEXT DEFAULT '',"
        "  server_location TEXT DEFAULT '',"
        "  server_provider TEXT DEFAULT '',"
        "  interface_name TEXT DEFAULT '',"
        "  connection_type TEXT DEFAULT '',"
        "  ip_protocol TEXT DEFAULT '',"
        "  vpn_detected INTEGER DEFAULT 0"
        ");"
    ));
    if (!ok) {
        m_lastError = QStringLiteral("Veritabanı şeması oluşturulamadı: ") + ddl.lastError().text();
        db.close();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }
    ddl.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS idx_test_runs_ts ON test_runs(timestamp_utc DESC);"));

    m_open = true;
    m_lastError.clear();
    return true;
}

void HistoryStore::close()
{
    if (!m_open) {
        return;
    }
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        if (db.isValid()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    m_open = false;
}

qint64 HistoryStore::insertRecord(const HistoryRecord &rec)
{
    if (!m_open && !open()) {
        return -1;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    if (!db.transaction()) {
        m_lastError = db.lastError().text();
        return -1;
    }

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO test_runs ("
        "  timestamp_utc, status, error_message,"
        "  download_mbps, download_min_mbps, download_max_mbps,"
        "  upload_mbps, upload_min_mbps, upload_max_mbps,"
        "  ping_ms, jitter_ms, loaded_ping_dl_ms, loaded_ping_ul_ms,"
        "  bytes_downloaded, bytes_uploaded,"
        "  server_id, server_name, server_location, server_provider,"
        "  interface_name, connection_type, ip_protocol, vpn_detected"
        ") VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?);"
    ));

    const QDateTime ts = rec.timestampUtc.isValid() ? rec.timestampUtc.toUTC() : QDateTime::currentDateTimeUtc();
    q.addBindValue(ts.toString(Qt::ISODateWithMs));
    q.addBindValue(rec.status.isEmpty() ? QStringLiteral("error") : rec.status);
    q.addBindValue(rec.errorMessage);
    q.addBindValue(rec.downloadMbps);
    q.addBindValue(rec.downloadMinMbps);
    q.addBindValue(rec.downloadMaxMbps);
    q.addBindValue(rec.uploadMbps);
    q.addBindValue(rec.uploadMinMbps);
    q.addBindValue(rec.uploadMaxMbps);
    q.addBindValue(rec.pingMs);
    q.addBindValue(rec.jitterMs);
    q.addBindValue(rec.loadedPingDlMs);
    q.addBindValue(rec.loadedPingUlMs);
    q.addBindValue(rec.bytesDownloaded);
    q.addBindValue(rec.bytesUploaded);
    q.addBindValue(rec.serverId);
    q.addBindValue(rec.serverName);
    q.addBindValue(rec.serverLocation);
    q.addBindValue(rec.serverProvider);
    q.addBindValue(rec.interfaceName);
    q.addBindValue(rec.connectionType);
    q.addBindValue(rec.ipProtocol);
    q.addBindValue(rec.vpnDetected ? 1 : 0);

    if (!q.exec()) {
        m_lastError = q.lastError().text();
        db.rollback();
        return -1;
    }
    const qint64 insertedId = q.lastInsertId().toLongLong();
    if (!db.commit()) {
        m_lastError = db.lastError().text();
        db.rollback();
        return -1;
    }
    return insertedId;
}

QString HistoryStore::buildWhereClause(const HistoryFilter &filter, QVariantList &bindValues) const
{
    QStringList clauses;
    if (filter.fromUtc.isValid()) {
        clauses.append(QStringLiteral("timestamp_utc >= ?"));
        bindValues.append(filter.fromUtc.toUTC().toString(Qt::ISODateWithMs));
    }
    if (filter.toUtc.isValid()) {
        clauses.append(QStringLiteral("timestamp_utc <= ?"));
        bindValues.append(filter.toUtc.toUTC().toString(Qt::ISODateWithMs));
    }
    if (!filter.serverQuery.trimmed().isEmpty()) {
        const QString like = QLatin1Char('%') + filter.serverQuery.trimmed() + QLatin1Char('%');
        clauses.append(QStringLiteral("(server_name LIKE ? OR server_location LIKE ? OR server_provider LIKE ?)"));
        bindValues.append(like);
        bindValues.append(like);
        bindValues.append(like);
    }
    if (filter.onlyCompleted) {
        clauses.append(QStringLiteral("status = 'completed'"));
    }
    return clauses.isEmpty() ? QString() : (QStringLiteral(" WHERE ") + clauses.join(QStringLiteral(" AND ")));
}

QVector<HistoryRecord> HistoryStore::queryRecords(const HistoryFilter &filter) const
{
    QVector<HistoryRecord> out;
    if (!m_open) {
        return out;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QVariantList binds;
    QString sql = QStringLiteral(
        "SELECT id, timestamp_utc, status, error_message,"
        " download_mbps, download_min_mbps, download_max_mbps,"
        " upload_mbps, upload_min_mbps, upload_max_mbps,"
        " ping_ms, jitter_ms, loaded_ping_dl_ms, loaded_ping_ul_ms,"
        " bytes_downloaded, bytes_uploaded,"
        " server_id, server_name, server_location, server_provider,"
        " interface_name, connection_type, ip_protocol, vpn_detected"
        " FROM test_runs"
    ) + buildWhereClause(filter, binds) + QStringLiteral(" ORDER BY timestamp_utc DESC, id DESC");

    if (filter.limit > 0) {
        sql += QStringLiteral(" LIMIT ? OFFSET ?");
        binds.append(filter.limit);
        binds.append(std::max(0, filter.offset));
    }

    QSqlQuery q(db);
    q.prepare(sql);
    for (const QVariant &v : binds) {
        q.addBindValue(v);
    }
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return out;
    }
    while (q.next()) {
        out.append(recordFromQuery(q));
    }
    return out;
}

HistorySummaryStats HistoryStore::computeSummary(const HistoryFilter &filter) const
{
    HistorySummaryStats s;
    HistoryFilter allFilter = filter;
    allFilter.limit = 0;
    allFilter.offset = 0;
    const QVector<HistoryRecord> rows = queryRecords(allFilter);
    s.totalRecords = rows.size();
    if (rows.isEmpty()) {
        return s;
    }

    QVector<double> dls, uls, pings, jitters;
    for (const HistoryRecord &r : rows) {
        if (!s.lastTestUtc.isValid() || r.timestampUtc > s.lastTestUtc) {
            s.lastTestUtc = r.timestampUtc;
        }
        if (r.status == QLatin1String("completed")) {
            ++s.completedCount;
            dls.append(r.downloadMbps);
            uls.append(r.uploadMbps);
            pings.append(r.pingMs);
            jitters.append(r.jitterMs);
        } else if (r.status == QLatin1String("cancelled")) {
            ++s.cancelledCount;
        } else {
            ++s.errorCount;
        }
    }

    auto meanOf = [](const QVector<double> &v) {
        if (v.isEmpty()) return 0.0;
        double sum = 0.0;
        for (double x : v) sum += x;
        return sum / static_cast<double>(v.size());
    };

    if (!dls.isEmpty()) {
        s.avgDownloadMbps = meanOf(dls);
        s.medianDownloadMbps = medianOf(dls);
        s.maxDownloadMbps = *std::max_element(dls.begin(), dls.end());
        s.minDownloadMbps = *std::min_element(dls.begin(), dls.end());

        s.avgUploadMbps = meanOf(uls);
        s.medianUploadMbps = medianOf(uls);
        s.maxUploadMbps = *std::max_element(uls.begin(), uls.end());
        s.minUploadMbps = *std::min_element(uls.begin(), uls.end());

        s.avgPingMs = meanOf(pings);
        s.medianPingMs = medianOf(pings);
        s.avgJitterMs = meanOf(jitters);
    }
    return s;
}

bool HistoryStore::deleteRecord(qint64 id)
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM test_runs WHERE id = ?;"));
    q.addBindValue(id);
    if (!q.exec()) {
        m_lastError = q.lastError().text();
        return false;
    }
    return q.numRowsAffected() > 0;
}

bool HistoryStore::clearAll()
{
    if (!m_open) return false;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    if (!db.transaction()) return false;
    QSqlQuery q(db);
    if (!q.exec(QStringLiteral("DELETE FROM test_runs;"))) {
        m_lastError = q.lastError().text();
        db.rollback();
        return false;
    }
    return db.commit();
}

QString HistoryStore::escapeCsvField(const QString &field)
{
    QString safe = field;
    // Neutralize CSV formula injection (=, +, -, @, tab, CR)
    if (!safe.isEmpty()) {
        const QChar c0 = safe.at(0);
        if (c0 == QLatin1Char('=') || c0 == QLatin1Char('+')
            || c0 == QLatin1Char('-') || c0 == QLatin1Char('@')
            || c0 == QLatin1Char('\t') || c0 == QLatin1Char('\r')) {
            safe.prepend(QLatin1Char('\''));
        }
    }
    if (safe.contains(QLatin1Char(',')) || safe.contains(QLatin1Char('"'))
        || safe.contains(QLatin1Char('\n')) || safe.contains(QLatin1Char('\r'))) {
        safe.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QLatin1Char('"') + safe + QLatin1Char('"');
    }
    return safe;
}

bool HistoryStore::exportCsv(const QString &filePath, const HistoryFilter &filter) const
{
    if (!m_open) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_lastError = file.errorString();
        return false;
    }
    QTextStream ts(&file);
    ts.setEncoding(QStringConverter::Utf8);
    ts << "id,timestamp_utc,status,download_mbps,upload_mbps,ping_ms,jitter_ms,"
          "loaded_ping_dl_ms,loaded_ping_ul_ms,server_name,server_location,server_provider,"
          "interface_name,connection_type,ip_protocol,vpn_detected,error_message\n";

    // Stream in 250-row batches to keep memory flat on large histories
    HistoryFilter batch = filter;
    batch.limit = 250;
    batch.offset = 0;
    while (true) {
        const QVector<HistoryRecord> rows = queryRecords(batch);
        if (rows.isEmpty()) break;
        for (const HistoryRecord &r : rows) {
            ts << r.id << ','
               << escapeCsvField(r.timestampUtc.toUTC().toString(Qt::ISODateWithMs)) << ','
               << escapeCsvField(r.status) << ','
               << QString::number(r.downloadMbps, 'f', 2) << ','
               << QString::number(r.uploadMbps, 'f', 2) << ','
               << QString::number(r.pingMs, 'f', 2) << ','
               << QString::number(r.jitterMs, 'f', 2) << ','
               << QString::number(r.loadedPingDlMs, 'f', 2) << ','
               << QString::number(r.loadedPingUlMs, 'f', 2) << ','
               << escapeCsvField(r.serverName) << ','
               << escapeCsvField(r.serverLocation) << ','
               << escapeCsvField(r.serverProvider) << ','
               << escapeCsvField(r.interfaceName) << ','
               << escapeCsvField(r.connectionType) << ','
               << escapeCsvField(r.ipProtocol) << ','
               << (r.vpnDetected ? "true" : "false") << ','
               << escapeCsvField(r.errorMessage) << '\n';
        }
        batch.offset += rows.size();
        if (rows.size() < batch.limit) break;
    }
    ts.flush();
    return file.commit();
}

bool HistoryStore::exportJson(const QString &filePath, const HistoryFilter &filter) const
{
    if (!m_open) return false;
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_lastError = file.errorString();
        return false;
    }
    file.write("{\n  \"schemaVersion\": 1,\n  \"records\": [\n");

    HistoryFilter batch = filter;
    batch.limit = 250;
    batch.offset = 0;
    bool first = true;
    while (true) {
        const QVector<HistoryRecord> rows = queryRecords(batch);
        if (rows.isEmpty()) break;
        for (const HistoryRecord &r : rows) {
            if (!first) {
                file.write(",\n");
            }
            first = false;
            const QJsonObject obj = QJsonObject::fromVariantMap(recordToVariantMap(r));
            file.write("    ");
            file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
        }
        batch.offset += rows.size();
        if (rows.size() < batch.limit) break;
    }
    file.write("\n  ]\n}\n");
    return file.commit();
}

QVariantMap HistoryStore::recordToVariantMap(const HistoryRecord &r)
{
    QVariantMap m;
    m.insert(QStringLiteral("id"), r.id);
    m.insert(QStringLiteral("timestampUtc"), r.timestampUtc.toUTC().toString(Qt::ISODateWithMs));
    m.insert(QStringLiteral("timestampLocal"), r.timestampUtc.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")));
    m.insert(QStringLiteral("status"), r.status);
    m.insert(QStringLiteral("errorMessage"), r.errorMessage);
    m.insert(QStringLiteral("downloadMbps"), r.downloadMbps);
    m.insert(QStringLiteral("uploadMbps"), r.uploadMbps);
    m.insert(QStringLiteral("pingMs"), r.pingMs);
    m.insert(QStringLiteral("jitterMs"), r.jitterMs);
    m.insert(QStringLiteral("loadedPingDlMs"), r.loadedPingDlMs);
    m.insert(QStringLiteral("loadedPingUlMs"), r.loadedPingUlMs);
    m.insert(QStringLiteral("serverId"), r.serverId);
    m.insert(QStringLiteral("serverName"), r.serverName);
    m.insert(QStringLiteral("serverLocation"), r.serverLocation);
    m.insert(QStringLiteral("serverProvider"), r.serverProvider);
    m.insert(QStringLiteral("interfaceName"), r.interfaceName);
    m.insert(QStringLiteral("connectionType"), r.connectionType);
    m.insert(QStringLiteral("ipProtocol"), r.ipProtocol);
    m.insert(QStringLiteral("vpnDetected"), r.vpnDetected);
    return m;
}

QVariantMap HistoryStore::summaryToVariantMap(const HistorySummaryStats &s)
{
    QVariantMap m;
    m.insert(QStringLiteral("totalRecords"), s.totalRecords);
    m.insert(QStringLiteral("completedCount"), s.completedCount);
    m.insert(QStringLiteral("cancelledCount"), s.cancelledCount);
    m.insert(QStringLiteral("errorCount"), s.errorCount);
    m.insert(QStringLiteral("avgDownloadMbps"), s.avgDownloadMbps);
    m.insert(QStringLiteral("medianDownloadMbps"), s.medianDownloadMbps);
    m.insert(QStringLiteral("maxDownloadMbps"), s.maxDownloadMbps);
    m.insert(QStringLiteral("minDownloadMbps"), s.minDownloadMbps);
    m.insert(QStringLiteral("avgUploadMbps"), s.avgUploadMbps);
    m.insert(QStringLiteral("medianUploadMbps"), s.medianUploadMbps);
    m.insert(QStringLiteral("maxUploadMbps"), s.maxUploadMbps);
    m.insert(QStringLiteral("minUploadMbps"), s.minUploadMbps);
    m.insert(QStringLiteral("avgPingMs"), s.avgPingMs);
    m.insert(QStringLiteral("medianPingMs"), s.medianPingMs);
    m.insert(QStringLiteral("avgJitterMs"), s.avgJitterMs);
    m.insert(QStringLiteral("lastTestLocal"),
             s.lastTestUtc.isValid() ? s.lastTestUtc.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")) : QStringLiteral("—"));
    return m;
}

} // namespace zethropol::speedtest

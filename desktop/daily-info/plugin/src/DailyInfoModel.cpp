#include "DailyInfoModel.h"

#include <QDate>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimeZone>

static void initDailyInfoDataResource()
{
    Q_INIT_RESOURCE(daily_info_data);
}

namespace zethropol::dailyinfo {

namespace {

bool isValidCategoryId(const QString &cat)
{
    return cat == QLatin1String("etymology")
        || cat == QLatin1String("history")
        || cat == QLatin1String("astronomy");
}

QString categoryLabelFor(const QString &categoryId, bool exactDateMatch)
{
    if (categoryId == QLatin1String("etymology")) return QStringLiteral("Kelime Kökeni");
    if (categoryId == QLatin1String("astronomy")) return QStringLiteral("Astronomi");
    if (categoryId == QLatin1String("history")) {
        return exactDateMatch ? QStringLiteral("Tarihte Bugün") : QStringLiteral("Tarihten Not");
    }
    return categoryId;
}

} // namespace

DailyInfoController::DailyInfoController(QObject *parent)
    : QObject(parent)
{
    initDailyInfoDataResource();
    loadCatalogs();
    loadState();
    pruneShownIds();

    // Check every 30 seconds so 19:00 Europe/Istanbul transitions and sleep/wake resumes are caught reliably
    m_scheduleTimer.setInterval(30 * 1000);
    connect(&m_scheduleTimer, &QTimer::timeout, this, &DailyInfoController::checkSchedule);
    m_scheduleTimer.start();

    checkSchedule();
}

QDateTime DailyInfoController::effectiveUtc() const
{
    return (m_useClockOverride && m_clockOverrideUtc.isValid())
        ? m_clockOverrideUtc.toUTC()
        : QDateTime::currentDateTimeUtc();
}

bool DailyInfoController::previewMode() const
{
    return qEnvironmentVariable("ZETHROPOL_DAILY_INFO_PREVIEW") == QLatin1String("1");
}

QString DailyInfoController::computeCycleKey(const QDateTime &utcDateTime)
{
    if (!utcDateTime.isValid()) {
        return QString();
    }
    QTimeZone istTz("Europe/Istanbul");
    if (!istTz.isValid()) {
        istTz = QTimeZone::fromSecondsAheadOfUtc(3 * 3600);
    }
    const QDateTime istDt = utcDateTime.toUTC().toTimeZone(istTz);
    const QDate cycleDate = (istDt.time().hour() < 19) ? istDt.date().addDays(-1) : istDt.date();
    return cycleDate.toString(QStringLiteral("yyyy-MM-dd"));
}

QVector<DailyInfoRecord> DailyInfoController::parseCatalogJson(const QByteArray &rawJson, QString *errorOut)
{
    QVector<DailyInfoRecord> out;
    if (rawJson.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Boş katalog JSON verisi");
        return out;
    }

    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isArray()) {
        if (errorOut) *errorOut = QStringLiteral("Geçersiz katalog JSON biçimi");
        return out;
    }

    QSet<QString> seenIds;
    const QJsonArray arr = doc.array();
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) continue;
        const QJsonObject o = v.toObject();
        DailyInfoRecord r;
        r.id = o.value(QStringLiteral("id")).toString().trimmed();
        r.categoryId = o.value(QStringLiteral("categoryId")).toString().trimmed();
        r.title = o.value(QStringLiteral("title")).toString().trimmed();
        r.body = o.value(QStringLiteral("body")).toString().trimmed();
        r.sourceName = o.value(QStringLiteral("sourceName")).toString().trimmed();
        r.sourceUrl = o.value(QStringLiteral("sourceUrl")).toString().trimmed();
        r.month = o.value(QStringLiteral("month")).toInt(0);
        r.day = o.value(QStringLiteral("day")).toInt(0);
        r.year = o.value(QStringLiteral("year")).toInt(0);

        if (r.id.isEmpty() || !isValidCategoryId(r.categoryId)
            || r.title.isEmpty() || r.body.isEmpty() || r.sourceName.isEmpty()
            || !r.sourceUrl.startsWith(QLatin1String("https://"))
            || seenIds.contains(r.id)) {
            continue;
        }
        seenIds.insert(r.id);
        out.append(r);
    }
    return out;
}

QString DailyInfoController::externalCatalogDir() const
{
    if (!m_catalogDirOverride.isEmpty()) {
        return m_catalogDirOverride;
    }
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("catalogs"));
}

bool DailyInfoController::loadCatalogs()
{
    QVector<DailyInfoRecord> merged;
    QHash<QString, int> idToIndex;

    auto ingestFile = [&](const QString &path) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return;
        const QVector<DailyInfoRecord> recs = parseCatalogJson(f.read(512 * 1024));
        for (const DailyInfoRecord &r : recs) {
            if (idToIndex.contains(r.id)) {
                merged[idToIndex.value(r.id)] = r; // Update existing ID in place
            } else {
                idToIndex.insert(r.id, merged.size());
                merged.append(r);
            }
        }
    };

    const QStringList files = {
        QStringLiteral("etymology.json"),
        QStringLiteral("history.json"),
        QStringLiteral("astronomy.json")
    };

    if (!m_replaceBuiltInCatalog) {
        for (const QString &fn : files) {
            ingestFile(QStringLiteral(":/zethropol/daily-info/data/") + fn);
        }
    }

    // External refreshable catalog directory (allows updating/adding content without recompiling)
    const QDir extDir(externalCatalogDir());
    if (extDir.exists()) {
        for (const QString &fn : files) {
            ingestFile(extDir.filePath(fn));
        }
    }

    m_catalog = merged;
    return !m_catalog.isEmpty();
}

void DailyInfoController::pruneShownIds()
{
    if (m_shownIds.isEmpty() || m_catalog.isEmpty()) {
        return;
    }
    QSet<QString> validIds;
    validIds.reserve(m_catalog.size());
    for (const DailyInfoRecord &r : m_catalog) {
        validIds.insert(r.id);
    }
    QStringList pruned;
    pruned.reserve(m_shownIds.size());
    for (const QString &id : m_shownIds) {
        if (validIds.contains(id) && !pruned.contains(id)) {
            pruned.append(id);
        }
    }
    if (pruned.size() != m_shownIds.size()) {
        m_shownIds = pruned;
        saveState();
    }
}

QVariantMap DailyInfoController::recordToMap(const DailyInfoRecord &rec,
                                             const QString &cycleKey,
                                             bool exactDateMatch)
{
    QVariantMap out;
    out.insert(QStringLiteral("id"), rec.id);
    out.insert(QStringLiteral("cycleKey"), cycleKey);
    out.insert(QStringLiteral("categoryId"), rec.categoryId);
    out.insert(QStringLiteral("categoryLabel"), categoryLabelFor(rec.categoryId, exactDateMatch));
    out.insert(QStringLiteral("title"), rec.title);
    out.insert(QStringLiteral("body"), rec.body);
    out.insert(QStringLiteral("source"), rec.sourceName);
    out.insert(QStringLiteral("sourceUrl"), rec.sourceUrl);
    out.insert(QStringLiteral("exactDateMatch"), exactDateMatch);
    return out;
}

QVariantMap DailyInfoController::selectItemForCycle(const QString &cycleKey)
{
    initDailyInfoDataResource();
    DailyInfoController tmp;
    return tmp.selectItemForCurrentCycle(cycleKey);
}

QVariantMap DailyInfoController::selectItemForCurrentCycle(const QString &cycleKey)
{
    if (m_catalog.isEmpty()) {
        return QVariantMap();
    }

    const QDate d = QDate::fromString(cycleKey, Qt::ISODate);
    const qint64 dayIndex = d.isValid() ? d.toJulianDay() : 0;

    // If we already locked an item for this active cycle and it still exists in catalog, keep it stable
    if (m_activeCycleKey == cycleKey && !m_activeItemId.isEmpty()) {
        for (const DailyInfoRecord &r : m_catalog) {
            if (r.id == m_activeItemId) {
                const bool exact = (r.categoryId == QLatin1String("history") && d.isValid()
                                    && r.month == d.month() && r.day == d.day());
                return recordToMap(r, cycleKey, exact);
            }
        }
    }

    const QSet<QString> shownSet(m_shownIds.begin(), m_shownIds.end());
    const QStringList catOrder = {
        QStringLiteral("etymology"),
        QStringLiteral("history"),
        QStringLiteral("astronomy")
    };
    const int primarySlot = static_cast<int>(((dayIndex % 3) + 3) % 3);

    auto pickFromCategory = [&](const QString &catId, bool allowShown) -> QVariantMap {
        // For history: prioritize exact (month, day) match first ("Tarihte Bugün")
        if (catId == QLatin1String("history") && d.isValid()) {
            for (const DailyInfoRecord &r : m_catalog) {
                if (r.categoryId == catId && r.month == d.month() && r.day == d.day()
                    && (allowShown || !shownSet.contains(r.id))) {
                    return recordToMap(r, cycleKey, true);
                }
            }
        }
        // Otherwise pick first unshown item in that category (honest "Tarihten Not" for undated/non-matching history)
        for (const DailyInfoRecord &r : m_catalog) {
            if (r.categoryId == catId && (allowShown || !shownSet.contains(r.id))) {
                const bool exact = (catId == QLatin1String("history") && d.isValid()
                                    && r.month == d.month() && r.day == d.day());
                return recordToMap(r, cycleKey, exact);
            }
        }
        return QVariantMap();
    };

    // 1. Try primary rotated category, then other categories for unshown items
    QVariantMap chosen;
    for (int offset = 0; offset < 3 && chosen.isEmpty(); ++offset) {
        chosen = pickFromCategory(catOrder[(primarySlot + offset) % 3], false);
    }

    // 2. If all items in the entire catalog have been shown, reset anti-repeat list cleanly and pick primary
    if (chosen.isEmpty()) {
        m_shownIds.clear();
        chosen = pickFromCategory(catOrder[primarySlot], true);
        if (chosen.isEmpty()) {
            chosen = recordToMap(m_catalog.first(), cycleKey, false);
        }
    }

    m_activeCycleKey = cycleKey;
    m_activeItemId = chosen.value(QStringLiteral("id")).toString();
    if (!m_activeItemId.isEmpty() && !m_shownIds.contains(m_activeItemId)) {
        m_shownIds.append(m_activeItemId);
    }
    saveState();
    return chosen;
}

void DailyInfoController::checkSchedule()
{
    if (m_stateError) {
        // Safe error state: never auto-select or overwrite corrupt/oversized state files
        m_isRead = true;
        return;
    }
    const QString key = computeCycleKey(effectiveUtc());
    const bool readNow = (!key.isEmpty() && key == m_lastReadCycleKey);

    if (key != m_currentCycleKey || readNow != m_isRead || m_currentItem.isEmpty()) {
        m_currentCycleKey = key;
        m_isRead = readNow;
        m_currentItem = selectItemForCurrentCycle(m_currentCycleKey);
        emit stateChanged();
    }
}

bool DailyInfoController::reloadCatalog()
{
    const bool ok = loadCatalogs();
    pruneShownIds();
    m_currentItem.clear();
    checkSchedule();
    return ok;
}

void DailyInfoController::markAsRead()
{
    if (m_currentCycleKey.isEmpty()) {
        checkSchedule();
    }
    if (m_isRead && m_lastReadCycleKey == m_currentCycleKey) {
        return;
    }
    m_lastReadCycleKey = m_currentCycleKey;
    m_isRead = true;
    saveState();
    emit stateChanged();
}

void DailyInfoController::setStorageDirectoryOverride(const QString &dirPath)
{
    m_storageDirOverride = dirPath;
    m_lastReadCycleKey.clear();
    m_activeCycleKey.clear();
    m_activeItemId.clear();
    m_shownIds.clear();
    m_currentCycleKey.clear();
    m_currentItem.clear();
    m_isRead = false;
    m_stateError = false;
    loadState();
    pruneShownIds();
    checkSchedule();
}

void DailyInfoController::setCatalogDirectoryOverride(const QString &dirPath, bool replaceBuiltIn)
{
    m_catalogDirOverride = dirPath;
    m_replaceBuiltInCatalog = replaceBuiltIn;
    reloadCatalog();
}

void DailyInfoController::setClockOverrideForTest(const QDateTime &utcDateTime)
{
    m_useClockOverride = true;
    m_clockOverrideUtc = utcDateTime.toUTC();
    checkSchedule();
}

void DailyInfoController::clearClockOverrideForTest()
{
    m_useClockOverride = false;
    checkSchedule();
}

QString DailyInfoController::storageFilePath() const
{
    const QString base = m_storageDirOverride.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
        : m_storageDirOverride;
    return QDir(base).filePath(QStringLiteral("zethropol_daily_info_state.json"));
}

QString DailyInfoController::backupFilePath() const
{
    return storageFilePath() + QStringLiteral(".bak");
}

namespace {

constexpr qint64 kMaxStateBytes = 256 * 1024; // 256 KiB cap

enum class StateReadStatus { Missing, Ok, TooLarge, Unreadable, Corrupt };

StateReadStatus tryReadStateJson(const QString &path, QJsonObject &outObj, QByteArray *rawOut = nullptr)
{
    QFileInfo fi(path);
    if (!fi.exists()) {
        return StateReadStatus::Missing;
    }
    if (fi.size() > kMaxStateBytes) {
        return StateReadStatus::TooLarge;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return StateReadStatus::Unreadable;
    }
    const QByteArray raw = f.read(kMaxStateBytes + 1);
    if (raw.size() > kMaxStateBytes) {
        return StateReadStatus::TooLarge;
    }
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        return StateReadStatus::Corrupt;
    }
    outObj = doc.object();
    if (rawOut) *rawOut = raw;
    return StateReadStatus::Ok;
}

} // namespace

bool DailyInfoController::loadState()
{
    m_stateError = false;
    if (previewMode()) {
        return false; // Preview mode never loads persisted read state
    }

    auto applyObject = [&](const QJsonObject &root) {
        m_lastReadCycleKey = root.value(QStringLiteral("lastReadCycleKey")).toString();
        m_activeCycleKey = root.value(QStringLiteral("activeCycleKey")).toString();
        m_activeItemId = root.value(QStringLiteral("activeItemId")).toString();
        m_shownIds.clear();
        for (const QJsonValue &v : root.value(QStringLiteral("shownIds")).toArray()) {
            const QString id = v.toString().trimmed();
            if (!id.isEmpty()) {
                m_shownIds.append(id);
            }
        }
    };

    QJsonObject root;
    const StateReadStatus primaryStatus = tryReadStateJson(storageFilePath(), root);
    if (primaryStatus == StateReadStatus::Missing) {
        return false; // Genuine first-run
    }
    if (primaryStatus == StateReadStatus::Ok) {
        applyObject(root);
        return true;
    }

    // Primary exists but is unreadable, oversized, or corrupt -> attempt recovery from .bak
    qWarning() << "[ZethropolDailyInfo] Primary state file invalid/oversized; attempting backup recovery:"
               << storageFilePath();

    QJsonObject bakRoot;
    const StateReadStatus bakStatus = tryReadStateJson(backupFilePath(), bakRoot);
    if (bakStatus == StateReadStatus::Ok) {
        applyObject(bakRoot);
        // Atomically restore primary from verified backup
        QSaveFile f(storageFilePath());
        if (f.open(QIODevice::WriteOnly)) {
            f.write(QJsonDocument(bakRoot).toJson(QJsonDocument::Compact));
            f.commit();
        }
        qWarning() << "[ZethropolDailyInfo] Recovered state successfully from backup.";
        return true;
    }

    // Both primary and backup failed -> enter safe error state, NEVER overwrite or delete files
    m_stateError = true;
    m_isRead = true;
    qWarning() << "[ZethropolDailyInfo] State recovery failed; preserving existing files without overwrite.";
    return false;
}

bool DailyInfoController::saveState() const
{
    if (previewMode() || m_stateError) {
        return false; // Preview mode or safe error state never mutates state files
    }
    const QString path = storageFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());

    // Atomically back up previous valid primary state before overwriting
    QJsonObject prevObj;
    QByteArray prevRaw;
    if (tryReadStateJson(path, prevObj, &prevRaw) == StateReadStatus::Ok) {
        QSaveFile bak(backupFilePath());
        if (bak.open(QIODevice::WriteOnly)) {
            bak.write(prevRaw);
            bak.commit();
        }
    }

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    QJsonObject root;
    root.insert(QStringLiteral("lastReadCycleKey"), m_lastReadCycleKey);
    if (!m_activeCycleKey.isEmpty()) root.insert(QStringLiteral("activeCycleKey"), m_activeCycleKey);
    if (!m_activeItemId.isEmpty())   root.insert(QStringLiteral("activeItemId"), m_activeItemId);
    QJsonArray shownArr;
    for (const QString &id : m_shownIds) {
        shownArr.append(id);
    }
    root.insert(QStringLiteral("shownIds"), shownArr);
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    return f.commit();
}

} // namespace zethropol::dailyinfo

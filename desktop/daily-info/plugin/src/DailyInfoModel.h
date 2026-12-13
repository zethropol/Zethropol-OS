#pragma once

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace zethropol::dailyinfo {

struct DailyInfoRecord
{
    QString id;
    QString categoryId; // "etymology", "history", "astronomy"
    QString title;
    QString body;
    QString sourceName;
    QString sourceUrl;
    int month = 0; // 1..12 for history date match, 0 if undated
    int day = 0;   // 1..31
    int year = 0;
};

/// Standalone daily knowledge controller for `org.zethropol.plasma.dailyinfo`.
/// Daily cycle boundary is 19:00 Europe/Istanbul.
/// Loads compact offline JSON catalogs (embedded QRC + optional external refresh directory),
/// prevents repeats via ID-only pruned history, and persists state atomically.
class DailyInfoController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString cycleKey READ cycleKey NOTIFY stateChanged)
    Q_PROPERTY(bool cardVisible READ cardVisible NOTIFY stateChanged)
    Q_PROPERTY(bool isRead READ isRead NOTIFY stateChanged)
    Q_PROPERTY(bool previewMode READ previewMode CONSTANT)

    Q_PROPERTY(QString itemId READ itemId NOTIFY stateChanged)
    Q_PROPERTY(QString categoryId READ categoryId NOTIFY stateChanged)
    Q_PROPERTY(QString categoryLabel READ categoryLabel NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY stateChanged)
    Q_PROPERTY(QString body READ body NOTIFY stateChanged)
    Q_PROPERTY(QString source READ source NOTIFY stateChanged)
    Q_PROPERTY(QString sourceUrl READ sourceUrl NOTIFY stateChanged)
    Q_PROPERTY(int catalogCount READ catalogCount NOTIFY stateChanged)
    Q_PROPERTY(int shownCount READ shownCount NOTIFY stateChanged)
    Q_PROPERTY(bool stateError READ stateError NOTIFY stateChanged)

public:
    explicit DailyInfoController(QObject *parent = nullptr);

    QString cycleKey() const { return m_currentCycleKey; }
    bool cardVisible() const { return !m_isRead; }
    bool isRead() const { return m_isRead; }
    bool previewMode() const;

    QString itemId() const { return m_currentItem.value(QStringLiteral("id")).toString(); }
    QString categoryId() const { return m_currentItem.value(QStringLiteral("categoryId")).toString(); }
    QString categoryLabel() const { return m_currentItem.value(QStringLiteral("categoryLabel")).toString(); }
    QString title() const { return m_currentItem.value(QStringLiteral("title")).toString(); }
    QString body() const { return m_currentItem.value(QStringLiteral("body")).toString(); }
    QString source() const { return m_currentItem.value(QStringLiteral("source")).toString(); }
    QString sourceUrl() const { return m_currentItem.value(QStringLiteral("sourceUrl")).toString(); }
    int catalogCount() const { return m_catalog.size(); }
    int shownCount() const { return m_shownIds.size(); }
    bool stateError() const { return m_stateError; }

    Q_INVOKABLE void markAsRead();
    Q_INVOKABLE void checkSchedule();
    Q_INVOKABLE bool reloadCatalog();

    /// Computes the YYYY-MM-DD daily cycle key for a UTC timestamp using 19:00 Europe/Istanbul boundary.
    static QString computeCycleKey(const QDateTime &utcDateTime);

    /// Parses and validates a JSON catalog array into DailyInfoRecord entries.
    static QVector<DailyInfoRecord> parseCatalogJson(const QByteArray &rawJson, QString *errorOut = nullptr);

    /// Backward-compatible static helper using built-in embedded catalogs.
    static QVariantMap selectItemForCycle(const QString &cycleKey);

    /// Test seams (never exposed to QML).
    void setStorageDirectoryOverride(const QString &dirPath);
    void setCatalogDirectoryOverride(const QString &dirPath, bool replaceBuiltIn = false);
    void setClockOverrideForTest(const QDateTime &utcDateTime);
    void clearClockOverrideForTest();
    const QVector<DailyInfoRecord> &catalogRecords() const { return m_catalog; }
    const QStringList &shownIds() const { return m_shownIds; }

signals:
    void stateChanged();

private:
    QDateTime effectiveUtc() const;
    QString storageFilePath() const;
    QString backupFilePath() const;
    QString externalCatalogDir() const;
    bool loadCatalogs();
    void pruneShownIds();
    QVariantMap selectItemForCurrentCycle(const QString &cycleKey);
    static QVariantMap recordToMap(const DailyInfoRecord &rec, const QString &cycleKey, bool exactDateMatch);
    bool loadState();
    bool saveState() const;

    QTimer m_scheduleTimer;
    QString m_storageDirOverride;
    QString m_catalogDirOverride;
    bool m_replaceBuiltInCatalog = false;
    bool m_useClockOverride = false;
    QDateTime m_clockOverrideUtc;

    QVector<DailyInfoRecord> m_catalog;
    QString m_currentCycleKey;
    QString m_lastReadCycleKey;
    QString m_activeCycleKey;
    QString m_activeItemId;
    QStringList m_shownIds; // Compact ID-only anti-repeat list, auto-pruned against active catalog
    bool m_isRead = false;
    bool m_stateError = false; // True when both primary and backup state files are unreadable/corrupt
    QVariantMap m_currentItem;
};

} // namespace zethropol::dailyinfo

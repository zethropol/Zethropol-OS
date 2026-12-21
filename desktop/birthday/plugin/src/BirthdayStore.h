#pragma once

#include <QDate>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace zethropol::birthday {

/// Persistent, standalone birthday store and Turkish monthly calendar engine
/// for `org.zethropol.plasma.birthday`.
class BirthdayStore : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantList records READ records NOTIFY recordsChanged)
    Q_PROPERTY(int recordCount READ recordCount NOTIFY recordsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)

    // Configurable category colors (defaults: Family=Turquoise, Friend=Purple, Other=Green)
    Q_PROPERTY(QString familyColor READ familyColor WRITE setFamilyColor NOTIFY colorsChanged)
    Q_PROPERTY(QString friendColor READ friendColor WRITE setFriendColor NOTIFY colorsChanged)
    Q_PROPERTY(QString otherColor READ otherColor WRITE setOtherColor NOTIFY colorsChanged)
    Q_PROPERTY(QString multiBirthdayColor READ multiBirthdayColor CONSTANT)

public:
    explicit BirthdayStore(QObject *parent = nullptr);

    QVariantList records() const { return m_records; }
    int recordCount() const { return m_records.size(); }
    QString lastError() const { return m_lastError; }

    QString familyColor() const { return m_familyColor; }
    void setFamilyColor(const QString &c);
    QString friendColor() const { return m_friendColor; }
    void setFriendColor(const QString &c);
    QString otherColor() const { return m_otherColor; }
    void setOtherColor(const QString &c);
    // Fixed shared color when >= 2 birthdays fall on the same date (independent of categories)
    QString multiBirthdayColor() const { return QStringLiteral("#FFB300"); }

    Q_INVOKABLE static bool isValidDayMonth(int day, int month);
    Q_INVOKABLE static QString monthNameTr(int month);
    Q_INVOKABLE static QStringList weekdayLabelsTr(bool weekStartsMonday);
    Q_INVOKABLE static QString categoryLabelTr(const QString &categoryId);

    Q_INVOKABLE QString addBirthday(const QString &firstName,
                                    const QString &lastName,
                                    int day,
                                    int month,
                                    const QString &categoryId);
    Q_INVOKABLE bool updateBirthday(const QString &id,
                                    const QString &firstName,
                                    const QString &lastName,
                                    int day,
                                    int month,
                                    const QString &categoryId);
    Q_INVOKABLE bool removeBirthday(const QString &id);

    Q_INVOKABLE QVariantList birthdaysOn(int month, int day) const;
    Q_INVOKABLE QVariantList buildMonthGrid(int year, int month, bool weekStartsMonday) const;
    Q_INVOKABLE QString markerColorForDate(int month, int day) const;
    Q_INVOKABLE QString buildTodayNotificationSummary(int month, int day) const;
    Q_INVOKABLE bool notifyTodayBirthdays() const;

    /// Test seam: override storage directory (never exposed to QML).
    void setStorageDirectoryOverride(const QString &dirPath);
    bool load();
    bool save() const;

signals:
    void recordsChanged();
    void colorsChanged();
    void errorChanged();

private:
    QString storageFilePath() const;
    void setLastError(const QString &err);
    bool isDuplicate(const QString &firstName, const QString &lastName, int day, int month, const QString &excludeId = QString()) const;
    QString colorForCategory(const QString &categoryId) const;

    QString m_storageDirOverride;
    QVariantList m_records;
    QString m_lastError;

    QString m_familyColor = QStringLiteral("#00E5FF"); // Turkuaz / Electric Cyan
    QString m_friendColor = QStringLiteral("#8055D9"); // Mor / Violet
    QString m_otherColor  = QStringLiteral("#2ED573"); // Yeşil
};

} // namespace zethropol::birthday

#include "BirthdayStore.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace zethropol::birthday {

namespace {

bool isValidCategory(const QString &cat)
{
    return cat == QLatin1String("family")
        || cat == QLatin1String("friend")
        || cat == QLatin1String("other");
}

} // namespace

BirthdayStore::BirthdayStore(QObject *parent)
    : QObject(parent)
{
    load();
}

void BirthdayStore::setStorageDirectoryOverride(const QString &dirPath)
{
    m_storageDirOverride = dirPath;
    m_records.clear();
    load();
    emit recordsChanged();
}

QString BirthdayStore::storageFilePath() const
{
    const QString base = m_storageDirOverride.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
        : m_storageDirOverride;
    return QDir(base).filePath(QStringLiteral("zethropol_birthdays.json"));
}

void BirthdayStore::setLastError(const QString &err)
{
    if (m_lastError != err) {
        m_lastError = err;
        emit errorChanged();
    }
}

void BirthdayStore::setFamilyColor(const QString &c)
{
    if (!c.trimmed().isEmpty() && m_familyColor != c.trimmed()) {
        m_familyColor = c.trimmed();
        emit colorsChanged();
    }
}

void BirthdayStore::setFriendColor(const QString &c)
{
    if (!c.trimmed().isEmpty() && m_friendColor != c.trimmed()) {
        m_friendColor = c.trimmed();
        emit colorsChanged();
    }
}

void BirthdayStore::setOtherColor(const QString &c)
{
    if (!c.trimmed().isEmpty() && m_otherColor != c.trimmed()) {
        m_otherColor = c.trimmed();
        emit colorsChanged();
    }
}

bool BirthdayStore::isValidDayMonth(int day, int month)
{
    if (month < 1 || month > 12 || day < 1) {
        return false;
    }
    // Use leap year 2024 so February 29 is explicitly supported
    return QDate::isValid(2024, month, day);
}

QString BirthdayStore::monthNameTr(int month)
{
    static const QStringList kMonths = {
        QStringLiteral("Ocak"), QStringLiteral("Şubat"), QStringLiteral("Mart"),
        QStringLiteral("Nisan"), QStringLiteral("Mayıs"), QStringLiteral("Haziran"),
        QStringLiteral("Temmuz"), QStringLiteral("Ağustos"), QStringLiteral("Eylül"),
        QStringLiteral("Ekim"), QStringLiteral("Kasım"), QStringLiteral("Aralık")
    };
    return (month >= 1 && month <= 12) ? kMonths[month - 1] : QString();
}

QStringList BirthdayStore::weekdayLabelsTr(bool weekStartsMonday)
{
    if (weekStartsMonday) {
        return {QStringLiteral("Pzt"), QStringLiteral("Sal"), QStringLiteral("Çar"),
                QStringLiteral("Per"), QStringLiteral("Cum"), QStringLiteral("Cmt"), QStringLiteral("Paz")};
    }
    return {QStringLiteral("Paz"), QStringLiteral("Pzt"), QStringLiteral("Sal"),
            QStringLiteral("Çar"), QStringLiteral("Per"), QStringLiteral("Cum"), QStringLiteral("Cmt")};
}

QString BirthdayStore::categoryLabelTr(const QString &categoryId)
{
    if (categoryId == QLatin1String("family")) return QStringLiteral("Aile");
    if (categoryId == QLatin1String("friend")) return QStringLiteral("Yakın Arkadaş");
    return QStringLiteral("Diğer");
}

QString BirthdayStore::colorForCategory(const QString &categoryId) const
{
    if (categoryId == QLatin1String("family")) return m_familyColor;
    if (categoryId == QLatin1String("friend")) return m_friendColor;
    return m_otherColor;
}

bool BirthdayStore::isDuplicate(const QString &firstName,
                                const QString &lastName,
                                int day,
                                int month,
                                const QString &excludeId) const
{
    const QString fn = firstName.trimmed().toLower();
    const QString ln = lastName.trimmed().toLower();
    for (const QVariant &v : m_records) {
        const QVariantMap m = v.toMap();
        if (!excludeId.isEmpty() && m.value(QStringLiteral("id")).toString() == excludeId) {
            continue;
        }
        if (m.value(QStringLiteral("day")).toInt() == day
            && m.value(QStringLiteral("month")).toInt() == month
            && m.value(QStringLiteral("firstName")).toString().trimmed().toLower() == fn
            && m.value(QStringLiteral("lastName")).toString().trimmed().toLower() == ln) {
            return true;
        }
    }
    return false;
}

QString BirthdayStore::addBirthday(const QString &firstName,
                                   const QString &lastName,
                                   int day,
                                   int month,
                                   const QString &categoryId)
{
    const QString fn = firstName.trimmed();
    const QString ln = lastName.trimmed();
    if (fn.isEmpty()) {
        setLastError(QStringLiteral("Ad alanı boş olamaz."));
        return QString();
    }
    if (!isValidDayMonth(day, month)) {
        setLastError(QStringLiteral("Geçersiz gün/ay kombinasyonu."));
        return QString();
    }
    const QString cat = isValidCategory(categoryId) ? categoryId : QStringLiteral("other");
    if (isDuplicate(fn, ln, day, month)) {
        setLastError(QStringLiteral("Bu kişi aynı tarih için zaten kayıtlı."));
        return QString();
    }

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QVariantMap rec;
    rec.insert(QStringLiteral("id"), id);
    rec.insert(QStringLiteral("firstName"), fn);
    rec.insert(QStringLiteral("lastName"), ln);
    rec.insert(QStringLiteral("fullName"), ln.isEmpty() ? fn : (fn + QLatin1Char(' ') + ln));
    rec.insert(QStringLiteral("day"), day);
    rec.insert(QStringLiteral("month"), month);
    rec.insert(QStringLiteral("category"), cat);
    rec.insert(QStringLiteral("categoryLabel"), categoryLabelTr(cat));

    m_records.append(rec);
    setLastError(QString());
    save();
    emit recordsChanged();
    return id;
}

bool BirthdayStore::updateBirthday(const QString &id,
                                   const QString &firstName,
                                   const QString &lastName,
                                   int day,
                                   int month,
                                   const QString &categoryId)
{
    const QString fn = firstName.trimmed();
    const QString ln = lastName.trimmed();
    if (fn.isEmpty()) {
        setLastError(QStringLiteral("Ad alanı boş olamaz."));
        return false;
    }
    if (!isValidDayMonth(day, month)) {
        setLastError(QStringLiteral("Geçersiz gün/ay kombinasyonu."));
        return false;
    }
    const QString cat = isValidCategory(categoryId) ? categoryId : QStringLiteral("other");
    if (isDuplicate(fn, ln, day, month, id)) {
        setLastError(QStringLiteral("Bu kişi aynı tarih için zaten kayıtlı."));
        return false;
    }

    for (int i = 0; i < m_records.size(); ++i) {
        QVariantMap m = m_records[i].toMap();
        if (m.value(QStringLiteral("id")).toString() == id) {
            m.insert(QStringLiteral("firstName"), fn);
            m.insert(QStringLiteral("lastName"), ln);
            m.insert(QStringLiteral("fullName"), ln.isEmpty() ? fn : (fn + QLatin1Char(' ') + ln));
            m.insert(QStringLiteral("day"), day);
            m.insert(QStringLiteral("month"), month);
            m.insert(QStringLiteral("category"), cat);
            m.insert(QStringLiteral("categoryLabel"), categoryLabelTr(cat));
            m_records[i] = m;
            setLastError(QString());
            save();
            emit recordsChanged();
            return true;
        }
    }
    setLastError(QStringLiteral("Kayıt bulunamadı."));
    return false;
}

bool BirthdayStore::removeBirthday(const QString &id)
{
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records[i].toMap().value(QStringLiteral("id")).toString() == id) {
            m_records.removeAt(i);
            setLastError(QString());
            save();
            emit recordsChanged();
            return true;
        }
    }
    return false;
}

QVariantList BirthdayStore::birthdaysOn(int month, int day) const
{
    QVariantList result;
    for (const QVariant &v : m_records) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("month")).toInt() == month
            && m.value(QStringLiteral("day")).toInt() == day) {
            result.append(m);
        }
    }
    return result;
}

QString BirthdayStore::markerColorForDate(int month, int day) const
{
    const QVariantList list = birthdaysOn(month, day);
    if (list.isEmpty()) {
        return QString();
    }
    if (list.size() == 1) {
        return colorForCategory(list.first().toMap().value(QStringLiteral("category")).toString());
    }
    // Single fixed shared color for multi-birthday dates (independent of categories)
    return multiBirthdayColor();
}

QString BirthdayStore::buildTodayNotificationSummary(int month, int day) const
{
    QVariantList entries = birthdaysOn(month, day);
    const QDate today = QDate::currentDate();
    if (!QDate::isLeapYear(today.year()) && month == 2 && day == 28) {
        const QVariantList feb29 = birthdaysOn(2, 29);
        for (const QVariant &e : feb29) {
            entries.append(e);
        }
    }
    if (entries.isEmpty()) {
        return QString();
    }
    QStringList names;
    for (const QVariant &v : entries) {
        const QVariantMap m = v.toMap();
        const QString full = (m.value(QStringLiteral("firstName")).toString() + QLatin1Char(' ')
                              + m.value(QStringLiteral("lastName")).toString()).trimmed();
        if (!full.isEmpty()) {
            names.append(full);
        }
    }
    if (names.isEmpty()) {
        return QString();
    }
    return QStringLiteral("Bugün doğum günü: %1").arg(names.join(QStringLiteral(", ")));
}

bool BirthdayStore::notifyTodayBirthdays() const
{
    const QDate today = QDate::currentDate();
    const QString summary = buildTodayNotificationSummary(today.month(), today.day());
    if (summary.isEmpty()) {
        return false;
    }
    return QProcess::startDetached(
        QStringLiteral("notify-send"),
        {QStringLiteral("-a"), QStringLiteral("Zethropol Doğum Günü"),
         QStringLiteral("-u"), QStringLiteral("normal"),
         QStringLiteral("Doğum Günü Hatırlatıcısı"), summary});
}

QVariantList BirthdayStore::buildMonthGrid(int year, int month, bool weekStartsMonday) const
{
    QVariantList cells;
    const QDate firstOfMonth(year, month, 1);
    if (!firstOfMonth.isValid()) {
        return cells;
    }

    const int daysInMonth = firstOfMonth.daysInMonth();
    // Qt dayOfWeek: 1=Mon..7=Sun
    const int firstDow = firstOfMonth.dayOfWeek();
    const int leadingBlanks = weekStartsMonday ? (firstDow - 1) : (firstDow % 7);
    const QDate today = QDate::currentDate();
    const bool isLeap = QDate::isLeapYear(year);

    const int totalCells = ((leadingBlanks + daysInMonth) <= 35) ? 35 : 42;
    for (int idx = 0; idx < totalCells; ++idx) {
        const int dayNum = idx - leadingBlanks + 1;
        QVariantMap cell;
        if (dayNum < 1 || dayNum > daysInMonth) {
            cell.insert(QStringLiteral("day"), 0);
            cell.insert(QStringLiteral("month"), month);
            cell.insert(QStringLiteral("inCurrentMonth"), false);
            cell.insert(QStringLiteral("isToday"), false);
            cell.insert(QStringLiteral("count"), 0);
            cell.insert(QStringLiteral("markerColor"), QString());
        } else {
            QVariantList entries = birthdaysOn(month, dayNum);
            // In non-leap years, also surface Feb 29 birthdays on Feb 28 so they are never missed
            if (!isLeap && month == 2 && dayNum == 28) {
                const QVariantList feb29 = birthdaysOn(2, 29);
                for (const QVariant &e : feb29) {
                    entries.append(e);
                }
            }
            QString color;
            if (entries.size() == 1) {
                color = colorForCategory(entries.first().toMap().value(QStringLiteral("category")).toString());
            } else if (entries.size() >= 2) {
                color = multiBirthdayColor();
            }
            cell.insert(QStringLiteral("day"), dayNum);
            cell.insert(QStringLiteral("month"), month);
            cell.insert(QStringLiteral("inCurrentMonth"), true);
            cell.insert(QStringLiteral("isToday"), today.year() == year && today.month() == month && today.day() == dayNum);
            cell.insert(QStringLiteral("count"), entries.size());
            cell.insert(QStringLiteral("markerColor"), color);
            cell.insert(QStringLiteral("entries"), entries);
        }
        cells.append(cell);
    }
    return cells;
}

bool BirthdayStore::load()
{
    QFile f(storageFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        return false;
    }
    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(f.read(512 * 1024), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("records")).toArray();
    m_records.clear();
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) continue;
        const QJsonObject o = v.toObject();
        const QString id = o.value(QStringLiteral("id")).toString().trimmed();
        const QString fn = o.value(QStringLiteral("firstName")).toString().trimmed();
        const QString ln = o.value(QStringLiteral("lastName")).toString().trimmed();
        const int day = o.value(QStringLiteral("day")).toInt(0);
        const int month = o.value(QStringLiteral("month")).toInt(0);
        const QString cat = o.value(QStringLiteral("category")).toString();
        if (id.isEmpty() || fn.isEmpty() || !isValidDayMonth(day, month)) continue;
        QVariantMap rec;
        rec.insert(QStringLiteral("id"), id);
        rec.insert(QStringLiteral("firstName"), fn);
        rec.insert(QStringLiteral("lastName"), ln);
        rec.insert(QStringLiteral("fullName"), ln.isEmpty() ? fn : (fn + QLatin1Char(' ') + ln));
        rec.insert(QStringLiteral("day"), day);
        rec.insert(QStringLiteral("month"), month);
        const QString normCat = isValidCategory(cat) ? cat : QStringLiteral("other");
        rec.insert(QStringLiteral("category"), normCat);
        rec.insert(QStringLiteral("categoryLabel"), categoryLabelTr(normCat));
        m_records.append(rec);
    }
    return true;
}

bool BirthdayStore::save() const
{
    const QString path = storageFilePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    QJsonObject root;
    root.insert(QStringLiteral("records"), QJsonArray::fromVariantList(m_records));
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    return f.commit();
}

} // namespace zethropol::birthday

#include "MaestroEngine.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

QJsonObject readJsonFileObject(const QString &path)
{
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isObject() ? doc.object() : QJsonObject{};
}

QString appLabelForBinary(const QString &bin)
{
    if (bin == QStringLiteral("zethropol-fit-lab")) return QStringLiteral("FitLab");
    if (bin == QStringLiteral("zethropol-read-space")) return QStringLiteral("ReadSpace");
    if (bin == QStringLiteral("zethropol-ferment-lab")) return QStringLiteral("FermentLab");
    if (bin == QStringLiteral("zethropol-self-care")) return QStringLiteral("SelfCare");
    if (bin == QStringLiteral("zethropol-recipe-book")) return QStringLiteral("RecipeBook");
    if (bin == QStringLiteral("zethropol-coffee-lab")) return QStringLiteral("CoffeeLab");
    if (bin == QStringLiteral("zethropol-scent-lab")) return QStringLiteral("ScentLab");
    return {};
}

bool isAllowedEcosystemBinary(const QString &bin)
{
    static const QSet<QString> kAllowed = {
        QStringLiteral("zethropol-fit-lab"),
        QStringLiteral("zethropol-read-space"),
        QStringLiteral("zethropol-ferment-lab"),
        QStringLiteral("zethropol-self-care"),
        QStringLiteral("zethropol-recipe-book"),
        QStringLiteral("zethropol-coffee-lab"),
        QStringLiteral("zethropol-scent-lab")
    };
    return kAllowed.contains(bin);
}

} // namespace

MaestroEngine::MaestroEngine(const QString &dataDirOverride,
                             const QString &ecosystemDataRootOverride,
                             QObject *parent)
    : QObject(parent)
{
    QString baseDir = dataDirOverride.trimmed();
    if (baseDir.isEmpty()) {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (baseDir.isEmpty()) {
            baseDir = QDir::homePath() + QStringLiteral("/.local/share/zethropol-maestro");
        }
    }
    QDir().mkpath(baseDir);
    m_dataFilePath = QDir(baseDir).filePath(QStringLiteral("maestro_data.json"));

    m_ecosystemDataRoot = ecosystemDataRootOverride.trimmed();
    if (m_ecosystemDataRoot.isEmpty()) {
        m_ecosystemDataRoot = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        if (m_ecosystemDataRoot.isEmpty()) {
            m_ecosystemDataRoot = QDir::homePath() + QStringLiteral("/.local/share");
        }
    }

    loadState();
    ensureTodayState();
    scanEcosystemFiles();
    generateSmartTasksForToday();

    m_focusTimer.setInterval(1000);
    connect(&m_focusTimer, &QTimer::timeout, this, [this]() {
        if (!m_focusRunning) return;
        if (m_focusRemainingSeconds > 1) {
            --m_focusRemainingSeconds;
            emit focusTimerChanged();
            return;
        }
        if (m_focusPhase == QStringLiteral("Odak")) {
            m_todayFocusMinutes += m_focusWorkMinutes;
            saveState();
            emit dataChanged();
            if (m_focusBreakMinutes > 0) {
                m_focusPhase = QStringLiteral("Mola");
                m_focusRemainingSeconds = m_focusBreakMinutes * 60;
                dispatchNotification(QStringLiteral("Maestro — Odak Oturumu Tamamlandı"),
                                     QStringLiteral("%1 dakikalık derin odak bitti! Şimdi %2 dk dinlen.").arg(m_focusWorkMinutes).arg(m_focusBreakMinutes));
            } else {
                m_focusPhase = QStringLiteral("Tamamlandı");
                m_focusRunning = false;
                m_focusRemainingSeconds = 0;
                m_focusTimer.stop();
                dispatchNotification(QStringLiteral("Maestro — Odak Tamamlandı"),
                                     QStringLiteral("%1 dakikalık odak oturumu kaydedildi.").arg(m_focusWorkMinutes));
            }
        } else {
            m_focusPhase = QStringLiteral("Mola Bitti");
            m_focusRunning = false;
            m_focusRemainingSeconds = 0;
            m_focusTimer.stop();
            dispatchNotification(QStringLiteral("Maestro — Mola Bitti"),
                                 QStringLiteral("Yeni odak oturumuna veya günlük görevlerine hazırsın."));
        }
        emit focusTimerChanged();
    });
}

void MaestroEngine::ensureTodayState()
{
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    if (m_todayIso != today) {
        m_todayIso = today;
        m_waterMl = 0;
        m_nutriProtein = false;
        m_nutriVeggies = false;
        m_nutriFermented = false;
        m_nutriLowSugar = false;
        m_todayFocusMinutes = 0;
    }
    if (m_habits.isEmpty()) {
        m_habits.append({QUuid::createUuid().toString(QUuid::WithoutBraces), QStringLiteral("Günde 15 dk yürüyüş veya esneme"), QStringLiteral("Fiziksel"), QString(), 0});
        m_habits.append({QUuid::createUuid().toString(QUuid::WithoutBraces), QStringLiteral("En az 20 sayfa kitap okuma"), QStringLiteral("Bilişsel"), QString(), 0});
        m_habits.append({QUuid::createUuid().toString(QUuid::WithoutBraces), QStringLiteral("Yatmadan 1 saat önce ekranı bırakma"), QStringLiteral("Öz Bakım"), QString(), 0});
    }
}

void MaestroEngine::scanEcosystemFiles()
{
    m_eco = EcosystemSnapshot{};
    const QDir root(m_ecosystemDataRoot);
    const qint64 sevenDaysAgo = QDateTime::currentMSecsSinceEpoch() - 7LL * 86400000LL;

    // 1) FitLab
    {
        QJsonObject obj = readJsonFileObject(root.filePath(QStringLiteral("zethropol-fit-lab/fit_lab_data.json")));
        if (obj.isEmpty()) obj = readJsonFileObject(root.filePath(QStringLiteral("Zethropol FitLab/fit_lab_data.json")));
        m_eco.fitActiveProgram = obj.value(QStringLiteral("activeProgramId")).toString();
        int highStrain = 0;
        for (const QJsonValue &v : obj.value(QStringLiteral("logs")).toArray()) {
            const QJsonObject l = v.toObject();
            if (static_cast<qint64>(l.value(QStringLiteral("timestampMs")).toDouble()) >= sevenDaysAgo) {
                ++m_eco.fitWeeklySessions;
                if (l.value(QStringLiteral("rpe")).toInt() >= 9 && l.value(QStringLiteral("recoveryScore")).toInt(4) <= 2) {
                    ++highStrain;
                }
            }
        }
        m_eco.fitRecoveryAlert = (highStrain >= 2);
    }

    // 2) ReadSpace
    {
        QJsonObject obj = readJsonFileObject(root.filePath(QStringLiteral("zethropol-read-space/read_space_data.json")));
        if (obj.isEmpty()) obj = readJsonFileObject(root.filePath(QStringLiteral("Zethropol ReadSpace/read_space_data.json")));
        m_eco.readDailyGoal = qMax(5, obj.value(QStringLiteral("dailyPageGoal")).toInt(30));
        for (const QJsonValue &v : obj.value(QStringLiteral("books")).toArray()) {
            if (v.toObject().value(QStringLiteral("status")).toString() == QStringLiteral("reading")) {
                ++m_eco.readActiveBooks;
            }
        }
        for (const QJsonValue &v : obj.value(QStringLiteral("logs")).toArray()) {
            const QJsonObject l = v.toObject();
            if (l.value(QStringLiteral("dateIso")).toString() == m_todayIso) {
                m_eco.readTodayPages += l.value(QStringLiteral("pagesRead")).toInt(0);
            }
        }
    }

    // 3) FermentLab
    {
        QJsonObject obj = readJsonFileObject(root.filePath(QStringLiteral("zethropol-ferment-lab/ferment_lab_data.json")));
        if (obj.isEmpty()) obj = readJsonFileObject(root.filePath(QStringLiteral("Zethropol FermentLab/ferment_lab_data.json")));
        for (const QJsonValue &v : obj.value(QStringLiteral("batches")).toArray()) {
            const QJsonObject b = v.toObject();
            if (b.value(QStringLiteral("status")).toString() == QStringLiteral("active")) {
                ++m_eco.fermentActiveBatches;
                if (b.value(QStringLiteral("notifiedStageDone")).toBool() || b.value(QStringLiteral("notifiedBurpDue")).toBool()) {
                    ++m_eco.fermentDueAlerts;
                }
            }
        }
    }

    // 4) SelfCare, RecipeBook, CoffeeLab
    {
        const QJsonObject sc = readJsonFileObject(root.filePath(QStringLiteral("Zethropol SelfCare/selfcare.json")));
        m_eco.selfCareRoutineCount = sc.value(QStringLiteral("routines")).toArray().size();
        const QJsonObject rb = readJsonFileObject(root.filePath(QStringLiteral("Zethropol RecipeBook/recipes.json")));
        m_eco.recipeCount = rb.value(QStringLiteral("recipes")).toArray().size();
        const QJsonObject cl = readJsonFileObject(root.filePath(QStringLiteral("Zethropol CoffeeLab/coffeelab.json")));
        m_eco.coffeeCount = cl.value(QStringLiteral("logs")).toArray().size();
    }
}

void MaestroEngine::generateSmartTasksForToday()
{
    auto hasAutoTaskFor = [&](const QString &axis, const QString &bin) -> bool {
        for (const DailyTask &t : m_tasks) {
            if (t.dateIso == m_todayIso && t.autoGenerated && t.axis == axis && t.linkedAppBinary == bin) {
                return true;
            }
        }
        return false;
    };

    auto ensureAuto = [&](const QString &title, const QString &axis, const QString &bin) {
        if (hasAutoTaskFor(axis, bin)) return;
        m_tasks.append(DailyTask{
            QUuid::createUuid().toString(QUuid::WithoutBraces),
            m_todayIso,
            title,
            axis,
            bin,
            appLabelForBinary(bin),
            false,
            true
        });
    };

    // Physical suggestion based on sleep/energy + FitLab load
    if (m_eco.fitRecoveryAlert || m_sleepHours < 6.0 || m_energyLevel <= 2) {
        ensureAuto(QStringLiteral("Toparlanma öncelikli: 15 dk hafif mobilite & yürüyüş yap"), QStringLiteral("Fiziksel"), QStringLiteral("zethropol-fit-lab"));
    } else if (m_eco.fitWeeklySessions < 3) {
        ensureAuto(QStringLiteral("Haftalık hareket hedefin için 30–45 dk antrenman yap"), QStringLiteral("Fiziksel"), QStringLiteral("zethropol-fit-lab"));
    }

    // Cognitive suggestion based on ReadSpace
    if (m_eco.readTodayPages < m_eco.readDailyGoal) {
        ensureAuto(QStringLiteral("Bilişsel gelişim: Bugün en az %1 sayfa kitap oku").arg(m_eco.readDailyGoal), QStringLiteral("Bilişsel"), QStringLiteral("zethropol-read-space"));
    }

    // Nutrition & hydration suggestion
    if (m_waterMl < m_waterGoalMl) {
        ensureAuto(QStringLiteral("Hidrasyon: %1 ml günlük su hedefine ulaş").arg(m_waterGoalMl), QStringLiteral("Beslenme"), QStringLiteral("zethropol-recipe-book"));
    }
    if (m_eco.fermentDueAlerts > 0) {
        ensureAuto(QStringLiteral("FermentLab'de bekleyen %1 kavanoz/gaz alma uyarısını kontrol et").arg(m_eco.fermentDueAlerts), QStringLiteral("Beslenme"), QStringLiteral("zethropol-ferment-lab"));
    }

    // Self-care suggestion
    ensureAuto(QStringLiteral("Akşam öz bakım rutinini tamamla ve uykuya hazırlan"), QStringLiteral("Öz Bakım"), QStringLiteral("zethropol-self-care"));
}

void MaestroEngine::loadState()
{
    QFile f(m_dataFilePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject root = doc.object();

    m_todayIso = root.value(QStringLiteral("todayIso")).toString();
    m_sleepHours = root.value(QStringLiteral("sleepHours")).toDouble(7.5);
    m_energyLevel = qBound(1, root.value(QStringLiteral("energyLevel")).toInt(4), 5);
    m_mood = root.value(QStringLiteral("mood")).toString(QStringLiteral("Dengeli"));
    m_mainIntention = root.value(QStringLiteral("mainIntention")).toString();
    m_waterMl = qMax(0, root.value(QStringLiteral("waterMl")).toInt(0));
    m_waterGoalMl = qBound(1000, root.value(QStringLiteral("waterGoalMl")).toInt(2250), 5000);
    m_caffeineCutoffHour = qBound(10, root.value(QStringLiteral("caffeineCutoffHour")).toInt(15), 21);
    m_nutriProtein = root.value(QStringLiteral("nutriProtein")).toBool(false);
    m_nutriVeggies = root.value(QStringLiteral("nutriVeggies")).toBool(false);
    m_nutriFermented = root.value(QStringLiteral("nutriFermented")).toBool(false);
    m_nutriLowSugar = root.value(QStringLiteral("nutriLowSugar")).toBool(false);
    m_todayFocusMinutes = qMax(0, root.value(QStringLiteral("todayFocusMinutes")).toInt(0));
    m_desktopNotificationsEnabled = root.value(QStringLiteral("desktopNotificationsEnabled")).toBool(true);

    m_tasks.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("tasks")).toArray()) {
        const QJsonObject o = v.toObject();
        DailyTask t;
        t.id = o.value(QStringLiteral("id")).toString();
        t.dateIso = o.value(QStringLiteral("dateIso")).toString();
        t.title = o.value(QStringLiteral("title")).toString();
        t.axis = o.value(QStringLiteral("axis")).toString(QStringLiteral("Düzen"));
        t.linkedAppBinary = o.value(QStringLiteral("linkedAppBinary")).toString();
        t.linkedAppLabel = appLabelForBinary(t.linkedAppBinary);
        t.done = o.value(QStringLiteral("done")).toBool(false);
        t.autoGenerated = o.value(QStringLiteral("autoGenerated")).toBool(false);
        if (!t.id.isEmpty() && !t.title.isEmpty()) m_tasks.append(t);
    }

    m_habits.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("habits")).toArray()) {
        const QJsonObject o = v.toObject();
        Habit h;
        h.id = o.value(QStringLiteral("id")).toString();
        h.title = o.value(QStringLiteral("title")).toString();
        h.axis = o.value(QStringLiteral("axis")).toString(QStringLiteral("Düzen"));
        h.lastCompletedDateIso = o.value(QStringLiteral("lastCompletedDateIso")).toString();
        h.streak = qMax(0, o.value(QStringLiteral("streak")).toInt(0));
        if (!h.id.isEmpty() && !h.title.isEmpty()) m_habits.append(h);
    }

    m_reflections.clear();
    for (const QJsonValue &v : root.value(QStringLiteral("reflections")).toArray()) {
        const QJsonObject o = v.toObject();
        Reflection r;
        r.id = o.value(QStringLiteral("id")).toString();
        r.dateIso = o.value(QStringLiteral("dateIso")).toString();
        r.wentWell = o.value(QStringLiteral("wentWell")).toString();
        r.blockedBy = o.value(QStringLiteral("blockedBy")).toString();
        r.nextWeekFocus = o.value(QStringLiteral("nextWeekFocus")).toString();
        r.balanceScore = o.value(QStringLiteral("balanceScore")).toInt(0);
        if (!r.id.isEmpty()) m_reflections.append(r);
    }
}

void MaestroEngine::saveState() const
{
    QJsonObject root;
    root.insert(QStringLiteral("todayIso"), m_todayIso);
    root.insert(QStringLiteral("sleepHours"), m_sleepHours);
    root.insert(QStringLiteral("energyLevel"), m_energyLevel);
    root.insert(QStringLiteral("mood"), m_mood);
    root.insert(QStringLiteral("mainIntention"), m_mainIntention);
    root.insert(QStringLiteral("waterMl"), m_waterMl);
    root.insert(QStringLiteral("waterGoalMl"), m_waterGoalMl);
    root.insert(QStringLiteral("caffeineCutoffHour"), m_caffeineCutoffHour);
    root.insert(QStringLiteral("nutriProtein"), m_nutriProtein);
    root.insert(QStringLiteral("nutriVeggies"), m_nutriVeggies);
    root.insert(QStringLiteral("nutriFermented"), m_nutriFermented);
    root.insert(QStringLiteral("nutriLowSugar"), m_nutriLowSugar);
    root.insert(QStringLiteral("todayFocusMinutes"), m_todayFocusMinutes);
    root.insert(QStringLiteral("desktopNotificationsEnabled"), m_desktopNotificationsEnabled);

    QJsonArray tasksArr;
    for (const DailyTask &t : m_tasks) {
        tasksArr.append(QJsonObject{
            {QStringLiteral("id"), t.id},
            {QStringLiteral("dateIso"), t.dateIso},
            {QStringLiteral("title"), t.title},
            {QStringLiteral("axis"), t.axis},
            {QStringLiteral("linkedAppBinary"), t.linkedAppBinary},
            {QStringLiteral("done"), t.done},
            {QStringLiteral("autoGenerated"), t.autoGenerated}
        });
    }
    root.insert(QStringLiteral("tasks"), tasksArr);

    QJsonArray habitsArr;
    for (const Habit &h : m_habits) {
        habitsArr.append(QJsonObject{
            {QStringLiteral("id"), h.id},
            {QStringLiteral("title"), h.title},
            {QStringLiteral("axis"), h.axis},
            {QStringLiteral("lastCompletedDateIso"), h.lastCompletedDateIso},
            {QStringLiteral("streak"), h.streak}
        });
    }
    root.insert(QStringLiteral("habits"), habitsArr);

    QJsonArray refArr;
    for (const Reflection &r : m_reflections) {
        refArr.append(QJsonObject{
            {QStringLiteral("id"), r.id},
            {QStringLiteral("dateIso"), r.dateIso},
            {QStringLiteral("wentWell"), r.wentWell},
            {QStringLiteral("blockedBy"), r.blockedBy},
            {QStringLiteral("nextWeekFocus"), r.nextWeekFocus},
            {QStringLiteral("balanceScore"), r.balanceScore}
        });
    }
    root.insert(QStringLiteral("reflections"), refArr);

    QFile f(m_dataFilePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    }
}

void MaestroEngine::setStatus(const QString &msg)
{
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    emit statusChanged();
}

void MaestroEngine::dispatchNotification(const QString &title, const QString &body) const
{
    if (!m_desktopNotificationsEnabled) return;
    const QString bin = QStandardPaths::findExecutable(QStringLiteral("notify-send"));
    if (bin.isEmpty()) return;
    QProcess::startDetached(bin, {
        QStringLiteral("-a"), QStringLiteral("Zethropol Maestro"),
        QStringLiteral("-i"), QStringLiteral("zethropol-maestro"),
        QStringLiteral("-u"), QStringLiteral("normal"),
        title,
        body
    });
}

void MaestroEngine::setDesktopNotificationsEnabled(bool enabled)
{
    if (m_desktopNotificationsEnabled == enabled) return;
    m_desktopNotificationsEnabled = enabled;
    saveState();
    emit settingsChanged();
}

QString MaestroEngine::focusDisplay() const
{
    const int mins = m_focusRemainingSeconds / 60;
    const int secs = m_focusRemainingSeconds % 60;
    return QStringLiteral("%1:%2").arg(mins, 2, 10, QLatin1Char('0')).arg(secs, 2, 10, QLatin1Char('0'));
}

QVariantMap MaestroEngine::todayCheckIn() const
{
    const int curHour = QTime::currentTime().hour();
    const bool pastCaffeineCutoff = (curHour >= m_caffeineCutoffHour);
    return QVariantMap{
        {QStringLiteral("dateIso"), m_todayIso},
        {QStringLiteral("sleepHours"), m_sleepHours},
        {QStringLiteral("energyLevel"), m_energyLevel},
        {QStringLiteral("mood"), m_mood},
        {QStringLiteral("mainIntention"), m_mainIntention},
        {QStringLiteral("waterMl"), m_waterMl},
        {QStringLiteral("waterGoalMl"), m_waterGoalMl},
        {QStringLiteral("waterProgress"), std::clamp(static_cast<double>(m_waterMl) / qMax(1, m_waterGoalMl), 0.0, 1.0)},
        {QStringLiteral("caffeineCutoffHour"), m_caffeineCutoffHour},
        {QStringLiteral("pastCaffeineCutoff"), pastCaffeineCutoff},
        {QStringLiteral("nutriProtein"), m_nutriProtein},
        {QStringLiteral("nutriVeggies"), m_nutriVeggies},
        {QStringLiteral("nutriFermented"), m_nutriFermented},
        {QStringLiteral("nutriLowSugar"), m_nutriLowSugar},
        {QStringLiteral("todayFocusMinutes"), m_todayFocusMinutes}
    };
}

QVariantList MaestroEngine::dailyTasks() const
{
    QVariantList out;
    for (const DailyTask &t : m_tasks) {
        if (t.dateIso != m_todayIso) continue;
        out.append(QVariantMap{
            {QStringLiteral("id"), t.id},
            {QStringLiteral("title"), t.title},
            {QStringLiteral("axis"), t.axis},
            {QStringLiteral("linkedAppBinary"), t.linkedAppBinary},
            {QStringLiteral("linkedAppLabel"), t.linkedAppLabel},
            {QStringLiteral("done"), t.done},
            {QStringLiteral("autoGenerated"), t.autoGenerated}
        });
    }
    return out;
}

QVariantList MaestroEngine::wheelOfLife() const
{
    // 1) Physical Health (0-100)
    int physScore = qMin(100, m_eco.fitWeeklySessions * 25 + (m_energyLevel * 5));
    if (m_eco.fitRecoveryAlert) physScore = qMin(physScore, 65);
    for (const DailyTask &t : m_tasks) {
        if (t.dateIso == m_todayIso && t.axis == QStringLiteral("Fiziksel") && t.done) physScore = qMin(100, physScore + 20);
    }

    // 2) Cognitive Capacity (0-100)
    const int readPct = qMin(60, static_cast<int>((m_eco.readTodayPages * 60.0) / qMax(1, m_eco.readDailyGoal)));
    const int focusPct = qMin(40, (m_todayFocusMinutes * 40) / 50);
    int cogScore = qMin(100, readPct + focusPct);
    for (const DailyTask &t : m_tasks) {
        if (t.dateIso == m_todayIso && t.axis == QStringLiteral("Bilişsel") && t.done) cogScore = qMin(100, cogScore + 20);
    }

    // 3) Nutrition & Hydration (0-100)
    const int waterScore = qMin(50, static_cast<int>((m_waterMl * 50.0) / qMax(1, m_waterGoalMl)));
    const int nutriChecks = (m_nutriProtein ? 13 : 0) + (m_nutriVeggies ? 13 : 0) + (m_nutriFermented ? 12 : 0) + (m_nutriLowSugar ? 12 : 0);
    const int nutriScore = qMin(100, waterScore + nutriChecks);

    // 4) Self-Care & Sleep (0-100)
    const int sleepScore = (m_sleepHours >= 7.0 && m_sleepHours <= 9.0) ? 55 : (m_sleepHours >= 6.0 ? 35 : 15);
    int careScore = sleepScore + (m_energyLevel * 5);
    for (const DailyTask &t : m_tasks) {
        if (t.dateIso == m_todayIso && t.axis == QStringLiteral("Öz Bakım") && t.done) careScore = qMin(100, careScore + 20);
    }
    careScore = qMin(100, careScore);

    // 5) Daily Rhythm & Order (0-100)
    int todayTotal = 0;
    int todayDone = 0;
    for (const DailyTask &t : m_tasks) {
        if (t.dateIso == m_todayIso) {
            ++todayTotal;
            if (t.done) ++todayDone;
        }
    }
    const int orderScore = todayTotal > 0 ? static_cast<int>(std::round((todayDone * 100.0) / todayTotal)) : 50;

    return {
        QVariantMap{{QStringLiteral("axis"), QStringLiteral("Fiziksel Sağlık")}, {QStringLiteral("score"), physScore}, {QStringLiteral("detail"), QStringLiteral("FitLab son 7 gün: %1 seans").arg(m_eco.fitWeeklySessions)}},
        QVariantMap{{QStringLiteral("axis"), QStringLiteral("Bilişsel Kapasite")}, {QStringLiteral("score"), cogScore}, {QStringLiteral("detail"), QStringLiteral("ReadSpace bugün: %1/%2 s. • Odak: %3 dk").arg(m_eco.readTodayPages).arg(m_eco.readDailyGoal).arg(m_todayFocusMinutes)}},
        QVariantMap{{QStringLiteral("axis"), QStringLiteral("Beslenme & Hidrasyon")}, {QStringLiteral("score"), nutriScore}, {QStringLiteral("detail"), QStringLiteral("Su: %1/%2 ml • FermentLab: %3 aktif").arg(m_waterMl).arg(m_waterGoalMl).arg(m_eco.fermentActiveBatches)}},
        QVariantMap{{QStringLiteral("axis"), QStringLiteral("Öz Bakım & Uyku")}, {QStringLiteral("score"), careScore}, {QStringLiteral("detail"), QStringLiteral("Uyku: %1 sa • Enerji: %2/5").arg(m_sleepHours, 0, 'f', 1).arg(m_energyLevel)}},
        QVariantMap{{QStringLiteral("axis"), QStringLiteral("Günlük Düzen")}, {QStringLiteral("score"), orderScore}, {QStringLiteral("detail"), QStringLiteral("Tamamlanan görev: %1/%2").arg(todayDone).arg(todayTotal)}}
    };
}

QVariantList MaestroEngine::ecosystemApps() const
{
    auto card = [](const QString &name, const QString &bin, const QString &role, const QString &summary) {
        const bool installed = !QStandardPaths::findExecutable(bin).isEmpty();
        return QVariantMap{
            {QStringLiteral("name"), name},
            {QStringLiteral("binary"), bin},
            {QStringLiteral("role"), role},
            {QStringLiteral("summary"), summary},
            {QStringLiteral("installed"), installed}
        };
    };

    return {
        card(QStringLiteral("Zethropol FitLab"), QStringLiteral("zethropol-fit-lab"), QStringLiteral("Fiziksel Aktivite & Takviye Bilimi"),
             QStringLiteral("Son 7 gün: %1 antrenman%2").arg(m_eco.fitWeeklySessions).arg(m_eco.fitRecoveryAlert ? QStringLiteral(" • Toparlanma uyarısı") : QString())),
        card(QStringLiteral("Zethropol ReadSpace"), QStringLiteral("zethropol-read-space"), QStringLiteral("Bilişsel Gelişim & Okuma"),
             QStringLiteral("Aktif kitap: %1 • Bugün okunan: %2/%3 sayfa").arg(m_eco.readActiveBooks).arg(m_eco.readTodayPages).arg(m_eco.readDailyGoal)),
        card(QStringLiteral("Zethropol FermentLab"), QStringLiteral("zethropol-ferment-lab"), QStringLiteral("Probiyotik Beslenme"),
             QStringLiteral("Aktif kavanoz: %1 • Bekleyen uyarı: %2").arg(m_eco.fermentActiveBatches).arg(m_eco.fermentDueAlerts)),
        card(QStringLiteral("Zethropol SelfCare"), QStringLiteral("zethropol-self-care"), QStringLiteral("Öz Bakım & Rutin"),
             QStringLiteral("Kayıtlı rutin: %1").arg(m_eco.selfCareRoutineCount)),
        card(QStringLiteral("Zethropol RecipeBook"), QStringLiteral("zethropol-recipe-book"), QStringLiteral("Yeme-İçme & Tarifler"),
             QStringLiteral("Kayıtlı tarif: %1").arg(m_eco.recipeCount)),
        card(QStringLiteral("Zethropol CoffeeLab"), QStringLiteral("zethropol-coffee-lab"), QStringLiteral("Kafein & Demleme Ritüeli"),
             QStringLiteral("Kafein kesim saati: %1:00 • Kayıt: %2").arg(m_caffeineCutoffHour).arg(m_eco.coffeeCount)),
        card(QStringLiteral("Zethropol ScentLab"), QStringLiteral("zethropol-scent-lab"), QStringLiteral("Günlük Stil & Hazırlık"),
             QStringLiteral("Kişisel parfüm & etkinlik stilisti"))
    };
}

QVariantList MaestroEngine::habits() const
{
    QVariantList out;
    for (const Habit &h : m_habits) {
        out.append(QVariantMap{
            {QStringLiteral("id"), h.id},
            {QStringLiteral("title"), h.title},
            {QStringLiteral("axis"), h.axis},
            {QStringLiteral("doneToday"), h.lastCompletedDateIso == m_todayIso},
            {QStringLiteral("streak"), h.streak}
        });
    }
    return out;
}

QVariantList MaestroEngine::weeklyReflections() const
{
    QVariantList out;
    for (const Reflection &r : m_reflections) {
        out.append(QVariantMap{
            {QStringLiteral("id"), r.id},
            {QStringLiteral("dateIso"), r.dateIso},
            {QStringLiteral("wentWell"), r.wentWell},
            {QStringLiteral("blockedBy"), r.blockedBy},
            {QStringLiteral("nextWeekFocus"), r.nextWeekFocus},
            {QStringLiteral("balanceScore"), r.balanceScore}
        });
    }
    return out;
}

QVariantMap MaestroEngine::coachSummary() const
{
    const QVariantList wheel = wheelOfLife();
    int sum = 0;
    int minScore = 101;
    int maxScore = -1;
    QString weakestAxis;
    QString strongestAxis;

    for (const QVariant &v : wheel) {
        const QVariantMap m = v.toMap();
        const int sc = m.value(QStringLiteral("score")).toInt();
        const QString ax = m.value(QStringLiteral("axis")).toString();
        sum += sc;
        if (sc < minScore) { minScore = sc; weakestAxis = ax; }
        if (sc > maxScore) { maxScore = sc; strongestAxis = ax; }
    }
    const int avg = wheel.isEmpty() ? 0 : (sum / wheel.size());

    QString advice;
    if (m_sleepHours < 6.0 || m_eco.fitRecoveryAlert) {
        advice = QStringLiteral("Bugün bedeninin toparlanmaya ihtiyacı var: ağır yüklenme yerine 15 dk hafif mobilite, bol su ve erken uyku planla.");
    } else if (m_waterMl < m_waterGoalMl / 2) {
        advice = QStringLiteral("Hidrasyon geride (%1 ml) — hemen büyük bir bardak su iç ve '%2' eksenine 15 dakikalık küçük bir adım ayır.").arg(m_waterMl).arg(weakestAxis);
    } else if (m_eco.readTodayPages == 0 && m_todayFocusMinutes == 0) {
        advice = QStringLiteral("Zihnini keskinleştir: 25 dakikalık bir Derin Odak oturumu veya ReadSpace'te 15 sayfa okuma harika bir başlangıç olur.");
    } else {
        advice = QStringLiteral("Denge puanın %1/100! En güçlü alanın '%2'; bugün '%3' eksenine küçük bir dokunuş yaparak günü dengeli kapatabilirsin.")
                     .arg(avg).arg(strongestAxis, weakestAxis);
    }

    return QVariantMap{
        {QStringLiteral("balanceScore"), avg},
        {QStringLiteral("strongestAxis"), strongestAxis},
        {QStringLiteral("weakestAxis"), weakestAxis},
        {QStringLiteral("advice"), advice}
    };
}

void MaestroEngine::updateTodayCheckIn(double sleepHours, int energyLevel, const QString &mood, const QString &mainIntention)
{
    ensureTodayState();
    m_sleepHours = std::clamp(sleepHours, 2.0, 14.0);
    m_energyLevel = qBound(1, energyLevel, 5);
    m_mood = mood.trimmed().isEmpty() ? QStringLiteral("Dengeli") : mood.trimmed();
    m_mainIntention = mainIntention.trimmed();
    saveState();
    setStatus(QStringLiteral("Günlük check-in güncellendi (%1 sa uyku • Enerji %2/5).").arg(m_sleepHours, 0, 'f', 1).arg(m_energyLevel));
    emit dataChanged();
}

void MaestroEngine::addWaterMl(int deltaMl)
{
    ensureTodayState();
    m_waterMl = qBound(0, m_waterMl + deltaMl, 8000);
    saveState();
    setStatus(QStringLiteral("Su takibi: %1 / %2 ml").arg(m_waterMl).arg(m_waterGoalMl));
    emit dataChanged();
}

void MaestroEngine::setWaterGoalMl(int goalMl)
{
    m_waterGoalMl = qBound(1000, goalMl, 5000);
    saveState();
    emit dataChanged();
}

void MaestroEngine::toggleNutritionCheck(const QString &key)
{
    ensureTodayState();
    if (key == QStringLiteral("protein")) m_nutriProtein = !m_nutriProtein;
    else if (key == QStringLiteral("veggies")) m_nutriVeggies = !m_nutriVeggies;
    else if (key == QStringLiteral("fermented")) m_nutriFermented = !m_nutriFermented;
    else if (key == QStringLiteral("lowSugar")) m_nutriLowSugar = !m_nutriLowSugar;
    saveState();
    emit dataChanged();
}

void MaestroEngine::setCaffeineCutoffHour(int hour24)
{
    m_caffeineCutoffHour = qBound(10, hour24, 21);
    saveState();
    emit dataChanged();
}

void MaestroEngine::refreshEcosystemPulse()
{
    ensureTodayState();
    scanEcosystemFiles();
    generateSmartTasksForToday();
    saveState();
    setStatus(QStringLiteral("Zethropol ekosistem verileri yenilendi."));
    emit dataChanged();
}

QString MaestroEngine::addCustomTask(const QString &title, const QString &axis, const QString &linkedAppBinary)
{
    ensureTodayState();
    const QString clean = title.trimmed();
    if (clean.isEmpty()) return {};
    const QString safeBin = isAllowedEcosystemBinary(linkedAppBinary.trimmed()) ? linkedAppBinary.trimmed() : QString();
    DailyTask t{
        QUuid::createUuid().toString(QUuid::WithoutBraces),
        m_todayIso,
        clean,
        axis.trimmed().isEmpty() ? QStringLiteral("Düzen") : axis.trimmed(),
        safeBin,
        appLabelForBinary(safeBin),
        false,
        false
    };
    m_tasks.prepend(t);
    saveState();
    setStatus(QStringLiteral("Görev eklendi: %1").arg(clean));
    emit dataChanged();
    return t.id;
}

bool MaestroEngine::toggleTaskDone(const QString &taskId)
{
    for (DailyTask &t : m_tasks) {
        if (t.id == taskId) {
            t.done = !t.done;
            saveState();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

bool MaestroEngine::deleteTask(const QString &taskId)
{
    for (int i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks.at(i).id == taskId) {
            m_tasks.removeAt(i);
            saveState();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QString MaestroEngine::addHabit(const QString &title, const QString &axis)
{
    const QString clean = title.trimmed();
    if (clean.isEmpty()) return {};
    Habit h{QUuid::createUuid().toString(QUuid::WithoutBraces), clean, axis.trimmed().isEmpty() ? QStringLiteral("Düzen") : axis.trimmed(), QString(), 0};
    m_habits.prepend(h);
    saveState();
    emit dataChanged();
    return h.id;
}

bool MaestroEngine::toggleHabitToday(const QString &habitId)
{
    ensureTodayState();
    const QString yesterday = QDate::currentDate().addDays(-1).toString(Qt::ISODate);
    for (Habit &h : m_habits) {
        if (h.id != habitId) continue;
        if (h.lastCompletedDateIso == m_todayIso) {
            h.lastCompletedDateIso.clear();
            h.streak = qMax(0, h.streak - 1);
        } else {
            h.streak = (h.lastCompletedDateIso == yesterday) ? (h.streak + 1) : 1;
            h.lastCompletedDateIso = m_todayIso;
        }
        saveState();
        emit dataChanged();
        return true;
    }
    return false;
}

bool MaestroEngine::deleteHabit(const QString &habitId)
{
    for (int i = 0; i < m_habits.size(); ++i) {
        if (m_habits.at(i).id == habitId) {
            m_habits.removeAt(i);
            saveState();
            emit dataChanged();
            return true;
        }
    }
    return false;
}

QString MaestroEngine::addWeeklyReflection(const QString &wentWell, const QString &blockedBy, const QString &nextWeekFocus)
{
    if (wentWell.trimmed().isEmpty() && nextWeekFocus.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Yansıtma için en az bir alan doldurun."));
        return {};
    }
    Reflection r;
    r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    r.dateIso = QDate::currentDate().toString(Qt::ISODate);
    r.wentWell = wentWell.trimmed();
    r.blockedBy = blockedBy.trimmed();
    r.nextWeekFocus = nextWeekFocus.trimmed();
    r.balanceScore = coachSummary().value(QStringLiteral("balanceScore")).toInt();
    m_reflections.prepend(r);
    saveState();
    setStatus(QStringLiteral("Haftalık yansıtma kaydedildi."));
    emit dataChanged();
    return r.id;
}

void MaestroEngine::startFocusTimer(int workMinutes, int breakMinutes)
{
    m_focusWorkMinutes = qBound(5, workMinutes, 120);
    m_focusBreakMinutes = qBound(0, breakMinutes, 30);
    m_focusPhase = QStringLiteral("Odak");
    m_focusRemainingSeconds = m_focusWorkMinutes * 60;
    m_focusRunning = true;
    m_focusTimer.start();
    setStatus(QStringLiteral("Derin odak başlatıldı (%1 dk).").arg(m_focusWorkMinutes));
    emit focusTimerChanged();
}

void MaestroEngine::toggleFocusPause()
{
    if (m_focusRemainingSeconds <= 0) return;
    m_focusRunning = !m_focusRunning;
    if (m_focusRunning) m_focusTimer.start();
    else m_focusTimer.stop();
    emit focusTimerChanged();
}

void MaestroEngine::stopFocusTimer()
{
    m_focusTimer.stop();
    m_focusRunning = false;
    m_focusRemainingSeconds = 0;
    m_focusPhase = QStringLiteral("Hazır");
    emit focusTimerChanged();
}

bool MaestroEngine::launchEcosystemApp(const QString &binaryName)
{
    const QString clean = binaryName.trimmed();
    if (!isAllowedEcosystemBinary(clean)) {
        setStatus(QStringLiteral("İzin verilmeyen uygulama komutu reddedildi."));
        return false;
    }
    const QString exe = QStandardPaths::findExecutable(clean);
    if (exe.isEmpty()) {
        setStatus(QStringLiteral("%1 henüz sistemde kurulu değil.").arg(appLabelForBinary(clean)));
        return false;
    }
    const bool ok = QProcess::startDetached(exe, {});
    setStatus(ok ? QStringLiteral("%1 açılıyor...").arg(appLabelForBinary(clean))
                 : QStringLiteral("%1 başlatılamadı.").arg(appLabelForBinary(clean)));
    return ok;
}

void MaestroEngine::sendTestNotification()
{
    dispatchNotification(QStringLiteral("Zethropol Maestro"),
                         QStringLiteral("Yaşam koçu masaüstü bildirimleri aktif! Odak oturumu ve günlük hatırlatmalar buradan bildirilecek."));
    setStatus(QStringLiteral("Test bildirimi gönderildi."));
}

bool MaestroEngine::exportWeeklySummaryMarkdown(const QString &filePathOrUrl)
{
    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) {
        path = QUrl(path).toLocalFile();
    }
    if (path.isEmpty()) return false;

    QString md;
    md += QStringLiteral("# Zethropol Maestro — Haftalık Yaşam Özeti\n\n");
    md += QStringLiteral("- **Tarih:** %1\n").arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    const QVariantMap sum = coachSummary();
    md += QStringLiteral("- **Yaşam Dengesi Skoru:** %1 / 100\n").arg(sum.value(QStringLiteral("balanceScore")).toInt());
    md += QStringLiteral("- **Bugünkü Odak:** %1 dk\n").arg(todayFocusMinutes());
    const QVariantMap chk = todayCheckIn();
    md += QStringLiteral("- **Su Tüketimi:** %1 / %2 ml\n\n")
              .arg(chk.value(QStringLiteral("waterMl")).toInt())
              .arg(chk.value(QStringLiteral("waterGoalMl")).toInt());

    md += QStringLiteral("## Yaşam Çarkı Alanları\n\n");
    for (const QVariant &v : wheelOfLife()) {
        const QVariantMap d = v.toMap();
        md += QStringLiteral("- **%1:** %2/10\n")
                  .arg(d.value(QStringLiteral("name")).toString())
                  .arg(d.value(QStringLiteral("score")).toInt());
    }

    md += QStringLiteral("\n## Alışkanlıklar\n\n");
    for (const QVariant &v : habits()) {
        const QVariantMap h = v.toMap();
        md += QStringLiteral("- %1 (Seri: %2 gün)\n")
                  .arg(h.value(QStringLiteral("title")).toString())
                  .arg(h.value(QStringLiteral("streak")).toInt());
    }

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        setStatus(QStringLiteral("Markdown dışa aktarılamadı: %1").arg(path));
        return false;
    }
    f.write(md.toUtf8());
    f.close();
    setStatus(QStringLiteral("Haftalık özet dışa aktarıldı: %1").arg(path));
    return true;
}

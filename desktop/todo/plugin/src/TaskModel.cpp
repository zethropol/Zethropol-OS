#include "TaskModel.h"

#include <QDate>
#include <QProcess>

#include <QDateTime>
#include <QUuid>
#include <algorithm>

namespace zethropol::todo {

namespace {

QString normalizeFilterMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    if (m == QStringLiteral("active") || m == QStringLiteral("completed") || m == QStringLiteral("high")) {
        return m;
    }
    return QStringLiteral("all");
}

QString foldTurkish(const QString &input)
{
    QString out;
    out.reserve(input.size());
    for (const QChar ch : input) {
        if (ch == QChar(0x0130) || ch == QChar(0x0049) || ch == QChar(0x0131)) {
            out.append(QLatin1Char('i'));
        } else {
            out.append(ch.toLower());
        }
    }
    return out;
}

} // namespace

TaskModel::TaskModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_store(QString())
{
    reload();
}

TaskModel::TaskModel(const QString &storageFilePath, QObject *parent)
    : QAbstractListModel(parent)
    , m_store(storageFilePath)
{
    reload();
}

int TaskModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_visibleIndices.size();
}

QVariant TaskModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleIndices.size()) {
        return {};
    }

    const int taskIdx = m_visibleIndices.at(index.row());
    if (taskIdx < 0 || taskIdx >= m_tasks.size()) {
        return {};
    }

    const TaskItem &item = m_tasks.at(taskIdx);
    switch (role) {
    case IdRole:
        return item.id;
    case TitleRole:
        return item.title;
    case NotesRole:
        return item.notes;
    case PriorityRole:
        return priorityToString(item.priority);
    case PriorityLabelRole:
        return priorityLabelTr(item.priority);
    case PriorityRankRole:
        return static_cast<int>(item.priority);
    case DueDateRole:
        return item.dueDate;
    case TagRole:
        return item.tag;
    case CompletedRole:
        return item.completed;
    case CreatedAtRole:
        return item.createdAt;
    case UpdatedAtRole:
        return item.updatedAt;
    default:
        return {};
    }
}

QHash<int, QByteArray> TaskModel::roleNames() const
{
    return {
        {IdRole, "taskId"},
        {TitleRole, "title"},
        {NotesRole, "notes"},
        {PriorityRole, "priority"},
        {PriorityLabelRole, "priorityLabel"},
        {PriorityRankRole, "priorityRank"},
        {DueDateRole, "dueDate"},
        {TagRole, "tag"},
        {CompletedRole, "completed"},
        {CreatedAtRole, "createdAt"},
        {UpdatedAtRole, "updatedAt"}
    };
}

QString TaskModel::storagePath() const
{
    return m_store.storageFilePath();
}

void TaskModel::setStoragePath(const QString &path)
{
    const QString prev = m_store.storageFilePath();
    m_store.setStorageFilePath(path);
    if (m_store.storageFilePath() == prev) {
        return;
    }
    emit storagePathChanged();
    reload();
}

QString TaskModel::filterMode() const
{
    return m_filterMode;
}

void TaskModel::setFilterMode(const QString &mode)
{
    const QString normalized = normalizeFilterMode(mode);
    if (m_filterMode == normalized) {
        return;
    }
    m_filterMode = normalized;
    rebuildVisibleIndices();
    emit filterModeChanged();
    emit countsChanged();
}

QString TaskModel::searchQuery() const
{
    return m_searchQuery;
}

void TaskModel::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    rebuildVisibleIndices();
    emit searchQueryChanged();
    emit countsChanged();
}

int TaskModel::totalCount() const
{
    return m_tasks.size();
}

int TaskModel::activeCount() const
{
    int count = 0;
    for (const TaskItem &item : m_tasks) {
        if (!item.completed) {
            ++count;
        }
    }
    return count;
}

int TaskModel::completedCount() const
{
    int count = 0;
    for (const TaskItem &item : m_tasks) {
        if (item.completed) {
            ++count;
        }
    }
    return count;
}

int TaskModel::highPriorityCount() const
{
    int count = 0;
    for (const TaskItem &item : m_tasks) {
        if (item.priority == TaskPriority::High && !item.completed) {
            ++count;
        }
    }
    return count;
}

int TaskModel::filteredCount() const
{
    return m_visibleIndices.size();
}

QString TaskModel::lastError() const
{
    return m_lastError;
}

QString TaskModel::addTask(const QString &title,
                           const QString &notes,
                           const QString &priority,
                           const QString &dueDate,
                           const QString &tag)
{
    const QString trimmedTitle = title.trimmed();
    if (trimmedTitle.isEmpty()) {
        setLastError(QStringLiteral("Görev başlığı boş bırakılamaz."));
        return {};
    }

    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    TaskItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.title = trimmedTitle;
    item.notes = notes.trimmed();
    item.priority = priorityFromString(priority);
    item.dueDate = dueDate.trimmed();
    item.tag = tag.trimmed();
    item.completed = false;
    item.createdAt = now;
    item.updatedAt = now;

    m_tasks.prepend(item);
    if (!persist()) {
        m_tasks.removeFirst();
        return {};
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit tasksModified();
    return item.id;
}

bool TaskModel::updateTask(const QString &id,
                           const QString &title,
                           const QString &notes,
                           const QString &priority,
                           const QString &dueDate,
                           const QString &tag)
{
    const int idx = findTaskIndexById(id);
    if (idx < 0) {
        setLastError(QStringLiteral("Güncellenecek görev bulunamadı."));
        return false;
    }

    const QString trimmedTitle = title.trimmed();
    if (trimmedTitle.isEmpty()) {
        setLastError(QStringLiteral("Görev başlığı boş bırakılamaz."));
        return false;
    }

    const TaskItem backup = m_tasks.at(idx);
    TaskItem &item = m_tasks[idx];
    item.title = trimmedTitle;
    item.notes = notes.trimmed();
    item.priority = priorityFromString(priority);
    item.dueDate = dueDate.trimmed();
    item.tag = tag.trimmed();
    item.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    if (!persist()) {
        m_tasks[idx] = backup;
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit tasksModified();
    return true;
}

bool TaskModel::toggleTaskCompleted(const QString &id)
{
    const int idx = findTaskIndexById(id);
    if (idx < 0) {
        return false;
    }
    return setTaskCompleted(id, !m_tasks.at(idx).completed);
}

bool TaskModel::setTaskCompleted(const QString &id, bool completed)
{
    const int idx = findTaskIndexById(id);
    if (idx < 0) {
        return false;
    }
    if (m_tasks.at(idx).completed == completed) {
        return true;
    }

    const TaskItem backup = m_tasks.at(idx);
    m_tasks[idx].completed = completed;
    m_tasks[idx].updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    if (!persist()) {
        m_tasks[idx] = backup;
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit tasksModified();
    return true;
}

bool TaskModel::deleteTask(const QString &id)
{
    const int idx = findTaskIndexById(id);
    if (idx < 0) {
        return false;
    }

    const TaskItem backup = m_tasks.at(idx);
    m_tasks.removeAt(idx);
    if (!persist()) {
        m_tasks.insert(idx, backup);
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit tasksModified();
    return true;
}

int TaskModel::clearCompleted()
{
    QVector<TaskItem> remaining;
    remaining.reserve(m_tasks.size());
    int removed = 0;

    for (const TaskItem &item : m_tasks) {
        if (item.completed) {
            ++removed;
        } else {
            remaining.push_back(item);
        }
    }

    if (removed == 0) {
        return 0;
    }

    const QVector<TaskItem> backup = m_tasks;
    m_tasks = remaining;
    if (!persist()) {
        m_tasks = backup;
        return 0;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit tasksModified();
    return removed;
}

QVariantMap TaskModel::getTask(const QString &id) const
{
    const int idx = findTaskIndexById(id);
    if (idx < 0) {
        return {};
    }
    const TaskItem &item = m_tasks.at(idx);
    return {
        {QStringLiteral("taskId"), item.id},
        {QStringLiteral("title"), item.title},
        {QStringLiteral("notes"), item.notes},
        {QStringLiteral("priority"), priorityToString(item.priority)},
        {QStringLiteral("priorityLabel"), priorityLabelTr(item.priority)},
        {QStringLiteral("dueDate"), item.dueDate},
        {QStringLiteral("tag"), item.tag},
        {QStringLiteral("completed"), item.completed},
        {QStringLiteral("createdAt"), item.createdAt},
        {QStringLiteral("updatedAt"), item.updatedAt}
    };
}

bool TaskModel::reload()
{
    QVector<TaskItem> loaded;
    QString err;
    const bool ok = m_store.load(loaded, &err);
    setLastError(err);
    if (!ok) {
        m_tasks.clear();
        rebuildVisibleIndices();
        emit countsChanged();
        return false;
    }

    m_tasks = std::move(loaded);
    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

QString TaskModel::buildDueNotificationSummary(const QString &todayIso) const
{
    const QString today = todayIso.trimmed().isEmpty()
        ? QDate::currentDate().toString(Qt::ISODate)
        : todayIso.trimmed();
    QStringList dueTitles;
    for (const TaskItem &item : m_tasks) {
        if (item.completed) {
            continue;
        }
        const QString d = item.dueDate.trimmed();
        if (!d.isEmpty() && d <= today) {
            dueTitles.append(item.title);
        }
    }
    if (dueTitles.isEmpty()) {
        return QString();
    }
    return QStringLiteral("Vadesi gelen görevler (%1): %2")
        .arg(dueTitles.size())
        .arg(dueTitles.join(QStringLiteral(", ")));
}

bool TaskModel::notifyDueTasks() const
{
    const QString summary = buildDueNotificationSummary();
    if (summary.isEmpty()) {
        return false;
    }
    return QProcess::startDetached(
        QStringLiteral("notify-send"),
        {QStringLiteral("-a"), QStringLiteral("Zethropol Yapılacaklar"),
         QStringLiteral("-u"), QStringLiteral("normal"),
         QStringLiteral("Görev Hatırlatıcısı"), summary});
}

void TaskModel::rebuildVisibleIndices()
{
    beginResetModel();
    m_visibleIndices.clear();
    m_visibleIndices.reserve(m_tasks.size());

    for (int i = 0; i < m_tasks.size(); ++i) {
        if (matchesFilter(m_tasks.at(i))) {
            m_visibleIndices.push_back(i);
        }
    }

    std::stable_sort(m_visibleIndices.begin(), m_visibleIndices.end(), [this](int a, int b) {
        const TaskItem &ta = m_tasks.at(a);
        const TaskItem &tb = m_tasks.at(b);
        if (ta.completed != tb.completed) {
            return !ta.completed;
        }
        if (ta.priority != tb.priority) {
            return static_cast<int>(ta.priority) > static_cast<int>(tb.priority);
        }
        return a < b;
    });

    endResetModel();
}

bool TaskModel::matchesFilter(const TaskItem &item) const
{
    if (m_filterMode == QStringLiteral("active") && item.completed) {
        return false;
    }
    if (m_filterMode == QStringLiteral("completed") && !item.completed) {
        return false;
    }
    if (m_filterMode == QStringLiteral("high") && item.priority != TaskPriority::High) {
        return false;
    }

    const QString query = foldTurkish(m_searchQuery.trimmed());
    if (query.isEmpty()) {
        return true;
    }

    return foldTurkish(item.title).contains(query)
        || foldTurkish(item.notes).contains(query)
        || foldTurkish(item.tag).contains(query)
        || foldTurkish(item.dueDate).contains(query);
}

bool TaskModel::persist()
{
    QString err;
    const bool ok = m_store.save(m_tasks, &err);
    setLastError(err);
    return ok;
}

int TaskModel::findTaskIndexById(const QString &id) const
{
    for (int i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

void TaskModel::setLastError(const QString &error)
{
    if (m_lastError == error) {
        return;
    }
    m_lastError = error;
    emit lastErrorChanged();
}

} // namespace zethropol::todo

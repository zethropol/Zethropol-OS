#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

namespace zethropol::todo {

enum class TaskPriority {
    Low = 0,
    Normal = 1,
    High = 2
};

struct TaskItem {
    QString id;
    QString title;
    QString notes;
    TaskPriority priority = TaskPriority::Normal;
    QString dueDate;
    QString tag;
    bool completed = false;
    QString createdAt;
    QString updatedAt;
};

QString priorityToString(TaskPriority priority);
TaskPriority priorityFromString(const QString &value);
QString priorityLabelTr(TaskPriority priority);

class TaskStore {
public:
    explicit TaskStore(const QString &storageFilePath = QString());

    QString storageFilePath() const;
    void setStorageFilePath(const QString &storageFilePath);

    bool load(QVector<TaskItem> &outTasks, QString *errorOut = nullptr) const;
    bool save(const QVector<TaskItem> &tasks, QString *errorOut = nullptr) const;

    static QString defaultStorageFilePath();

private:
    QString m_storageFilePath;
};

} // namespace zethropol::todo

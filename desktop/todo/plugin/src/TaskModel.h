#pragma once

#include "TaskStore.h"

#include <QAbstractListModel>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace zethropol::todo {

class TaskModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString storagePath READ storagePath WRITE setStoragePath NOTIFY storagePathChanged)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterModeChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countsChanged)
    Q_PROPERTY(int completedCount READ completedCount NOTIFY countsChanged)
    Q_PROPERTY(int highPriorityCount READ highPriorityCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        NotesRole,
        PriorityRole,
        PriorityLabelRole,
        PriorityRankRole,
        DueDateRole,
        TagRole,
        CompletedRole,
        CreatedAtRole,
        UpdatedAtRole
    };

    explicit TaskModel(QObject *parent = nullptr);
    explicit TaskModel(const QString &storageFilePath, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString storagePath() const;
    void setStoragePath(const QString &path);

    QString filterMode() const;
    void setFilterMode(const QString &mode);

    QString searchQuery() const;
    void setSearchQuery(const QString &query);

    int totalCount() const;
    int activeCount() const;
    int completedCount() const;
    int highPriorityCount() const;
    int filteredCount() const;
    QString lastError() const;

    Q_INVOKABLE QString addTask(const QString &title,
                                const QString &notes = QString(),
                                const QString &priority = QStringLiteral("normal"),
                                const QString &dueDate = QString(),
                                const QString &tag = QString());

    Q_INVOKABLE bool updateTask(const QString &id,
                                const QString &title,
                                const QString &notes,
                                const QString &priority,
                                const QString &dueDate,
                                const QString &tag);

    Q_INVOKABLE bool toggleTaskCompleted(const QString &id);
    Q_INVOKABLE bool setTaskCompleted(const QString &id, bool completed);
    Q_INVOKABLE bool deleteTask(const QString &id);
    Q_INVOKABLE int clearCompleted();
    Q_INVOKABLE QVariantMap getTask(const QString &id) const;
    Q_INVOKABLE bool reload();
    Q_INVOKABLE QString buildDueNotificationSummary(const QString &todayIso = QString()) const;
    Q_INVOKABLE bool notifyDueTasks() const;

signals:
    void storagePathChanged();
    void filterModeChanged();
    void searchQueryChanged();
    void countsChanged();
    void lastErrorChanged();
    void tasksModified();

private:
    void rebuildVisibleIndices();
    bool matchesFilter(const TaskItem &item) const;
    bool persist();
    int findTaskIndexById(const QString &id) const;
    void setLastError(const QString &error);

    TaskStore m_store;
    QVector<TaskItem> m_tasks;
    QVector<int> m_visibleIndices;
    QString m_filterMode = QStringLiteral("all");
    QString m_searchQuery;
    QString m_lastError;
};

} // namespace zethropol::todo

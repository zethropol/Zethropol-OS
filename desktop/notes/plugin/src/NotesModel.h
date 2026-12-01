#pragma once

#include "NotesStore.h"

#include <QAbstractListModel>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace zethropol::notes {

class NotesModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString storagePath READ storagePath WRITE setStoragePath NOTIFY storagePathChanged)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterModeChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(QString selectedNoteId READ selectedNoteId WRITE setSelectedNoteId NOTIFY selectedNoteIdChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int pinnedCount READ pinnedCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastSavedAt READ lastSavedAt NOTIFY lastSavedAtChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        ContentRole,
        PreviewRole,
        TagRole,
        PinnedRole,
        CreatedAtRole,
        UpdatedAtRole
    };

    explicit NotesModel(QObject *parent = nullptr);
    explicit NotesModel(const QString &storageFilePath, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString storagePath() const;
    void setStoragePath(const QString &path);

    QString filterMode() const;
    void setFilterMode(const QString &mode);

    QString searchQuery() const;
    void setSearchQuery(const QString &query);

    QString selectedNoteId() const;
    void setSelectedNoteId(const QString &id);

    int totalCount() const;
    int pinnedCount() const;
    int filteredCount() const;
    QString lastError() const;
    QString lastSavedAt() const;

    Q_INVOKABLE QString addNote(const QString &title,
                                const QString &content = QString(),
                                bool pinned = false,
                                const QString &tag = QString());

    Q_INVOKABLE bool updateNote(const QString &id,
                                const QString &title,
                                const QString &content,
                                const QString &tag = QString());

    Q_INVOKABLE bool togglePinned(const QString &id);
    Q_INVOKABLE bool setPinned(const QString &id, bool pinned);
    Q_INVOKABLE bool deleteNote(const QString &id);
    Q_INVOKABLE QVariantMap getNote(const QString &id) const;
    Q_INVOKABLE bool reload();

signals:
    void storagePathChanged();
    void filterModeChanged();
    void searchQueryChanged();
    void selectedNoteIdChanged();
    void countsChanged();
    void lastErrorChanged();
    void lastSavedAtChanged();
    void notesModified();

private:
    void rebuildVisibleIndices();
    bool matchesFilter(const NoteItem &item) const;
    bool persist();
    int findNoteIndexById(const QString &id) const;
    void setLastError(const QString &error);
    void ensureValidSelection();

    NotesStore m_store;
    QVector<NoteItem> m_notes;
    QVector<int> m_visibleIndices;
    QString m_filterMode = QStringLiteral("all");
    QString m_searchQuery;
    QString m_selectedNoteId;
    QString m_lastError;
    QString m_lastSavedAt;
};

} // namespace zethropol::notes

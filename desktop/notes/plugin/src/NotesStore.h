#pragma once

#include <QString>
#include <QVector>

namespace zethropol::notes {

struct NoteItem {
    QString id;
    QString title;
    QString content;
    QString tag;
    bool pinned = false;
    QString createdAt;
    QString updatedAt;
};

class NotesStore {
public:
    explicit NotesStore(const QString &storageFilePath = QString());

    QString storageFilePath() const;
    void setStorageFilePath(const QString &storageFilePath);

    bool load(QVector<NoteItem> &outNotes, QString *errorOut = nullptr) const;
    bool save(const QVector<NoteItem> &notes, QString *errorOut = nullptr) const;

    static QString defaultStorageFilePath();

private:
    QString m_storageFilePath;
};

} // namespace zethropol::notes

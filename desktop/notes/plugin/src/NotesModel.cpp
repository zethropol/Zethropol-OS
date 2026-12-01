#include "NotesModel.h"

#include <QDateTime>
#include <QUuid>
#include <algorithm>

namespace zethropol::notes {

namespace {

QString normalizeFilterMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    if (m == QStringLiteral("pinned")) {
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

QString makePreview(const QString &content)
{
    QString single = content;
    single.replace(QLatin1Char('\n'), QLatin1Char(' '));
    single = single.simplified();
    if (single.size() > 90) {
        return single.left(87) + QStringLiteral("...");
    }
    return single;
}

} // namespace

NotesModel::NotesModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_store(QString())
{
    reload();
}

NotesModel::NotesModel(const QString &storageFilePath, QObject *parent)
    : QAbstractListModel(parent)
    , m_store(storageFilePath)
{
    reload();
}

int NotesModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_visibleIndices.size();
}

QVariant NotesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleIndices.size()) {
        return {};
    }

    const int noteIdx = m_visibleIndices.at(index.row());
    if (noteIdx < 0 || noteIdx >= m_notes.size()) {
        return {};
    }

    const NoteItem &item = m_notes.at(noteIdx);
    switch (role) {
    case IdRole:
        return item.id;
    case TitleRole:
        return item.title;
    case ContentRole:
        return item.content;
    case PreviewRole:
        return makePreview(item.content);
    case TagRole:
        return item.tag;
    case PinnedRole:
        return item.pinned;
    case CreatedAtRole:
        return item.createdAt;
    case UpdatedAtRole:
        return item.updatedAt;
    default:
        return {};
    }
}

QHash<int, QByteArray> NotesModel::roleNames() const
{
    return {
        {IdRole, "noteId"},
        {TitleRole, "title"},
        {ContentRole, "content"},
        {PreviewRole, "preview"},
        {TagRole, "tag"},
        {PinnedRole, "pinned"},
        {CreatedAtRole, "createdAt"},
        {UpdatedAtRole, "updatedAt"}
    };
}

QString NotesModel::storagePath() const
{
    return m_store.storageFilePath();
}

void NotesModel::setStoragePath(const QString &path)
{
    const QString prev = m_store.storageFilePath();
    m_store.setStorageFilePath(path);
    if (m_store.storageFilePath() == prev) {
        return;
    }
    emit storagePathChanged();
    reload();
}

QString NotesModel::filterMode() const
{
    return m_filterMode;
}

void NotesModel::setFilterMode(const QString &mode)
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

QString NotesModel::searchQuery() const
{
    return m_searchQuery;
}

void NotesModel::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    rebuildVisibleIndices();
    emit searchQueryChanged();
    emit countsChanged();
}

QString NotesModel::selectedNoteId() const
{
    return m_selectedNoteId;
}

void NotesModel::setSelectedNoteId(const QString &id)
{
    if (m_selectedNoteId == id) {
        return;
    }
    m_selectedNoteId = id;
    emit selectedNoteIdChanged();
}

int NotesModel::totalCount() const
{
    return m_notes.size();
}

int NotesModel::pinnedCount() const
{
    int count = 0;
    for (const NoteItem &item : m_notes) {
        if (item.pinned) {
            ++count;
        }
    }
    return count;
}

int NotesModel::filteredCount() const
{
    return m_visibleIndices.size();
}

QString NotesModel::lastError() const
{
    return m_lastError;
}

QString NotesModel::lastSavedAt() const
{
    return m_lastSavedAt;
}

QString NotesModel::addNote(const QString &title,
                            const QString &content,
                            bool pinned,
                            const QString &tag)
{
    const QString trimmedTitle = title.trimmed();
    const QString trimmedContent = content.trimmed();
    if (trimmedTitle.isEmpty() && trimmedContent.isEmpty()) {
        setLastError(QStringLiteral("Not başlığı veya içeriği boş bırakılamaz."));
        return {};
    }

    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    NoteItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.title = trimmedTitle.isEmpty() ? QStringLiteral("Başlıksız Not") : trimmedTitle;
    item.content = content;
    item.tag = tag.trimmed();
    item.pinned = pinned;
    item.createdAt = now;
    item.updatedAt = now;

    m_notes.prepend(item);
    if (!persist()) {
        m_notes.removeFirst();
        return {};
    }

    rebuildVisibleIndices();
    setSelectedNoteId(item.id);
    emit countsChanged();
    emit notesModified();
    return item.id;
}

bool NotesModel::updateNote(const QString &id,
                            const QString &title,
                            const QString &content,
                            const QString &tag)
{
    const int idx = findNoteIndexById(id);
    if (idx < 0) {
        setLastError(QStringLiteral("Güncellenecek not bulunamadı."));
        return false;
    }

    const QString trimmedTitle = title.trimmed();
    const QString finalTitle = trimmedTitle.isEmpty() ? QStringLiteral("Başlıksız Not") : trimmedTitle;
    const QString finalTag = tag.trimmed();

    const NoteItem &current = m_notes.at(idx);
    if (current.title == finalTitle && current.content == content && current.tag == finalTag) {
        return true;
    }

    const NoteItem backup = current;
    NoteItem &item = m_notes[idx];
    item.title = finalTitle;
    item.content = content;
    item.tag = finalTag;
    item.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);

    if (!persist()) {
        m_notes[idx] = backup;
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit notesModified();
    return true;
}

bool NotesModel::togglePinned(const QString &id)
{
    const int idx = findNoteIndexById(id);
    if (idx < 0) {
        return false;
    }
    return setPinned(id, !m_notes.at(idx).pinned);
}

bool NotesModel::setPinned(const QString &id, bool pinned)
{
    const int idx = findNoteIndexById(id);
    if (idx < 0) {
        return false;
    }
    if (m_notes.at(idx).pinned == pinned) {
        return true;
    }

    const NoteItem backup = m_notes.at(idx);
    m_notes[idx].pinned = pinned;
    m_notes[idx].updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);

    if (!persist()) {
        m_notes[idx] = backup;
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    emit notesModified();
    return true;
}

bool NotesModel::deleteNote(const QString &id)
{
    const int idx = findNoteIndexById(id);
    if (idx < 0) {
        return false;
    }

    const NoteItem backup = m_notes.at(idx);
    m_notes.removeAt(idx);
    if (!persist()) {
        m_notes.insert(idx, backup);
        return false;
    }

    rebuildVisibleIndices();
    if (m_selectedNoteId == id) {
        m_selectedNoteId.clear();
        ensureValidSelection();
        emit selectedNoteIdChanged();
    }
    emit countsChanged();
    emit notesModified();
    return true;
}

QVariantMap NotesModel::getNote(const QString &id) const
{
    const int idx = findNoteIndexById(id);
    if (idx < 0) {
        return {};
    }
    const NoteItem &item = m_notes.at(idx);
    return {
        {QStringLiteral("noteId"), item.id},
        {QStringLiteral("title"), item.title},
        {QStringLiteral("content"), item.content},
        {QStringLiteral("tag"), item.tag},
        {QStringLiteral("pinned"), item.pinned},
        {QStringLiteral("createdAt"), item.createdAt},
        {QStringLiteral("updatedAt"), item.updatedAt}
    };
}

bool NotesModel::reload()
{
    QVector<NoteItem> loaded;
    QString err;
    const bool ok = m_store.load(loaded, &err);
    setLastError(err);
    if (!ok) {
        return false;
    }

    m_notes = std::move(loaded);
    rebuildVisibleIndices();
    ensureValidSelection();
    emit countsChanged();
    return true;
}

void NotesModel::rebuildVisibleIndices()
{
    beginResetModel();
    m_visibleIndices.clear();
    m_visibleIndices.reserve(m_notes.size());

    for (int i = 0; i < m_notes.size(); ++i) {
        if (matchesFilter(m_notes.at(i))) {
            m_visibleIndices.push_back(i);
        }
    }

    // Pinned notes always stay on top, then newest updatedAt first
    std::stable_sort(m_visibleIndices.begin(), m_visibleIndices.end(), [this](int a, int b) {
        const NoteItem &na = m_notes.at(a);
        const NoteItem &nb = m_notes.at(b);
        if (na.pinned != nb.pinned) {
            return na.pinned;
        }
        if (na.updatedAt != nb.updatedAt) {
            return na.updatedAt > nb.updatedAt;
        }
        return a < b;
    });

    endResetModel();
}

bool NotesModel::matchesFilter(const NoteItem &item) const
{
    if (m_filterMode == QStringLiteral("pinned") && !item.pinned) {
        return false;
    }

    const QString query = foldTurkish(m_searchQuery.trimmed());
    if (query.isEmpty()) {
        return true;
    }

    return foldTurkish(item.title).contains(query)
        || foldTurkish(item.content).contains(query)
        || foldTurkish(item.tag).contains(query);
}

bool NotesModel::persist()
{
    QString err;
    const bool ok = m_store.save(m_notes, &err);
    setLastError(err);
    if (ok) {
        m_lastSavedAt = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
        emit lastSavedAtChanged();
    }
    return ok;
}

int NotesModel::findNoteIndexById(const QString &id) const
{
    for (int i = 0; i < m_notes.size(); ++i) {
        if (m_notes.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

void NotesModel::setLastError(const QString &error)
{
    if (m_lastError == error) {
        return;
    }
    m_lastError = error;
    emit lastErrorChanged();
}

void NotesModel::ensureValidSelection()
{
    if (!m_selectedNoteId.isEmpty() && findNoteIndexById(m_selectedNoteId) >= 0) {
        return;
    }
    const QString nextId = !m_visibleIndices.isEmpty()
        ? m_notes.at(m_visibleIndices.first()).id
        : (!m_notes.isEmpty() ? m_notes.first().id : QString());
    if (m_selectedNoteId != nextId) {
        m_selectedNoteId = nextId;
        emit selectedNoteIdChanged();
    }
}

} // namespace zethropol::notes

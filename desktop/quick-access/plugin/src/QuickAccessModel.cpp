#include "QuickAccessModel.h"

#include <QDesktopServices>
#include <QUuid>
#include <algorithm>

namespace zethropol::quickaccess {

namespace {

QString normalizeFilterMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    if (m == QStringLiteral("folder")
        || m == QStringLiteral("file")
        || m == QStringLiteral("link")
        || m == QStringLiteral("pinned")) {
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

QuickAccessModel::QuickAccessModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_store(QString())
{
    reload();
}

QuickAccessModel::QuickAccessModel(const QString &storageFilePath,
                                   const QString &homeOverride,
                                   bool dryRunOpen,
                                   QObject *parent)
    : QAbstractListModel(parent)
    , m_store(storageFilePath)
    , m_homeOverride(homeOverride)
    , m_dryRunOpen(dryRunOpen)
{
    reload();
}

int QuickAccessModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_visibleIndices.size();
}

QVariant QuickAccessModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleIndices.size()) {
        return {};
    }

    const int itemIdx = m_visibleIndices.at(index.row());
    if (itemIdx < 0 || itemIdx >= m_items.size()) {
        return {};
    }

    const QuickAccessItem &item = m_items.at(itemIdx);
    switch (role) {
    case IdRole:
        return item.id;
    case NameRole:
        return item.name;
    case TargetRole:
        return item.target;
    case KindRole:
        return kindToString(item.kind);
    case KindLabelRole:
        return kindLabelTr(item.kind);
    case PinnedRole:
        return item.pinned;
    case IsDefaultRole:
        return item.isDefault;
    case ExistsRole:
        return targetExistsOnDisk(item, m_homeOverride);
    default:
        return {};
    }
}

QHash<int, QByteArray> QuickAccessModel::roleNames() const
{
    return {
        {IdRole, "itemId"},
        {NameRole, "name"},
        {TargetRole, "target"},
        {KindRole, "kind"},
        {KindLabelRole, "kindLabel"},
        {PinnedRole, "pinned"},
        {IsDefaultRole, "isDefault"},
        {ExistsRole, "targetExists"}
    };
}

QString QuickAccessModel::storagePath() const
{
    return m_store.storageFilePath();
}

void QuickAccessModel::setStoragePath(const QString &path)
{
    const QString prev = m_store.storageFilePath();
    m_store.setStorageFilePath(path);
    if (m_store.storageFilePath() == prev) {
        return;
    }
    emit storagePathChanged();
    reload();
}

QString QuickAccessModel::homeOverride() const
{
    return m_homeOverride;
}

void QuickAccessModel::setHomeOverride(const QString &path)
{
    if (m_homeOverride == path) {
        return;
    }
    m_homeOverride = path;
    emit homeOverrideChanged();
    reload();
}

bool QuickAccessModel::dryRunOpen() const
{
    return m_dryRunOpen;
}

void QuickAccessModel::setDryRunOpen(bool enabled)
{
    if (m_dryRunOpen == enabled) {
        return;
    }
    m_dryRunOpen = enabled;
    emit dryRunOpenChanged();
}

bool QuickAccessModel::hideMissing() const
{
    return m_hideMissing;
}

void QuickAccessModel::setHideMissing(bool hide)
{
    if (m_hideMissing == hide) {
        return;
    }
    m_hideMissing = hide;
    rebuildVisibleIndices();
    emit hideMissingChanged();
    emit countsChanged();
}

QString QuickAccessModel::filterMode() const
{
    return m_filterMode;
}

void QuickAccessModel::setFilterMode(const QString &mode)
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

QString QuickAccessModel::searchQuery() const
{
    return m_searchQuery;
}

void QuickAccessModel::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    rebuildVisibleIndices();
    emit searchQueryChanged();
    emit countsChanged();
}

int QuickAccessModel::totalCount() const
{
    return m_items.size();
}

int QuickAccessModel::pinnedCount() const
{
    int count = 0;
    for (const QuickAccessItem &item : m_items) {
        if (item.pinned) {
            ++count;
        }
    }
    return count;
}

int QuickAccessModel::filteredCount() const
{
    return m_visibleIndices.size();
}

QString QuickAccessModel::lastError() const
{
    return m_lastError;
}

QString QuickAccessModel::lastOpenedName() const
{
    return m_lastOpenedName;
}

QString QuickAccessModel::lastOpenedUrl() const
{
    return m_lastOpenedUrl;
}

QString QuickAccessModel::addCustomItem(const QString &name,
                                        const QString &target,
                                        const QString &kind,
                                        bool pinned)
{
    const QString trimmedName = name.trimmed();
    const QString trimmedTarget = target.trimmed();
    if (trimmedName.isEmpty() || trimmedTarget.isEmpty()) {
        setLastError(QStringLiteral("Öğe adı ve hedef yol/URL boş bırakılamaz."));
        return {};
    }

    const QString k = kind.trimmed().toLower();
    const AccessItemKind resolvedKind = (k.isEmpty() || k == QStringLiteral("auto"))
        ? detectKindForTarget(trimmedTarget)
        : kindFromString(k);

    const QString finalTarget = (resolvedKind == AccessItemKind::Link)
        ? trimmedTarget
        : expandUserPath(trimmedTarget, m_homeOverride);

    const QUrl url = resolveTargetUrl(finalTarget, resolvedKind, m_homeOverride);
    if (!url.isValid()) {
        setLastError(QStringLiteral("Geçersiz yol veya desteklenmeyen bağlantı şeması."));
        return {};
    }

    QuickAccessItem item;
    item.id = QStringLiteral("custom-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    item.name = trimmedName;
    item.target = finalTarget;
    item.kind = resolvedKind;
    item.pinned = pinned;
    item.isDefault = false;
    item.order = m_items.size();

    const QVector<QuickAccessItem> backup = m_items;
    m_items.push_back(item);
    normalizeOrder();
    if (!persist()) {
        m_items = backup;
        return {};
    }

    rebuildVisibleIndices();
    emit countsChanged();
    return item.id;
}

bool QuickAccessModel::togglePinned(const QString &id)
{
    const int idx = findIndexById(id);
    if (idx < 0) {
        return false;
    }

    const QVector<QuickAccessItem> backup = m_items;
    m_items[idx].pinned = !m_items.at(idx).pinned;
    normalizeOrder();
    if (!persist()) {
        m_items = backup;
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

bool QuickAccessModel::moveItemUp(const QString &id)
{
    const int idx = findIndexById(id);
    if (idx <= 0) {
        return false;
    }
    if (m_items.at(idx).pinned != m_items.at(idx - 1).pinned) {
        return false;
    }

    const QVector<QuickAccessItem> backup = m_items;
    m_items.swapItemsAt(idx, idx - 1);
    normalizeOrder();
    if (!persist()) {
        m_items = backup;
        return false;
    }

    rebuildVisibleIndices();
    return true;
}

bool QuickAccessModel::moveItemDown(const QString &id)
{
    const int idx = findIndexById(id);
    if (idx < 0 || idx + 1 >= m_items.size()) {
        return false;
    }
    if (m_items.at(idx).pinned != m_items.at(idx + 1).pinned) {
        return false;
    }

    const QVector<QuickAccessItem> backup = m_items;
    m_items.swapItemsAt(idx, idx + 1);
    normalizeOrder();
    if (!persist()) {
        m_items = backup;
        return false;
    }

    rebuildVisibleIndices();
    return true;
}

bool QuickAccessModel::removeItem(const QString &id)
{
    const int idx = findIndexById(id);
    if (idx < 0) {
        return false;
    }

    const QVector<QuickAccessItem> backup = m_items;
    m_items.removeAt(idx);
    normalizeOrder();
    if (!persist()) {
        m_items = backup;
        return false;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

int QuickAccessModel::restoreDefaults()
{
    const QVector<QuickAccessItem> defaults = QuickAccessStore::defaultItems(m_homeOverride);
    const QVector<QuickAccessItem> backup = m_items;
    int added = 0;

    for (const QuickAccessItem &def : defaults) {
        if (findIndexById(def.id) < 0) {
            m_items.push_back(def);
            ++added;
        }
    }

    if (added == 0) {
        return 0;
    }

    normalizeOrder();
    if (!persist()) {
        m_items = backup;
        return 0;
    }

    rebuildVisibleIndices();
    emit countsChanged();
    return added;
}

bool QuickAccessModel::openItem(const QString &id)
{
    const int idx = findIndexById(id);
    if (idx < 0) {
        setLastError(QStringLiteral("Açılacak öğe bulunamadı."));
        return false;
    }

    const QuickAccessItem &item = m_items.at(idx);
    const QUrl url = resolveTargetUrl(item.target, item.kind, m_homeOverride);
    if (!url.isValid()) {
        setLastError(QStringLiteral("Geçersiz hedef: %1").arg(item.target));
        return false;
    }

    if (item.kind != AccessItemKind::Link && !targetExistsOnDisk(item, m_homeOverride)) {
        setLastError(QStringLiteral("Hedef diskte bulunamadı: %1").arg(item.target));
        return false;
    }

    if (!m_dryRunOpen) {
        if (!QDesktopServices::openUrl(url)) {
            setLastError(QStringLiteral("Öğe sistem varsayılan uygulamasıyla açılamadı: %1").arg(url.toString()));
            return false;
        }
    }

    setLastError(QString());
    m_lastOpenedName = item.name;
    m_lastOpenedUrl = url.toString();
    emit openStateChanged();
    emit opened(item.id, item.name, m_lastOpenedUrl);
    return true;
}

bool QuickAccessModel::reload()
{
    if (!m_store.hasStorageFile()) {
        m_items = QuickAccessStore::defaultItems(m_homeOverride);
        normalizeOrder();
        setLastError(QString());
        rebuildVisibleIndices();
        emit countsChanged();
        return true;
    }

    QVector<QuickAccessItem> loaded;
    QString err;
    const bool ok = m_store.load(loaded, &err);
    setLastError(err);
    if (!ok) {
        m_items.clear();
        rebuildVisibleIndices();
        emit countsChanged();
        return false;
    }

    m_items = std::move(loaded);
    normalizeOrder();
    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

void QuickAccessModel::rebuildVisibleIndices()
{
    beginResetModel();
    m_visibleIndices.clear();
    m_visibleIndices.reserve(m_items.size());

    for (int i = 0; i < m_items.size(); ++i) {
        if (matchesFilter(m_items.at(i))) {
            m_visibleIndices.push_back(i);
        }
    }
    endResetModel();
}

bool QuickAccessModel::matchesFilter(const QuickAccessItem &item) const
{
    if (m_hideMissing && !targetExistsOnDisk(item, m_homeOverride)) {
        return false;
    }
    if (m_filterMode == QStringLiteral("pinned") && !item.pinned) {
        return false;
    }
    if (m_filterMode == QStringLiteral("folder") && item.kind != AccessItemKind::Folder) {
        return false;
    }
    if (m_filterMode == QStringLiteral("file") && item.kind != AccessItemKind::File) {
        return false;
    }
    if (m_filterMode == QStringLiteral("link") && item.kind != AccessItemKind::Link) {
        return false;
    }

    const QString query = foldTurkish(m_searchQuery.trimmed());
    if (query.isEmpty()) {
        return true;
    }

    return foldTurkish(item.name).contains(query)
        || foldTurkish(item.target).contains(query)
        || foldTurkish(kindLabelTr(item.kind)).contains(query);
}

bool QuickAccessModel::persist()
{
    QString err;
    const bool ok = m_store.save(m_items, &err);
    setLastError(err);
    return ok;
}

int QuickAccessModel::findIndexById(const QString &id) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

void QuickAccessModel::normalizeOrder()
{
    std::stable_sort(m_items.begin(), m_items.end(), [](const QuickAccessItem &a, const QuickAccessItem &b) {
        if (a.pinned != b.pinned) {
            return a.pinned;
        }
        return false;
    });
    for (int i = 0; i < m_items.size(); ++i) {
        m_items[i].order = i;
    }
}

void QuickAccessModel::setLastError(const QString &error)
{
    if (m_lastError == error) {
        return;
    }
    m_lastError = error;
    emit lastErrorChanged();
}

} // namespace zethropol::quickaccess

#include "QuickLaunchModel.h"

#include <QProcess>
#include <QUuid>
#include <algorithm>

namespace zethropol::quicklaunch {

namespace {

QString normalizeViewMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    if (m == QStringLiteral("all")) {
        return m;
    }
    return QStringLiteral("favorites");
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

QuickLaunchModel::QuickLaunchModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_store(QString())
{
    reload();
    rescanApplications();
}

QuickLaunchModel::QuickLaunchModel(const QString &storageFilePath,
                                   const QStringList &desktopDirs,
                                   bool dryRunLaunch,
                                   QObject *parent)
    : QAbstractListModel(parent)
    , m_store(storageFilePath)
    , m_desktopDirs(desktopDirs)
    , m_dryRunLaunch(dryRunLaunch)
{
    reload();
    rescanApplications();
}

int QuickLaunchModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_visibleItems.size();
}

QVariant QuickLaunchModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleItems.size()) {
        return {};
    }

    const LauncherEntry &entry = m_visibleItems.at(index.row());
    switch (role) {
    case IdRole:
        return entry.id;
    case NameRole:
        return entry.name;
    case DescriptionRole:
        return entry.description;
    case ExecRole:
        return entry.exec;
    case IconRole:
        return entry.icon;
    case CategoriesRole:
        return entry.categories;
    case IsCustomRole:
        return entry.isCustom;
    case IsFavoriteRole:
        return isFavorite(entry.id);
    case PinnedRole:
        return entry.pinned;
    default:
        return {};
    }
}

QHash<int, QByteArray> QuickLaunchModel::roleNames() const
{
    return {
        {IdRole, "itemId"},
        {NameRole, "name"},
        {DescriptionRole, "description"},
        {ExecRole, "execCommand"},
        {IconRole, "iconName"},
        {CategoriesRole, "categories"},
        {IsCustomRole, "isCustom"},
        {IsFavoriteRole, "isFavorite"},
        {PinnedRole, "pinned"}
    };
}

QString QuickLaunchModel::storagePath() const
{
    return m_store.storageFilePath();
}

void QuickLaunchModel::setStoragePath(const QString &path)
{
    const QString prev = m_store.storageFilePath();
    m_store.setStorageFilePath(path);
    if (m_store.storageFilePath() == prev) {
        return;
    }
    emit storagePathChanged();
    reload();
}

QStringList QuickLaunchModel::desktopDirs() const
{
    return m_desktopDirs;
}

void QuickLaunchModel::setDesktopDirs(const QStringList &dirs)
{
    if (m_desktopDirs == dirs) {
        return;
    }
    m_desktopDirs = dirs;
    emit desktopDirsChanged();
    rescanApplications();
}

bool QuickLaunchModel::dryRunLaunch() const
{
    return m_dryRunLaunch;
}

void QuickLaunchModel::setDryRunLaunch(bool enabled)
{
    if (m_dryRunLaunch == enabled) {
        return;
    }
    m_dryRunLaunch = enabled;
    emit dryRunLaunchChanged();
}

QString QuickLaunchModel::viewMode() const
{
    return m_viewMode;
}

void QuickLaunchModel::setViewMode(const QString &mode)
{
    const QString normalized = normalizeViewMode(mode);
    if (m_viewMode == normalized) {
        return;
    }
    m_viewMode = normalized;
    rebuildVisibleItems();
    emit viewModeChanged();
    emit countsChanged();
}

QString QuickLaunchModel::searchQuery() const
{
    return m_searchQuery;
}

void QuickLaunchModel::setSearchQuery(const QString &query)
{
    if (m_searchQuery == query) {
        return;
    }
    m_searchQuery = query;
    rebuildVisibleItems();
    emit searchQueryChanged();
    emit countsChanged();
}

int QuickLaunchModel::favoritesCount() const
{
    return m_favorites.size();
}

int QuickLaunchModel::installedCount() const
{
    return m_installed.size();
}

int QuickLaunchModel::filteredCount() const
{
    return m_visibleItems.size();
}

QString QuickLaunchModel::lastError() const
{
    return m_lastError;
}

QString QuickLaunchModel::lastLaunchedName() const
{
    return m_lastLaunchedName;
}

QString QuickLaunchModel::lastLaunchedCommand() const
{
    return m_lastLaunchedCommand;
}

void QuickLaunchModel::rescanApplications()
{
    m_installed = LauncherStore::scanDesktopApplications(m_desktopDirs);
    rebuildVisibleItems();
    emit countsChanged();
}

bool QuickLaunchModel::addFavoriteFromApp(const QString &desktopId)
{
    if (isFavorite(desktopId)) {
        return true;
    }
    const int idx = findInstalledIndex(desktopId);
    if (idx < 0) {
        setLastError(QStringLiteral("Uygulama bulunamadı: %1").arg(desktopId));
        return false;
    }

    LauncherEntry entry = m_installed.at(idx);
    entry.isCustom = false;
    entry.pinned = false;
    entry.order = m_favorites.size();

    m_favorites.push_back(entry);
    normalizeFavoriteOrder();
    if (!persistFavorites()) {
        m_favorites.removeLast();
        return false;
    }

    rebuildVisibleItems();
    emit countsChanged();
    return true;
}

QString QuickLaunchModel::addCustomLauncher(const QString &name,
                                            const QString &execCommand,
                                            const QString &description,
                                            const QString &icon,
                                            bool pinned)
{
    const QString trimmedName = name.trimmed();
    const QString trimmedExec = execCommand.trimmed();
    if (trimmedName.isEmpty() || trimmedExec.isEmpty()) {
        setLastError(QStringLiteral("Başlatıcı adı ve komutu boş bırakılamaz."));
        return {};
    }

    const ParsedCommand parsed = parseExecCommand(trimmedExec);
    if (!parsed.valid) {
        setLastError(QStringLiteral("Geçersiz başlatıcı komutu."));
        return {};
    }

    LauncherEntry entry;
    entry.id = QStringLiteral("custom-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    entry.name = trimmedName;
    entry.description = description.trimmed();
    entry.exec = trimmedExec;
    entry.icon = icon.trimmed().isEmpty() ? QStringLiteral("system-run") : icon.trimmed();
    entry.isCustom = true;
    entry.pinned = pinned;
    entry.order = m_favorites.size();

    const QVector<LauncherEntry> backup = m_favorites;
    m_favorites.push_back(entry);
    normalizeFavoriteOrder();
    if (!persistFavorites()) {
        m_favorites = backup;
        return {};
    }

    rebuildVisibleItems();
    emit countsChanged();
    return entry.id;
}

bool QuickLaunchModel::togglePinned(const QString &id)
{
    const int idx = findFavoriteIndex(id);
    if (idx < 0) {
        return false;
    }

    const QVector<LauncherEntry> backup = m_favorites;
    m_favorites[idx].pinned = !m_favorites.at(idx).pinned;
    normalizeFavoriteOrder();
    if (!persistFavorites()) {
        m_favorites = backup;
        return false;
    }

    rebuildVisibleItems();
    emit countsChanged();
    return true;
}

bool QuickLaunchModel::moveFavoriteUp(const QString &id)
{
    const int idx = findFavoriteIndex(id);
    if (idx <= 0) {
        return false;
    }
    if (m_favorites.at(idx).pinned != m_favorites.at(idx - 1).pinned) {
        return false;
    }

    const QVector<LauncherEntry> backup = m_favorites;
    m_favorites.swapItemsAt(idx, idx - 1);
    normalizeFavoriteOrder();
    if (!persistFavorites()) {
        m_favorites = backup;
        return false;
    }

    rebuildVisibleItems();
    return true;
}

bool QuickLaunchModel::moveFavoriteDown(const QString &id)
{
    const int idx = findFavoriteIndex(id);
    if (idx < 0 || idx + 1 >= m_favorites.size()) {
        return false;
    }
    if (m_favorites.at(idx).pinned != m_favorites.at(idx + 1).pinned) {
        return false;
    }

    const QVector<LauncherEntry> backup = m_favorites;
    m_favorites.swapItemsAt(idx, idx + 1);
    normalizeFavoriteOrder();
    if (!persistFavorites()) {
        m_favorites = backup;
        return false;
    }

    rebuildVisibleItems();
    return true;
}

bool QuickLaunchModel::removeFavorite(const QString &id)
{
    const int idx = findFavoriteIndex(id);
    if (idx < 0) {
        return false;
    }

    const QVector<LauncherEntry> backup = m_favorites;
    m_favorites.removeAt(idx);
    normalizeFavoriteOrder();
    if (!persistFavorites()) {
        m_favorites = backup;
        return false;
    }

    rebuildVisibleItems();
    emit countsChanged();
    return true;
}

bool QuickLaunchModel::launchItem(const QString &id)
{
    LauncherEntry target;
    bool found = false;

    const int favIdx = findFavoriteIndex(id);
    if (favIdx >= 0) {
        target = m_favorites.at(favIdx);
        found = true;
    } else {
        const int appIdx = findInstalledIndex(id);
        if (appIdx >= 0) {
            target = m_installed.at(appIdx);
            found = true;
        }
    }

    if (!found) {
        setLastError(QStringLiteral("Başlatılacak öğe bulunamadı."));
        return false;
    }

    const ParsedCommand parsed = parseExecCommand(target.exec);
    if (!parsed.valid) {
        setLastError(QStringLiteral("Başlatma komutu ayrıştırılamadı: %1").arg(target.exec));
        return false;
    }

    const QString fullCmd = parsed.arguments.isEmpty()
        ? parsed.program
        : (parsed.program + QLatin1Char(' ') + parsed.arguments.join(QLatin1Char(' ')));

    if (!m_dryRunLaunch) {
        qint64 pid = 0;
        const bool started = QProcess::startDetached(parsed.program, parsed.arguments, QString(), &pid);
        if (!started) {
            setLastError(QStringLiteral("Uygulama başlatılamadı: %1").arg(parsed.program));
            return false;
        }
    }

    setLastError(QString());
    m_lastLaunchedName = target.name;
    m_lastLaunchedCommand = fullCmd;
    emit launchStateChanged();
    emit launched(target.id, target.name, fullCmd);
    return true;
}

bool QuickLaunchModel::isFavorite(const QString &id) const
{
    return findFavoriteIndex(id) >= 0;
}

bool QuickLaunchModel::reload()
{
    QVector<LauncherEntry> loaded;
    QString err;
    const bool ok = m_store.loadFavorites(loaded, &err);
    setLastError(err);
    if (!ok) {
        return false;
    }

    m_favorites = std::move(loaded);
    normalizeFavoriteOrder();
    rebuildVisibleItems();
    emit countsChanged();
    return true;
}

void QuickLaunchModel::rebuildVisibleItems()
{
    beginResetModel();
    m_visibleItems.clear();

    const QString trimmedSearch = m_searchQuery.trimmed();
    if (m_viewMode == QStringLiteral("favorites") && trimmedSearch.isEmpty()) {
        m_visibleItems = m_favorites;
    } else if (m_viewMode == QStringLiteral("favorites")) {
        for (const LauncherEntry &entry : m_favorites) {
            if (matchesSearch(entry)) {
                m_visibleItems.push_back(entry);
            }
        }
    } else {
        for (const LauncherEntry &entry : m_installed) {
            if (matchesSearch(entry)) {
                LauncherEntry copy = entry;
                const int favIdx = findFavoriteIndex(entry.id);
                if (favIdx >= 0) {
                    copy.pinned = m_favorites.at(favIdx).pinned;
                }
                m_visibleItems.push_back(copy);
            }
        }
    }

    endResetModel();
}

bool QuickLaunchModel::matchesSearch(const LauncherEntry &entry) const
{
    const QString query = foldTurkish(m_searchQuery.trimmed());
    if (query.isEmpty()) {
        return true;
    }
    return foldTurkish(entry.name).contains(query)
        || foldTurkish(entry.description).contains(query)
        || foldTurkish(entry.categories).contains(query)
        || foldTurkish(entry.exec).contains(query);
}

bool QuickLaunchModel::persistFavorites()
{
    QString err;
    const bool ok = m_store.saveFavorites(m_favorites, &err);
    setLastError(err);
    return ok;
}

int QuickLaunchModel::findFavoriteIndex(const QString &id) const
{
    for (int i = 0; i < m_favorites.size(); ++i) {
        if (m_favorites.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

int QuickLaunchModel::findInstalledIndex(const QString &id) const
{
    for (int i = 0; i < m_installed.size(); ++i) {
        if (m_installed.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

void QuickLaunchModel::normalizeFavoriteOrder()
{
    std::stable_sort(m_favorites.begin(), m_favorites.end(), [](const LauncherEntry &a, const LauncherEntry &b) {
        if (a.pinned != b.pinned) {
            return a.pinned;
        }
        return false;
    });
    for (int i = 0; i < m_favorites.size(); ++i) {
        m_favorites[i].order = i;
    }
}

void QuickLaunchModel::setLastError(const QString &error)
{
    if (m_lastError == error) {
        return;
    }
    m_lastError = error;
    emit lastErrorChanged();
}

} // namespace zethropol::quicklaunch

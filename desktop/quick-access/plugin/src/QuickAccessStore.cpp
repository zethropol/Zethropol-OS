#include "QuickAccessStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace zethropol::quickaccess {

QString kindToString(AccessItemKind kind)
{
    switch (kind) {
    case AccessItemKind::File:
        return QStringLiteral("file");
    case AccessItemKind::Link:
        return QStringLiteral("link");
    case AccessItemKind::Folder:
    default:
        return QStringLiteral("folder");
    }
}

AccessItemKind kindFromString(const QString &value)
{
    const QString v = value.trimmed().toLower();
    if (v == QStringLiteral("file") || v == QStringLiteral("dosya")) {
        return AccessItemKind::File;
    }
    if (v == QStringLiteral("link") || v == QStringLiteral("url") || v == QStringLiteral("bağlantı") || v == QStringLiteral("baglanti")) {
        return AccessItemKind::Link;
    }
    return AccessItemKind::Folder;
}

QString kindLabelTr(AccessItemKind kind)
{
    switch (kind) {
    case AccessItemKind::File:
        return QStringLiteral("Dosya");
    case AccessItemKind::Link:
        return QStringLiteral("Bağlantı");
    case AccessItemKind::Folder:
    default:
        return QStringLiteral("Klasör");
    }
}

AccessItemKind detectKindForTarget(const QString &target)
{
    const QString t = target.trimmed();
    if (t.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)
        || t.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)
        || t.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        return AccessItemKind::Link;
    }
    const QString expanded = expandUserPath(t);
    const QFileInfo fi(expanded);
    if (fi.exists() && fi.isFile()) {
        return AccessItemKind::File;
    }
    if (!fi.exists() && !fi.suffix().isEmpty() && !t.endsWith(QLatin1Char('/'))) {
        return AccessItemKind::File;
    }
    return AccessItemKind::Folder;
}

QString expandUserPath(const QString &target, const QString &homeOverride)
{
    const QString t = target.trimmed();
    const QString home = homeOverride.trimmed().isEmpty() ? QDir::homePath() : homeOverride.trimmed();
    if (t == QStringLiteral("~")) {
        return home;
    }
    if (t.startsWith(QStringLiteral("~/"))) {
        return QDir(home).filePath(t.mid(2));
    }
    return t;
}

QUrl resolveTargetUrl(const QString &target, AccessItemKind kind, const QString &homeOverride)
{
    const QString t = target.trimmed();
    if (t.isEmpty()) {
        return {};
    }

    if (kind == AccessItemKind::Link) {
        QUrl url = QUrl::fromUserInput(t);
        const QString scheme = url.scheme().toLower();
        if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https") || scheme == QStringLiteral("file")) {
            return url;
        }
        return {};
    }

    const QString expanded = expandUserPath(t, homeOverride);
    return QUrl::fromLocalFile(expanded);
}

bool targetExistsOnDisk(const QuickAccessItem &item, const QString &homeOverride)
{
    if (item.kind == AccessItemKind::Link) {
        return resolveTargetUrl(item.target, item.kind, homeOverride).isValid();
    }
    const QString expanded = expandUserPath(item.target, homeOverride);
    const QFileInfo fi(expanded);
    if (!fi.exists()) {
        return false;
    }
    if (item.kind == AccessItemKind::Folder) {
        return fi.isDir();
    }
    return fi.isFile();
}

QString QuickAccessStore::defaultStorageFilePath()
{
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!baseDir.isEmpty()) {
        return QDir(baseDir).filePath(QStringLiteral("zethropol-quick-access/items.json"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-quick-access/items.json"));
}

QVector<QuickAccessItem> QuickAccessStore::defaultItems(const QString &homeOverride)
{
    const bool useOverride = !homeOverride.trimmed().isEmpty();
    const QString home = useOverride ? homeOverride.trimmed() : QDir::homePath();
    QDir homeDir(home);

    auto standardOrSubdir = [&](QStandardPaths::StandardLocation loc, const QString &subName) -> QString {
        if (useOverride) {
            return homeDir.filePath(subName);
        }
        const QString resolved = QStandardPaths::writableLocation(loc);
        return resolved.isEmpty() ? homeDir.filePath(subName) : resolved;
    };

    QVector<QuickAccessItem> list;
    auto pushDir = [&](const QString &id, const QString &name, const QString &path, bool pinned) {
        QuickAccessItem item;
        item.id = id;
        item.name = name;
        item.target = path;
        item.kind = AccessItemKind::Folder;
        item.pinned = pinned;
        item.isDefault = true;
        item.order = list.size();
        list.push_back(item);
    };

    pushDir(QStringLiteral("default-home"), QStringLiteral("Ev Dizini"), home, true);
    pushDir(QStringLiteral("default-zethropol"), QStringLiteral("Zethropol-OS"), homeDir.filePath(QStringLiteral("Zethropol-OS")), true);
    pushDir(QStringLiteral("default-desktop"), QStringLiteral("Masaüstü"), standardOrSubdir(QStandardPaths::DesktopLocation, QStringLiteral("Desktop")), false);
    pushDir(QStringLiteral("default-documents"), QStringLiteral("Belgeler"), standardOrSubdir(QStandardPaths::DocumentsLocation, QStringLiteral("Documents")), false);
    pushDir(QStringLiteral("default-downloads"), QStringLiteral("İndirilenler"), standardOrSubdir(QStandardPaths::DownloadLocation, QStringLiteral("Downloads")), false);
    pushDir(QStringLiteral("default-pictures"), QStringLiteral("Resimler"), standardOrSubdir(QStandardPaths::PicturesLocation, QStringLiteral("Pictures")), false);
    pushDir(QStringLiteral("default-music"), QStringLiteral("Müzik"), standardOrSubdir(QStandardPaths::MusicLocation, QStringLiteral("Music")), false);
    pushDir(QStringLiteral("default-videos"), QStringLiteral("Videolar"), standardOrSubdir(QStandardPaths::MoviesLocation, QStringLiteral("Videos")), false);

    return list;
}

QuickAccessStore::QuickAccessStore(const QString &storageFilePath)
    : m_storageFilePath(storageFilePath.trimmed().isEmpty() ? defaultStorageFilePath() : storageFilePath.trimmed())
{
}

QString QuickAccessStore::storageFilePath() const
{
    return m_storageFilePath;
}

void QuickAccessStore::setStorageFilePath(const QString &storageFilePath)
{
    m_storageFilePath = storageFilePath.trimmed().isEmpty()
        ? defaultStorageFilePath()
        : storageFilePath.trimmed();
}

bool QuickAccessStore::hasStorageFile() const
{
    return QFileInfo::exists(m_storageFilePath);
}

bool QuickAccessStore::load(QVector<QuickAccessItem> &outItems, QString *errorOut) const
{
    outItems.clear();
    if (errorOut) {
        errorOut->clear();
    }

    QFile file(m_storageFilePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Hızlı erişim dosyası okunamadı: %1").arg(file.errorString());
        }
        return false;
    }

    const QByteArray raw = file.readAll();
    file.close();
    if (raw.trimmed().isEmpty()) {
        return true;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Hızlı erişim dosyası geçersiz JSON içeriyor: %1").arg(parseError.errorString());
        }
        return false;
    }

    const QJsonArray arr = doc.object().value(QStringLiteral("items")).toArray();
    outItems.reserve(arr.size());

    int idx = 0;
    for (const QJsonValue &val : arr) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString name = obj.value(QStringLiteral("name")).toString().trimmed();
        const QString target = obj.value(QStringLiteral("target")).toString().trimmed();
        if (name.isEmpty() || target.isEmpty()) {
            continue;
        }

        QuickAccessItem item;
        item.id = obj.value(QStringLiteral("id")).toString().trimmed();
        if (item.id.isEmpty()) {
            item.id = QStringLiteral("item-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        }
        item.name = name;
        item.target = target;
        item.kind = kindFromString(obj.value(QStringLiteral("kind")).toString());
        item.pinned = obj.value(QStringLiteral("pinned")).toBool(false);
        item.isDefault = obj.value(QStringLiteral("isDefault")).toBool(false);
        item.order = obj.value(QStringLiteral("order")).toInt(idx);
        outItems.push_back(item);
        ++idx;
    }

    return true;
}

bool QuickAccessStore::save(const QVector<QuickAccessItem> &items, QString *errorOut) const
{
    if (errorOut) {
        errorOut->clear();
    }

    const QFileInfo fi(m_storageFilePath);
    QDir dir = fi.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        if (errorOut) {
            *errorOut = QStringLiteral("Veri dizini oluşturulamadı: %1").arg(dir.absolutePath());
        }
        return false;
    }

    QJsonArray arr;
    for (int i = 0; i < items.size(); ++i) {
        const QuickAccessItem &item = items.at(i);
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), item.id);
        obj.insert(QStringLiteral("name"), item.name);
        obj.insert(QStringLiteral("target"), item.target);
        obj.insert(QStringLiteral("kind"), kindToString(item.kind));
        obj.insert(QStringLiteral("pinned"), item.pinned);
        obj.insert(QStringLiteral("isDefault"), item.isDefault);
        obj.insert(QStringLiteral("order"), i);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("items"), arr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile saveFile(m_storageFilePath);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Hızlı erişim dosyası açılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (saveFile.write(payload) != payload.size()) {
        saveFile.cancelWriting();
        if (errorOut) {
            *errorOut = QStringLiteral("Hızlı erişim verisi yazılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (!saveFile.commit()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Hızlı erişim dosyası atomik olarak kaydedilemedi: %1").arg(saveFile.errorString());
        }
        return false;
    }

    return true;
}

} // namespace zethropol::quickaccess

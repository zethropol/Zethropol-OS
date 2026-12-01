#pragma once

#include <QString>
#include <QUrl>
#include <QVector>

namespace zethropol::quickaccess {

enum class AccessItemKind {
    Folder = 0,
    File = 1,
    Link = 2
};

struct QuickAccessItem {
    QString id;
    QString name;
    QString target;
    AccessItemKind kind = AccessItemKind::Folder;
    bool pinned = false;
    bool isDefault = false;
    int order = 0;
};

QString kindToString(AccessItemKind kind);
AccessItemKind kindFromString(const QString &value);
QString kindLabelTr(AccessItemKind kind);
AccessItemKind detectKindForTarget(const QString &target);
QString expandUserPath(const QString &target, const QString &homeOverride = QString());
QUrl resolveTargetUrl(const QString &target, AccessItemKind kind, const QString &homeOverride = QString());
bool targetExistsOnDisk(const QuickAccessItem &item, const QString &homeOverride = QString());

class QuickAccessStore {
public:
    explicit QuickAccessStore(const QString &storageFilePath = QString());

    QString storageFilePath() const;
    void setStorageFilePath(const QString &storageFilePath);

    bool hasStorageFile() const;
    bool load(QVector<QuickAccessItem> &outItems, QString *errorOut = nullptr) const;
    bool save(const QVector<QuickAccessItem> &items, QString *errorOut = nullptr) const;

    static QVector<QuickAccessItem> defaultItems(const QString &homeOverride = QString());
    static QString defaultStorageFilePath();

private:
    QString m_storageFilePath;
};

} // namespace zethropol::quickaccess

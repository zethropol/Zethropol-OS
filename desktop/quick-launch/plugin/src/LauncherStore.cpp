#include "LauncherStore.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>
#include <QUuid>
#include <algorithm>

namespace zethropol::quicklaunch {

namespace {

bool isFieldCodeToken(const QString &token)
{
    static const QStringList fieldCodes = {
        QStringLiteral("%f"), QStringLiteral("%F"),
        QStringLiteral("%u"), QStringLiteral("%U"),
        QStringLiteral("%d"), QStringLiteral("%D"),
        QStringLiteral("%n"), QStringLiteral("%N"),
        QStringLiteral("%i"), QStringLiteral("%c"),
        QStringLiteral("%k"), QStringLiteral("%v"),
        QStringLiteral("%m")
    };
    return fieldCodes.contains(token);
}

bool parseDesktopFile(const QString &filePath, LauncherEntry &outEntry)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QTextStream in(&file);
    bool inDesktopEntry = false;
    QString type;
    QString name;
    QString nameTr;
    QString comment;
    QString commentTr;
    QString genericName;
    QString genericNameTr;
    QString exec;
    QString icon;
    QString categories;
    bool noDisplay = false;
    bool hidden = false;

    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            inDesktopEntry = (line == QStringLiteral("[Desktop Entry]"));
            continue;
        }
        if (!inDesktopEntry) {
            continue;
        }

        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) {
            continue;
        }
        const QString key = line.left(eq).trimmed();
        const QString val = line.mid(eq + 1).trimmed();

        if (key == QStringLiteral("Type")) {
            type = val;
        } else if (key == QStringLiteral("Name")) {
            name = val;
        } else if (key == QStringLiteral("Name[tr]") || key == QStringLiteral("Name[tr_TR]")) {
            nameTr = val;
        } else if (key == QStringLiteral("Comment")) {
            comment = val;
        } else if (key == QStringLiteral("Comment[tr]") || key == QStringLiteral("Comment[tr_TR]")) {
            commentTr = val;
        } else if (key == QStringLiteral("GenericName")) {
            genericName = val;
        } else if (key == QStringLiteral("GenericName[tr]") || key == QStringLiteral("GenericName[tr_TR]")) {
            genericNameTr = val;
        } else if (key == QStringLiteral("Exec")) {
            exec = val;
        } else if (key == QStringLiteral("Icon")) {
            icon = val;
        } else if (key == QStringLiteral("Categories")) {
            categories = val;
        } else if (key == QStringLiteral("NoDisplay")) {
            noDisplay = (val.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0);
        } else if (key == QStringLiteral("Hidden")) {
            hidden = (val.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0);
        }
    }

    if (type != QStringLiteral("Application") || noDisplay || hidden) {
        return false;
    }

    const QString finalName = !nameTr.isEmpty() ? nameTr : name;
    if (finalName.isEmpty() || exec.isEmpty()) {
        return false;
    }

    const QFileInfo fi(filePath);
    outEntry.id = fi.fileName();
    outEntry.name = finalName;
    if (!commentTr.isEmpty()) {
        outEntry.description = commentTr;
    } else if (!comment.isEmpty()) {
        outEntry.description = comment;
    } else if (!genericNameTr.isEmpty()) {
        outEntry.description = genericNameTr;
    } else {
        outEntry.description = genericName;
    }
    outEntry.exec = exec;
    outEntry.icon = icon.isEmpty() ? QStringLiteral("application-x-executable") : icon;
    outEntry.categories = categories;
    outEntry.desktopFilePath = filePath;
    outEntry.isCustom = false;
    outEntry.pinned = false;
    outEntry.order = 0;
    return true;
}

} // namespace

ParsedCommand parseExecCommand(const QString &execLine)
{
    ParsedCommand result;
    const QString trimmed = execLine.trimmed();
    if (trimmed.isEmpty()) {
        return result;
    }

    const QStringList rawTokens = QProcess::splitCommand(trimmed);
    QStringList cleaned;
    cleaned.reserve(rawTokens.size());

    for (const QString &tok : rawTokens) {
        if (tok.isEmpty() || isFieldCodeToken(tok)) {
            continue;
        }
        QString copy = tok;
        copy.replace(QStringLiteral("%%"), QStringLiteral("%"));
        cleaned.push_back(copy);
    }

    if (cleaned.isEmpty()) {
        return result;
    }

    result.program = cleaned.first();
    result.arguments = cleaned.mid(1);
    result.valid = !result.program.isEmpty();
    return result;
}

QString LauncherStore::defaultStorageFilePath()
{
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!baseDir.isEmpty()) {
        return QDir(baseDir).filePath(QStringLiteral("zethropol-quick-launch/favorites.json"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-quick-launch/favorites.json"));
}

QStringList LauncherStore::defaultDesktopDirs()
{
    QStringList dirs;
    const QString userApps = QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation);
    if (!userApps.isEmpty()) {
        dirs.push_back(userApps);
    }
    dirs.push_back(QStringLiteral("/usr/local/share/applications"));
    dirs.push_back(QStringLiteral("/usr/share/applications"));
    return dirs;
}

LauncherStore::LauncherStore(const QString &storageFilePath)
    : m_storageFilePath(storageFilePath.trimmed().isEmpty() ? defaultStorageFilePath() : storageFilePath.trimmed())
{
}

QString LauncherStore::storageFilePath() const
{
    return m_storageFilePath;
}

void LauncherStore::setStorageFilePath(const QString &storageFilePath)
{
    m_storageFilePath = storageFilePath.trimmed().isEmpty()
        ? defaultStorageFilePath()
        : storageFilePath.trimmed();
}

bool LauncherStore::loadFavorites(QVector<LauncherEntry> &outFavorites, QString *errorOut) const
{
    outFavorites.clear();
    if (errorOut) {
        errorOut->clear();
    }

    QFile file(m_storageFilePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Favoriler dosyası okunamadı: %1").arg(file.errorString());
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
            *errorOut = QStringLiteral("Favoriler dosyası geçersiz JSON içeriyor: %1").arg(parseError.errorString());
        }
        return false;
    }

    const QJsonArray arr = doc.object().value(QStringLiteral("favorites")).toArray();
    outFavorites.reserve(arr.size());

    int idx = 0;
    for (const QJsonValue &val : arr) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString name = obj.value(QStringLiteral("name")).toString().trimmed();
        const QString exec = obj.value(QStringLiteral("exec")).toString().trimmed();
        if (name.isEmpty() || exec.isEmpty()) {
            continue;
        }

        LauncherEntry entry;
        entry.id = obj.value(QStringLiteral("id")).toString().trimmed();
        if (entry.id.isEmpty()) {
            entry.id = QStringLiteral("custom-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        }
        entry.name = name;
        entry.description = obj.value(QStringLiteral("description")).toString().trimmed();
        entry.exec = exec;
        entry.icon = obj.value(QStringLiteral("icon")).toString().trimmed();
        if (entry.icon.isEmpty()) {
            entry.icon = QStringLiteral("system-run");
        }
        entry.categories = obj.value(QStringLiteral("categories")).toString().trimmed();
        entry.desktopFilePath = obj.value(QStringLiteral("desktopFilePath")).toString().trimmed();
        entry.isCustom = obj.value(QStringLiteral("isCustom")).toBool(false);
        entry.pinned = obj.value(QStringLiteral("pinned")).toBool(false);
        entry.order = obj.value(QStringLiteral("order")).toInt(idx);
        outFavorites.push_back(entry);
        ++idx;
    }

    return true;
}

bool LauncherStore::saveFavorites(const QVector<LauncherEntry> &favorites, QString *errorOut) const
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
    for (int i = 0; i < favorites.size(); ++i) {
        const LauncherEntry &entry = favorites.at(i);
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), entry.id);
        obj.insert(QStringLiteral("name"), entry.name);
        obj.insert(QStringLiteral("description"), entry.description);
        obj.insert(QStringLiteral("exec"), entry.exec);
        obj.insert(QStringLiteral("icon"), entry.icon);
        obj.insert(QStringLiteral("categories"), entry.categories);
        obj.insert(QStringLiteral("desktopFilePath"), entry.desktopFilePath);
        obj.insert(QStringLiteral("isCustom"), entry.isCustom);
        obj.insert(QStringLiteral("pinned"), entry.pinned);
        obj.insert(QStringLiteral("order"), i);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("favorites"), arr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile saveFile(m_storageFilePath);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Favoriler dosyası açılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (saveFile.write(payload) != payload.size()) {
        saveFile.cancelWriting();
        if (errorOut) {
            *errorOut = QStringLiteral("Favori verisi yazılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (!saveFile.commit()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Favoriler dosyası atomik olarak kaydedilemedi: %1").arg(saveFile.errorString());
        }
        return false;
    }

    return true;
}

QVector<LauncherEntry> LauncherStore::scanDesktopApplications(const QStringList &searchDirs)
{
    const QStringList dirs = searchDirs.isEmpty() ? defaultDesktopDirs() : searchDirs;
    QHash<QString, LauncherEntry> seenById;
    QVector<LauncherEntry> results;

    for (const QString &dirPath : dirs) {
        QDir dir(dirPath);
        if (!dir.exists()) {
            continue;
        }
        QDirIterator it(dirPath, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::NoIteratorFlags);
        while (it.hasNext()) {
            const QString filePath = it.next();
            LauncherEntry entry;
            if (!parseDesktopFile(filePath, entry)) {
                continue;
            }
            // Earlier directories (user overrides) take precedence over system directories
            if (!seenById.contains(entry.id)) {
                seenById.insert(entry.id, entry);
                results.push_back(entry);
            }
        }
    }

    std::sort(results.begin(), results.end(), [](const LauncherEntry &a, const LauncherEntry &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });

    return results;
}

} // namespace zethropol::quicklaunch

#include "NotesStore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace zethropol::notes {

QString NotesStore::defaultStorageFilePath()
{
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!baseDir.isEmpty()) {
        return QDir(baseDir).filePath(QStringLiteral("zethropol-notes/notes.json"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-notes/notes.json"));
}

NotesStore::NotesStore(const QString &storageFilePath)
    : m_storageFilePath(storageFilePath.trimmed().isEmpty() ? defaultStorageFilePath() : storageFilePath.trimmed())
{
}

QString NotesStore::storageFilePath() const
{
    return m_storageFilePath;
}

void NotesStore::setStorageFilePath(const QString &storageFilePath)
{
    m_storageFilePath = storageFilePath.trimmed().isEmpty()
        ? defaultStorageFilePath()
        : storageFilePath.trimmed();
}

bool NotesStore::load(QVector<NoteItem> &outNotes, QString *errorOut) const
{
    outNotes.clear();
    if (errorOut) {
        errorOut->clear();
    }

    QFile file(m_storageFilePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Not dosyası okunamadı: %1").arg(file.errorString());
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
            *errorOut = QStringLiteral("Not dosyası geçersiz JSON içeriyor: %1").arg(parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray arr = root.value(QStringLiteral("notes")).toArray();
    outNotes.reserve(arr.size());

    for (const QJsonValue &val : arr) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString title = obj.value(QStringLiteral("title")).toString().trimmed();
        const QString content = obj.value(QStringLiteral("content")).toString();
        if (title.isEmpty() && content.trimmed().isEmpty()) {
            continue;
        }

        NoteItem item;
        item.id = obj.value(QStringLiteral("id")).toString().trimmed();
        if (item.id.isEmpty()) {
            item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        item.title = title.isEmpty() ? QStringLiteral("Başlıksız Not") : title;
        item.content = content;
        item.tag = obj.value(QStringLiteral("tag")).toString().trimmed();
        item.pinned = obj.value(QStringLiteral("pinned")).toBool(false);
        item.createdAt = obj.value(QStringLiteral("createdAt")).toString().trimmed();
        item.updatedAt = obj.value(QStringLiteral("updatedAt")).toString().trimmed();
        if (item.createdAt.isEmpty()) {
            item.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
        }
        if (item.updatedAt.isEmpty()) {
            item.updatedAt = item.createdAt;
        }
        outNotes.push_back(item);
    }

    return true;
}

bool NotesStore::save(const QVector<NoteItem> &notes, QString *errorOut) const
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
    for (const NoteItem &item : notes) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), item.id);
        obj.insert(QStringLiteral("title"), item.title);
        obj.insert(QStringLiteral("content"), item.content);
        obj.insert(QStringLiteral("tag"), item.tag);
        obj.insert(QStringLiteral("pinned"), item.pinned);
        obj.insert(QStringLiteral("createdAt"), item.createdAt);
        obj.insert(QStringLiteral("updatedAt"), item.updatedAt);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("notes"), arr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    // Atomic write via QSaveFile to avoid data loss on crash/power cut
    QSaveFile saveFile(m_storageFilePath);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Not dosyası açılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (saveFile.write(payload) != payload.size()) {
        saveFile.cancelWriting();
        if (errorOut) {
            *errorOut = QStringLiteral("Not verisi yazılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (!saveFile.commit()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Not dosyası atomik olarak kaydedilemedi: %1").arg(saveFile.errorString());
        }
        return false;
    }

    return true;
}

} // namespace zethropol::notes

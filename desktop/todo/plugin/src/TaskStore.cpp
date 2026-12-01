#include "TaskStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

namespace zethropol::todo {

QString priorityToString(TaskPriority priority)
{
    switch (priority) {
    case TaskPriority::Low:
        return QStringLiteral("low");
    case TaskPriority::High:
        return QStringLiteral("high");
    case TaskPriority::Normal:
    default:
        return QStringLiteral("normal");
    }
}

TaskPriority priorityFromString(const QString &value)
{
    const QString normalized = value.trimmed().toLower();
    if (normalized == QStringLiteral("low") || normalized == QStringLiteral("düşük") || normalized == QStringLiteral("dusuk")) {
        return TaskPriority::Low;
    }
    if (normalized == QStringLiteral("high") || normalized == QStringLiteral("yüksek") || normalized == QStringLiteral("yuksek")) {
        return TaskPriority::High;
    }
    return TaskPriority::Normal;
}

QString priorityLabelTr(TaskPriority priority)
{
    switch (priority) {
    case TaskPriority::Low:
        return QStringLiteral("Düşük");
    case TaskPriority::High:
        return QStringLiteral("Yüksek");
    case TaskPriority::Normal:
    default:
        return QStringLiteral("Normal");
    }
}

QString TaskStore::defaultStorageFilePath()
{
    const QString baseDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!baseDir.isEmpty()) {
        return QDir(baseDir).filePath(QStringLiteral("zethropol-todo/tasks.json"));
    }
    return QDir::home().filePath(QStringLiteral(".local/share/zethropol-todo/tasks.json"));
}

TaskStore::TaskStore(const QString &storageFilePath)
    : m_storageFilePath(storageFilePath.trimmed().isEmpty() ? defaultStorageFilePath() : storageFilePath.trimmed())
{
}

QString TaskStore::storageFilePath() const
{
    return m_storageFilePath;
}

void TaskStore::setStorageFilePath(const QString &storageFilePath)
{
    m_storageFilePath = storageFilePath.trimmed().isEmpty()
        ? defaultStorageFilePath()
        : storageFilePath.trimmed();
}

bool TaskStore::load(QVector<TaskItem> &outTasks, QString *errorOut) const
{
    outTasks.clear();
    if (errorOut) {
        errorOut->clear();
    }

    QFile file(m_storageFilePath);
    if (!file.exists()) {
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Görev dosyası okunamadı: %1").arg(file.errorString());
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
            *errorOut = QStringLiteral("Görev dosyası geçersiz JSON içeriyor: %1").arg(parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray arr = root.value(QStringLiteral("tasks")).toArray();
    outTasks.reserve(arr.size());

    for (const QJsonValue &val : arr) {
        if (!val.isObject()) {
            continue;
        }
        const QJsonObject obj = val.toObject();
        const QString title = obj.value(QStringLiteral("title")).toString().trimmed();
        if (title.isEmpty()) {
            continue;
        }

        TaskItem item;
        item.id = obj.value(QStringLiteral("id")).toString().trimmed();
        if (item.id.isEmpty()) {
            item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        }
        item.title = title;
        item.notes = obj.value(QStringLiteral("notes")).toString().trimmed();
        item.priority = priorityFromString(obj.value(QStringLiteral("priority")).toString());
        item.dueDate = obj.value(QStringLiteral("dueDate")).toString().trimmed();
        item.tag = obj.value(QStringLiteral("tag")).toString().trimmed();
        item.completed = obj.value(QStringLiteral("completed")).toBool(false);
        item.createdAt = obj.value(QStringLiteral("createdAt")).toString().trimmed();
        item.updatedAt = obj.value(QStringLiteral("updatedAt")).toString().trimmed();
        if (item.createdAt.isEmpty()) {
            item.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        }
        if (item.updatedAt.isEmpty()) {
            item.updatedAt = item.createdAt;
        }
        outTasks.push_back(item);
    }

    return true;
}

bool TaskStore::save(const QVector<TaskItem> &tasks, QString *errorOut) const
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
    for (const TaskItem &item : tasks) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), item.id);
        obj.insert(QStringLiteral("title"), item.title);
        obj.insert(QStringLiteral("notes"), item.notes);
        obj.insert(QStringLiteral("priority"), priorityToString(item.priority));
        obj.insert(QStringLiteral("dueDate"), item.dueDate);
        obj.insert(QStringLiteral("tag"), item.tag);
        obj.insert(QStringLiteral("completed"), item.completed);
        obj.insert(QStringLiteral("createdAt"), item.createdAt);
        obj.insert(QStringLiteral("updatedAt"), item.updatedAt);
        arr.append(obj);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("tasks"), arr);

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QSaveFile saveFile(m_storageFilePath);
    if (!saveFile.open(QIODevice::WriteOnly)) {
        if (errorOut) {
            *errorOut = QStringLiteral("Görev dosyası açılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (saveFile.write(payload) != payload.size()) {
        saveFile.cancelWriting();
        if (errorOut) {
            *errorOut = QStringLiteral("Görev verisi yazılamadı: %1").arg(saveFile.errorString());
        }
        return false;
    }

    if (!saveFile.commit()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Görev dosyası atomik olarak kaydedilemedi: %1").arg(saveFile.errorString());
        }
        return false;
    }

    return true;
}

} // namespace zethropol::todo

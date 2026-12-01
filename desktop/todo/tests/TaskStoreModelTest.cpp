#include "TaskModel.h"
#include "TaskStore.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::todo;

class TaskStoreModelTest : public QObject {
    Q_OBJECT

private slots:
    void persistenceRoundTripAndAtomicJson()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("nested/tasks.json"));

        {
            TaskModel model(jsonPath);
            QCOMPARE(model.totalCount(), 0);
            QCOMPARE(model.filteredCount(), 0);

            const QString id1 = model.addTask(
                QStringLiteral("Yedekleme planını gözden geçir"),
                QStringLiteral("Snapper ve Btrfs alt hacimlerini kontrol et"),
                QStringLiteral("high"),
                QStringLiteral("2026-12-10"),
                QStringLiteral("Sistem"));
            QVERIFY(!id1.isEmpty());

            const QString id2 = model.addTask(
                QStringLiteral("Market alışverişi"),
                QStringLiteral("Kahve ve süt"),
                QStringLiteral("low"),
                QString(),
                QStringLiteral("Kişisel"));
            QVERIFY(!id2.isEmpty());

            QVERIFY(model.toggleTaskCompleted(id2));
            QCOMPARE(model.totalCount(), 2);
            QCOMPARE(model.activeCount(), 1);
            QCOMPARE(model.completedCount(), 1);
            QCOMPARE(model.highPriorityCount(), 1);
        }

        // Verify valid JSON on disk
        QFile f(jsonPath);
        QVERIFY(f.exists());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        QVERIFY(doc.isObject());
        QCOMPARE(doc.object().value(QStringLiteral("version")).toInt(), 1);

        // Reload in a fresh model instance and verify persistence
        TaskModel reloaded(jsonPath);
        QCOMPARE(reloaded.totalCount(), 2);
        QCOMPARE(reloaded.activeCount(), 1);
        QCOMPARE(reloaded.completedCount(), 1);
        QCOMPARE(reloaded.highPriorityCount(), 1);
        QCOMPARE(reloaded.data(reloaded.index(0), TaskModel::TitleRole).toString(),
                 QStringLiteral("Yedekleme planını gözden geçir"));
        QCOMPARE(reloaded.data(reloaded.index(0), TaskModel::PriorityRole).toString(),
                 QStringLiteral("high"));
        QCOMPARE(reloaded.data(reloaded.index(0), TaskModel::DueDateRole).toString(),
                 QStringLiteral("2026-12-10"));
        QCOMPARE(reloaded.data(reloaded.index(0), TaskModel::TagRole).toString(),
                 QStringLiteral("Sistem"));
        QCOMPARE(reloaded.data(reloaded.index(1), TaskModel::CompletedRole).toBool(), true);
    }

    void filteringSearchingUpdatingAndClearing()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("tasks.json"));

        TaskModel model(jsonPath);
        const QString idA = model.addTask(QStringLiteral("İstanbul sunucu güncellemesi"),
                                          QStringLiteral("Güvenlik yamalarını uygula"),
                                          QStringLiteral("high"),
                                          QStringLiteral("2026-12-05"),
                                          QStringLiteral("İş"));
        const QString idB = model.addTask(QStringLiteral("Belgeleri düzenle"),
                                          QStringLiteral("README güncelle"),
                                          QStringLiteral("normal"),
                                          QString(),
                                          QStringLiteral("Doküman"));
        const QString idC = model.addTask(QStringLiteral("Eski logları temizle"),
                                          QString(),
                                          QStringLiteral("low"),
                                          QString(),
                                          QStringLiteral("Bakım"));

        QVERIFY(model.toggleTaskCompleted(idC));
        QCOMPARE(model.totalCount(), 3);
        QCOMPARE(model.activeCount(), 2);
        QCOMPARE(model.completedCount(), 1);

        // Filter: active
        model.setFilterMode(QStringLiteral("active"));
        QCOMPARE(model.filteredCount(), 2);

        // Filter: completed
        model.setFilterMode(QStringLiteral("completed"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), TaskModel::IdRole).toString(), idC);

        // Filter: high
        model.setFilterMode(QStringLiteral("high"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), TaskModel::IdRole).toString(), idA);

        // Turkish case-insensitive search (İ / i)
        model.setFilterMode(QStringLiteral("all"));
        model.setSearchQuery(QStringLiteral("istanbul"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), TaskModel::IdRole).toString(), idA);

        // Search by tag
        model.setSearchQuery(QStringLiteral("doküman"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), TaskModel::IdRole).toString(), idB);
        model.setSearchQuery(QString());

        // Update task
        QVERIFY(model.updateTask(idB,
                                 QStringLiteral("Belgeleri ve kılavuzları düzenle"),
                                 QStringLiteral("Yeni not"),
                                 QStringLiteral("high"),
                                 QStringLiteral("2026-12-20"),
                                 QStringLiteral("Önemli")));
        const QVariantMap updated = model.getTask(idB);
        QCOMPARE(updated.value(QStringLiteral("title")).toString(),
                 QStringLiteral("Belgeleri ve kılavuzları düzenle"));
        QCOMPARE(updated.value(QStringLiteral("priority")).toString(), QStringLiteral("high"));
        QCOMPARE(model.highPriorityCount(), 2);

        // Empty title rejected
        QVERIFY(model.addTask(QStringLiteral("   ")).isEmpty());
        QVERIFY(!model.lastError().isEmpty());

        // Clear completed
        const int cleared = model.clearCompleted();
        QCOMPARE(cleared, 1);
        QCOMPARE(model.completedCount(), 0);
        QCOMPARE(model.totalCount(), 2);

        // Delete remaining task
        QVERIFY(model.deleteTask(idA));
        QCOMPARE(model.totalCount(), 1);
    }

    void handlesCorruptJsonGracefully()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("corrupt.json"));

        QFile f(jsonPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{not valid json");
        f.close();

        TaskModel model(jsonPath);
        QCOMPARE(model.totalCount(), 0);
        QVERIFY(!model.lastError().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TaskStoreModelTest)
#include "TaskStoreModelTest.moc"

#include "QuickAccessModel.h"
#include "QuickAccessStore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::quickaccess;

class QuickAccessCoreTest : public QObject {
    Q_OBJECT

private slots:
    void defaultDirectoriesCustomItemsPersistenceAndFiltering()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString fakeHome = tempDir.filePath(QStringLiteral("home"));
        QVERIFY(QDir().mkpath(fakeHome + QStringLiteral("/Zethropol-OS")));
        QVERIFY(QDir().mkpath(fakeHome + QStringLiteral("/Documents")));
        QVERIFY(QDir().mkpath(fakeHome + QStringLiteral("/Downloads")));

        const QString sampleFile = fakeHome + QStringLiteral("/Documents/not.txt");
        {
            QFile f(sampleFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("merhaba");
        }

        const QString jsonPath = tempDir.filePath(QStringLiteral("nested/items.json"));

        QString linkId;
        QString fileId;
        {
            QuickAccessModel model(jsonPath, fakeHome, true);
            // 8 default user directories (Ev Dizini, Zethropol-OS, Masaüstü, Belgeler, İndirilenler, Resimler, Müzik, Videolar)
            QCOMPARE(model.totalCount(), 8);
            QCOMPARE(model.pinnedCount(), 2);

            // Missing paths can be hidden cleanly
            model.setHideMissing(true);
            QCOMPARE(model.filteredCount(), 4); // home, Zethropol-OS, Documents, Downloads exist
            model.setHideMissing(false);
            QCOMPARE(model.filteredCount(), 8);

            // Add custom web link (pinned) and custom file
            linkId = model.addCustomItem(QStringLiteral("Zethropol Portal"),
                                         QStringLiteral("https://zethropol.org"),
                                         QStringLiteral("auto"),
                                         true);
            QVERIFY(!linkId.isEmpty());

            fileId = model.addCustomItem(QStringLiteral("İstanbul Not Dosyası"),
                                         QStringLiteral("~/Documents/not.txt"),
                                         QStringLiteral("auto"),
                                         false);
            QVERIFY(!fileId.isEmpty());

            QCOMPARE(model.totalCount(), 10);
            QCOMPARE(model.pinnedCount(), 3);

            // Filter by kind: link
            model.setFilterMode(QStringLiteral("link"));
            QCOMPARE(model.filteredCount(), 1);
            QCOMPARE(model.data(model.index(0), QuickAccessModel::IdRole).toString(), linkId);

            // Filter by kind: file
            model.setFilterMode(QStringLiteral("file"));
            QCOMPARE(model.filteredCount(), 1);
            QCOMPARE(model.data(model.index(0), QuickAccessModel::IdRole).toString(), fileId);
            QCOMPARE(model.data(model.index(0), QuickAccessModel::ExistsRole).toBool(), true);

            // Turkish case-insensitive search
            model.setFilterMode(QStringLiteral("all"));
            model.setSearchQuery(QStringLiteral("istanbul"));
            QCOMPARE(model.filteredCount(), 1);
            QCOMPARE(model.data(model.index(0), QuickAccessModel::IdRole).toString(), fileId);
            model.setSearchQuery(QString());

            // Dry-run open verifies URL resolution and signal
            QSignalSpy openSpy(&model, &QuickAccessModel::opened);
            QVERIFY(model.openItem(linkId));
            QCOMPARE(openSpy.count(), 1);
            QCOMPARE(model.lastOpenedUrl(), QStringLiteral("https://zethropol.org"));

            QVERIFY(model.openItem(fileId));
            QCOMPARE(openSpy.count(), 2);
            QVERIFY(model.lastOpenedUrl().startsWith(QStringLiteral("file://")));

            // Reorder pinned item up
            QVERIFY(model.moveItemUp(linkId));
        }

        // Verify valid JSON file on disk
        QFile f(jsonPath);
        QVERIFY(f.exists());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        QVERIFY(doc.isObject());
        QCOMPARE(doc.object().value(QStringLiteral("version")).toInt(), 1);

        // Reload in fresh model instance
        QuickAccessModel reloaded(jsonPath, fakeHome, true);
        QCOMPARE(reloaded.totalCount(), 10);
        QCOMPARE(reloaded.pinnedCount(), 3);

        // Remove item and verify count
        QVERIFY(reloaded.removeItem(fileId));
        QCOMPARE(reloaded.totalCount(), 9);
    }

    void handlesCorruptJsonGracefully()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("corrupt.json"));

        QFile f(jsonPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{corrupt");
        f.close();

        QuickAccessModel model(jsonPath, tempDir.path(), true);
        QCOMPARE(model.totalCount(), 0);
        QVERIFY(!model.lastError().isEmpty());
    }
};

QTEST_GUILESS_MAIN(QuickAccessCoreTest)
#include "QuickAccessCoreTest.moc"

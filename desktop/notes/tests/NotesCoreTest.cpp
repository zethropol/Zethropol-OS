#include "NotesModel.h"
#include "NotesStore.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::notes;

class NotesCoreTest : public QObject {
    Q_OBJECT

private slots:
    void atomicJsonPersistenceAndReload()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("nested/notes.json"));

        QString id1;
        QString id2;
        {
            NotesModel model(jsonPath);
            QCOMPARE(model.totalCount(), 0);

            id1 = model.addNote(QStringLiteral("Toplantı Notları"),
                                QStringLiteral("Zethropol OS sürüm takvimi gözden geçirilecek."),
                                false,
                                QStringLiteral("İş"));
            QVERIFY(!id1.isEmpty());

            id2 = model.addNote(QStringLiteral("Sabitlenecek Bilgi"),
                                QStringLiteral("SSH anahtar parmak izleri"),
                                true,
                                QStringLiteral("Güvenlik"));
            QVERIFY(!id2.isEmpty());

            QCOMPARE(model.totalCount(), 2);
            QCOMPARE(model.pinnedCount(), 1);
            // Pinned note must always be sorted first
            QCOMPARE(model.data(model.index(0), NotesModel::IdRole).toString(), id2);
            QCOMPARE(model.data(model.index(0), NotesModel::PinnedRole).toBool(), true);
        }

        // Verify valid JSON file on disk
        QFile f(jsonPath);
        QVERIFY(f.exists());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        QVERIFY(doc.isObject());
        QCOMPARE(doc.object().value(QStringLiteral("version")).toInt(), 1);

        // Reload in a fresh model instance
        NotesModel reloaded(jsonPath);
        QCOMPARE(reloaded.totalCount(), 2);
        QCOMPARE(reloaded.pinnedCount(), 1);
        QCOMPARE(reloaded.data(reloaded.index(0), NotesModel::IdRole).toString(), id2);
        QCOMPARE(reloaded.data(reloaded.index(0), NotesModel::TitleRole).toString(),
                 QStringLiteral("Sabitlenecek Bilgi"));
        QCOMPARE(reloaded.data(reloaded.index(1), NotesModel::IdRole).toString(), id1);
    }

    void updatePinFilterSearchAndDelete()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("notes.json"));

        NotesModel model(jsonPath);
        const QString idA = model.addNote(QStringLiteral("İstanbul Dağıtım Planı"),
                                          QStringLiteral("Paket deposu doğrulaması"),
                                          false,
                                          QStringLiteral("Sürüm"));
        const QString idB = model.addNote(QStringLiteral("Kısa Hatırlatma"),
                                          QStringLiteral("Alışveriş listesi"),
                                          false,
                                          QStringLiteral("Kişisel"));

        // Pin idA -> moves to top
        QVERIFY(model.togglePinned(idA));
        QCOMPARE(model.pinnedCount(), 1);
        QCOMPARE(model.data(model.index(0), NotesModel::IdRole).toString(), idA);

        // Filter pinned
        model.setFilterMode(QStringLiteral("pinned"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), NotesModel::IdRole).toString(), idA);

        // Turkish case-insensitive search
        model.setFilterMode(QStringLiteral("all"));
        model.setSearchQuery(QStringLiteral("istanbul"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), NotesModel::IdRole).toString(), idA);

        // Search by tag
        model.setSearchQuery(QStringLiteral("kişisel"));
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), NotesModel::IdRole).toString(), idB);
        model.setSearchQuery(QString());

        // Update note content (auto-save path)
        QVERIFY(model.updateNote(idB,
                                 QStringLiteral("Güncel Hatırlatma"),
                                 QStringLiteral("Yeni içerik satırı"),
                                 QStringLiteral("Güncel")));
        const QVariantMap updated = model.getNote(idB);
        QCOMPARE(updated.value(QStringLiteral("title")).toString(), QStringLiteral("Güncel Hatırlatma"));
        QCOMPARE(updated.value(QStringLiteral("content")).toString(), QStringLiteral("Yeni içerik satırı"));
        QCOMPARE(updated.value(QStringLiteral("tag")).toString(), QStringLiteral("Güncel"));

        // Reject completely empty note
        QVERIFY(model.addNote(QStringLiteral("   "), QStringLiteral("   ")).isEmpty());
        QVERIFY(!model.lastError().isEmpty());

        // Delete note
        QVERIFY(model.deleteNote(idA));
        QCOMPARE(model.totalCount(), 1);
        QCOMPARE(model.pinnedCount(), 0);
    }

    void handlesCorruptJsonGracefully()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("corrupt.json"));

        QFile f(jsonPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{broken json");
        f.close();

        NotesModel model(jsonPath);
        QCOMPARE(model.totalCount(), 0);
        QVERIFY(!model.lastError().isEmpty());
    }
};

QTEST_GUILESS_MAIN(NotesCoreTest)
#include "NotesCoreTest.moc"

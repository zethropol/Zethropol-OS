#include "ReadSpaceEngine.h"

#include <QTemporaryDir>
#include <QtTest>

class ReadSpaceCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testBooksProgressSeriesAndLoanTracking()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ReadSpaceEngine engine(dir.path());
        const QString b1 = engine.addBook(QStringLiteral("Dune"), QStringLiteral("Frank Herbert"),
                                          QStringLiteral("Bilim Kurgu"), 712, QStringLiteral("reading"),
                                          QStringLiteral("Dune"), 1, 1965, QStringLiteral("uzay, ekoloji"), QStringLiteral("Bilim Kurgu Rafı"));
        QVERIFY(!b1.isEmpty());
        QCOMPARE(engine.readingBooks().size(), 1);

        QVERIFY(engine.advancePages(b1, 100));
        QCOMPARE(engine.readingBooks().first().toMap().value(QStringLiteral("currentPage")).toInt(), 100);
        QCOMPARE(engine.stats().value(QStringLiteral("todayPages")).toInt(), 100);
        QVERIFY(engine.stats().value(QStringLiteral("streakDays")).toInt() >= 1);

        // Loan tracking
        QVERIFY(engine.lendBook(b1, QStringLiteral("Ahmet Yılmaz"), QStringLiteral("2 haftalığına")));
        QCOMPARE(engine.loanedBooks().size(), 1);
        QCOMPARE(engine.loanedBooks().first().toMap().value(QStringLiteral("loanedTo")).toString(), QStringLiteral("Ahmet Yılmaz"));
        QVERIFY(engine.returnBook(b1));
        QCOMPARE(engine.loanedBooks().size(), 0);

        // Complete book + review
        QVERIFY(engine.updateProgress(b1, 712));
        QCOMPARE(engine.readingBooks().size(), 0);
        QVERIFY(engine.reviewBook(b1, 5, 5, 5, 5, QStringLiteral("Başyapıt")));

        // Series recommendation should prioritize Dune Mesihi
        const QVariantList recs = engine.recommendations();
        QVERIFY(!recs.isEmpty());
        QCOMPARE(recs.first().toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Dune Mesihi"));
    }

    void testQuotesReadingDnaAndOpenLibraryParser()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        ReadSpaceEngine engine(dir.path());
        const QString bId = engine.addBook(QStringLiteral("1984"), QStringLiteral("George Orwell"),
                                           QStringLiteral("Distopya"), 352, QStringLiteral("finished"),
                                           QString(), 0, 1949, QStringLiteral("özgürlük, toplum"));
        QVERIFY(engine.reviewBook(bId, 5, 5, 5, 5, QStringLiteral("Sarsıcı")));
        QVERIFY(engine.toggleFavorite(bId));

        const QString qId = engine.addQuote(bId, 42, QStringLiteral("Savaş barıştır, özgürlük köleliktir."), QStringLiteral("distopya"));
        QVERIFY(!qId.isEmpty());
        QCOMPARE(engine.quotes().size(), 1);
        QVERIFY(engine.readingDna().value(QStringLiteral("topGenres")).toString().contains(QStringLiteral("Distopya")));

        const QByteArray sampleJson = R"({
            "docs": [
                {"title": "Animal Farm", "author_name": ["George Orwell"], "number_of_pages_median": 144, "first_publish_year": 1945, "subject": ["Political satire"]}
            ]
        })";
        const QVariantList parsed = ReadSpaceEngine::parseOpenLibraryResponse(sampleJson);
        QCOMPARE(parsed.size(), 1);
        QCOMPARE(parsed.first().toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Animal Farm"));
        QCOMPARE(parsed.first().toMap().value(QStringLiteral("author")).toString(), QStringLiteral("George Orwell"));

        // Edit existing book in-place and verify quotes sync
        QVERIFY(engine.updateBook(bId, QStringLiteral("Bin Dokuz Yüz Seksen Dört"), QStringLiteral("G. Orwell"),
                                  QStringLiteral("Klasik"), 360, 360, QStringLiteral("finished"),
                                  QString(), 0, 1949, QStringLiteral("distopya"), QStringLiteral("Başucu Rafı")));
        const QVariantMap updated = engine.libraryBooks().first().toMap();
        QCOMPARE(updated.value(QStringLiteral("title")).toString(), QStringLiteral("Bin Dokuz Yüz Seksen Dört"));
        QCOMPARE(updated.value(QStringLiteral("shelfName")).toString(), QStringLiteral("Başucu Rafı"));
        QCOMPARE(engine.quotes().first().toMap().value(QStringLiteral("bookTitle")).toString(), QStringLiteral("Bin Dokuz Yüz Seksen Dört"));
    }
};

QTEST_MAIN(ReadSpaceCoreTest)
#include "ReadSpaceCoreTest.moc"

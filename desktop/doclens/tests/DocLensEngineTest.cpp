#include "DocLensEngine.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class DocLensEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void detectsFieldsTablesAndExportsAllFormats()
    {
        DocLensEngine engine;
        const QString sample = QStringLiteral(
            "FATURA TARİHİ: 25.12.2026\n"
            "İletişim: destek@zethropol.org | +90 555 123 45 67\n"
            "IBAN: TR33 0006 1005 1978 6457 8413 26\n"
            "TOPLAM TUTAR: 1.450,00 TL\n"
            "\n"
            "Ürün          Adet    Fiyat\n"
            "Sunucu Lisans  2      725,00 TL\n");

        engine.analyzeText(sample);

        QVERIFY(engine.detectedFields().size() >= 5);
        QVERIFY(engine.detectedTableRows().size() >= 2);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        const QString txtPath = dir.filePath(QStringLiteral("out.txt"));
        const QString mdPath = dir.filePath(QStringLiteral("out.md"));
        const QString jsonPath = dir.filePath(QStringLiteral("out.json"));
        const QString csvPath = dir.filePath(QStringLiteral("out.csv"));

        QVERIFY(engine.exportAs(QStringLiteral("txt"), txtPath));
        QVERIFY(engine.exportAs(QStringLiteral("md"), mdPath));
        QVERIFY(engine.exportAs(QStringLiteral("json"), jsonPath));
        QVERIFY(engine.exportAs(QStringLiteral("csv"), csvPath));

        QFile jf(jsonPath);
        QVERIFY(jf.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(jf.readAll());
        QVERIFY(doc.isObject());
        QVERIFY(doc.object().value(QStringLiteral("fields")).toArray().size() >= 5);
    }

    void processesFolderBatchIntoJson()
    {
        QTemporaryDir inDir;
        QTemporaryDir outDir;
        QVERIFY(inDir.isValid());
        QVERIFY(outDir.isValid());

        QFile f1(inDir.filePath(QStringLiteral("belge1.txt")));
        QVERIFY(f1.open(QIODevice::WriteOnly));
        f1.write("Tarih: 25.12.2026\nTutar: 500,00 TL\n");
        f1.close();

        QFile f2(inDir.filePath(QStringLiteral("belge2.md")));
        QVERIFY(f2.open(QIODevice::WriteOnly));
        f2.write("E-posta: bilgi@zethropol.org\n");
        f2.close();

        DocLensEngine engine;
        const int count = engine.processFolderBatch(inDir.path(), outDir.path(), QStringLiteral("json"));
        QCOMPARE(count, 2);
        QVERIFY(QFile::exists(outDir.filePath(QStringLiteral("belge1.json"))));
        QVERIFY(QFile::exists(outDir.filePath(QStringLiteral("belge2.json"))));
    }
};

QTEST_MAIN(DocLensEngineTest)
#include "DocLensEngineTest.moc"

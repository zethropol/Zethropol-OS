#include "ScentLabEngine.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class ScentLabCoreTest : public QObject
{
    Q_OBJECT

private slots:
    void testScentDnaBlacklistDiscoveryAndOccasionStylist()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        QString pid;
        {
            ScentLabEngine eng(dir.path());
            pid = eng.addPerfume(QStringLiteral("Terre d'Hermès"),
                                 QStringLiteral("Hermès"),
                                 QStringLiteral("EDT"),
                                 QStringLiteral("Odunsu"),
                                 QStringLiteral("Portakal, Greyfurt"),
                                 QStringLiteral("Biber, Sardunya"),
                                 QStringLiteral("Vetiver, Sedir"),
                                 QStringLiteral("İlkbahar / Sonbahar"),
                                 8,
                                 QStringLiteral("Orta"),
                                 QStringLiteral("Orta / Designer"),
                                 9.5,
                                 QStringLiteral("İmza ofis kokusu"));
            QVERIFY(!pid.isEmpty());
            QVERIFY(eng.wearToday(pid));

            // Blacklist "vanilya, oud" -> no discovery recommendation may contain vanilya or oud!
            eng.setDislikedNotes(QStringLiteral("vanilya, oud"));
            const QVariantList recs = eng.discoveryRecommendations();
            QVERIFY(!recs.isEmpty());
            for (const QVariant &v : recs) {
                const QVariantMap m = v.toMap();
                const QString all = (m.value(QStringLiteral("topNotes")).toString()
                                     + QStringLiteral(", ") + m.value(QStringLiteral("heartNotes")).toString()
                                     + QStringLiteral(", ") + m.value(QStringLiteral("baseNotes")).toString()).toLower();
                QVERIFY(!all.contains(QStringLiteral("vanilya")));
                QVERIFY(!all.contains(QStringLiteral("oud")));
            }

            // Occasion + Dress Code stylist returns both own collection match and tailored discovery
            const QVariantMap styled = eng.recommendForOccasion(
                QStringLiteral("Resmi Davet / Düğün / Gala"),
                QStringLiteral("Takım Elbise / Smokin / Abiye"),
                QStringLiteral("Sonbahar / Kış"),
                QStringLiteral("Fark Edilen & Dengeli"));
            QVERIFY(!styled.value(QStringLiteral("ownMatch")).toMap().value(QStringLiteral("name")).toString().isEmpty());
            QVERIFY(!styled.value(QStringLiteral("ownMatch")).toMap().value(QStringLiteral("sprayAdvice")).toString().isEmpty());
            QVERIFY(!styled.value(QStringLiteral("discoveryMatch")).toMap().value(QStringLiteral("name")).toString().isEmpty());

            // Test list & HTML export
            QVERIFY(eng.addToTestList(QStringLiteral("Nishane Hacivat"), QStringLiteral("Nishane"), QStringLiteral("Davet için")));
            QCOMPARE(eng.testList().size(), 1);

            const QString htmlPath = QDir(dir.path()).filePath(QStringLiteral("scentlab.html"));
            QVERIFY(eng.exportCollectionHtml(htmlPath));
            QFile f(htmlPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("Terre d'Hermès")));
        }

        // Reload and verify atomic persistence
        ScentLabEngine reloaded(dir.path());
        QCOMPARE(reloaded.dislikedNotes(), QStringLiteral("vanilya, oud"));
        QCOMPARE(reloaded.testList().size(), 1);
        QVERIFY(reloaded.scentDna().value(QStringLiteral("topFamilies")).toString().contains(QStringLiteral("Odunsu")));
    }
};

QTEST_MAIN(ScentLabCoreTest)
#include "ScentLabCoreTest.moc"

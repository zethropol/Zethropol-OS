#include "BirthdayStore.h"

#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QtTest>

using namespace zethropol::birthday;

class BirthdayTest : public QObject
{
    Q_OBJECT

private slots:
    void testDateValidation();
    void testCrudAndPersistence();
    void testDuplicatePrevention();
    void testSingleAndMultiColorRule();
    void testLeapYearAndCalendarGrid();
    void testTurkishLabels();
    void testQmlFullRepresentationAndResize();
    void testQmlConfigGeneral();
};

void BirthdayTest::testDateValidation()
{
    QVERIFY(BirthdayStore::isValidDayMonth(1, 1));
    QVERIFY(BirthdayStore::isValidDayMonth(31, 1));
    QVERIFY(BirthdayStore::isValidDayMonth(28, 2));
    QVERIFY(BirthdayStore::isValidDayMonth(29, 2)); // 29 Şubat desteklenir
    QVERIFY(!BirthdayStore::isValidDayMonth(30, 2));
    QVERIFY(!BirthdayStore::isValidDayMonth(31, 4));
    QVERIFY(!BirthdayStore::isValidDayMonth(31, 6));
    QVERIFY(!BirthdayStore::isValidDayMonth(31, 9));
    QVERIFY(!BirthdayStore::isValidDayMonth(31, 11));
    QVERIFY(BirthdayStore::isValidDayMonth(31, 12));
    QVERIFY(!BirthdayStore::isValidDayMonth(0, 5));
    QVERIFY(!BirthdayStore::isValidDayMonth(15, 0));
    QVERIFY(!BirthdayStore::isValidDayMonth(15, 13));
}

void BirthdayTest::testCrudAndPersistence()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    {
        BirthdayStore store;
        store.setStorageDirectoryOverride(tempDir.path());
        QCOMPARE(store.recordCount(), 0);

        const QString id1 = store.addBirthday(QStringLiteral("Ayşe"), QStringLiteral("Yılmaz"), 14, 5, QStringLiteral("family"));
        QVERIFY(!id1.isEmpty());
        QCOMPARE(store.recordCount(), 1);

        const QString id2 = store.addBirthday(QStringLiteral("Can"), QStringLiteral("Demir"), 29, 2, QStringLiteral("friend"));
        QVERIFY(!id2.isEmpty());
        QCOMPARE(store.recordCount(), 2);

        // Update record
        QVERIFY(store.updateBirthday(id1, QStringLiteral("Ayşe"), QStringLiteral("Kaya"), 15, 5, QStringLiteral("other")));
        const QVariantList may15 = store.birthdaysOn(5, 15);
        QCOMPARE(may15.size(), 1);
        QCOMPARE(may15.first().toMap().value(QStringLiteral("lastName")).toString(), QStringLiteral("Kaya"));
        QCOMPARE(may15.first().toMap().value(QStringLiteral("category")).toString(), QStringLiteral("other"));
        QCOMPARE(store.birthdaysOn(5, 14).size(), 0);

        // Invalid update rejected
        QVERIFY(!store.updateBirthday(id1, QStringLiteral("Ayşe"), QStringLiteral("Kaya"), 31, 4, QStringLiteral("other")));
    }

    // Reload from disk in a fresh instance
    {
        BirthdayStore reloaded;
        reloaded.setStorageDirectoryOverride(tempDir.path());
        QCOMPARE(reloaded.recordCount(), 2);
        QCOMPARE(reloaded.birthdaysOn(5, 15).size(), 1);
        QCOMPARE(reloaded.birthdaysOn(2, 29).size(), 1);

        const QString idToDelete = reloaded.birthdaysOn(5, 15).first().toMap().value(QStringLiteral("id")).toString();
        QVERIFY(reloaded.removeBirthday(idToDelete));
        QCOMPARE(reloaded.recordCount(), 1);
        QCOMPARE(reloaded.birthdaysOn(5, 15).size(), 0);
    }

    // Verify deletion persisted
    {
        BirthdayStore afterDelete;
        afterDelete.setStorageDirectoryOverride(tempDir.path());
        QCOMPARE(afterDelete.recordCount(), 1);
        QCOMPARE(afterDelete.birthdaysOn(2, 29).size(), 1);
    }
}

void BirthdayTest::testDuplicatePrevention()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    BirthdayStore store;
    store.setStorageDirectoryOverride(tempDir.path());

    const QString id1 = store.addBirthday(QStringLiteral("Deniz"), QStringLiteral("Aydın"), 10, 8, QStringLiteral("family"));
    QVERIFY(!id1.isEmpty());

    // Exact duplicate (case-insensitive) must be rejected
    const QString dup = store.addBirthday(QStringLiteral("deniz"), QStringLiteral("aydın"), 10, 8, QStringLiteral("friend"));
    QVERIFY(dup.isEmpty());
    QVERIFY(!store.lastError().isEmpty());
    QCOMPARE(store.recordCount(), 1);

    // Different person on same date is allowed
    const QString id2 = store.addBirthday(QStringLiteral("Ege"), QStringLiteral("Aydın"), 10, 8, QStringLiteral("friend"));
    QVERIFY(!id2.isEmpty());
    QCOMPARE(store.recordCount(), 2);
}

void BirthdayTest::testSingleAndMultiColorRule()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    BirthdayStore store;
    store.setStorageDirectoryOverride(tempDir.path());

    // Empty date -> empty marker color
    QVERIFY(store.markerColorForDate(3, 12).isEmpty());

    // Single birthday -> category color
    store.addBirthday(QStringLiteral("Ali"), QStringLiteral("Koç"), 12, 3, QStringLiteral("family"));
    QCOMPARE(store.markerColorForDate(3, 12), store.familyColor());

    store.addBirthday(QStringLiteral("Veli"), QStringLiteral("Öz"), 13, 3, QStringLiteral("friend"));
    QCOMPARE(store.markerColorForDate(3, 13), store.friendColor());

    store.addBirthday(QStringLiteral("Zeynep"), QStringLiteral("Ak"), 14, 3, QStringLiteral("other"));
    QCOMPARE(store.markerColorForDate(3, 14), store.otherColor());

    // Add second birthday on 12 March -> fixed shared multiBirthdayColor regardless of category
    store.addBirthday(QStringLiteral("Mert"), QStringLiteral("Şahin"), 12, 3, QStringLiteral("other"));
    QCOMPARE(store.markerColorForDate(3, 12), store.multiBirthdayColor());

    // Add third birthday on 12 March -> still the exact same single shared color
    store.addBirthday(QStringLiteral("Selin"), QStringLiteral("Yıldız"), 12, 3, QStringLiteral("friend"));
    QCOMPARE(store.markerColorForDate(3, 12), store.multiBirthdayColor());

    // Verify grid cell reflects single marker color and accurate count
    const QVariantList grid = store.buildMonthGrid(2026, 3, true);
    QVERIFY(grid.size() == 35 || grid.size() == 42);
    bool found12 = false;
    for (const QVariant &v : grid) {
        const QVariantMap cell = v.toMap();
        if (cell.value(QStringLiteral("inCurrentMonth")).toBool() && cell.value(QStringLiteral("day")).toInt() == 12) {
            found12 = true;
            QCOMPARE(cell.value(QStringLiteral("count")).toInt(), 3);
            QCOMPARE(cell.value(QStringLiteral("markerColor")).toString(), store.multiBirthdayColor());
        }
    }
    QVERIFY(found12);
}

void BirthdayTest::testLeapYearAndCalendarGrid()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    BirthdayStore store;
    store.setStorageDirectoryOverride(tempDir.path());
    store.addBirthday(QStringLiteral("Şubat"), QStringLiteral("Bebeği"), 29, 2, QStringLiteral("family"));

    // Leap year 2024: Feb 29 has the birthday
    const QVariantList grid2024 = store.buildMonthGrid(2024, 2, true);
    QVERIFY(grid2024.size() == 35 || grid2024.size() == 42);
    bool foundFeb29 = false;
    for (const QVariant &v : grid2024) {
        const QVariantMap cell = v.toMap();
        if (cell.value(QStringLiteral("inCurrentMonth")).toBool() && cell.value(QStringLiteral("day")).toInt() == 29) {
            foundFeb29 = true;
            QCOMPARE(cell.value(QStringLiteral("count")).toInt(), 1);
            QCOMPARE(cell.value(QStringLiteral("markerColor")).toString(), store.familyColor());
        }
    }
    QVERIFY(foundFeb29);

    // Non-leap year 2026: Feb 29 birthday surfaces on Feb 28
    const QVariantList grid2026 = store.buildMonthGrid(2026, 2, true);
    QVERIFY(grid2026.size() == 35 || grid2026.size() == 42);
    bool foundFeb28 = false;
    for (const QVariant &v : grid2026) {
        const QVariantMap cell = v.toMap();
        if (cell.value(QStringLiteral("inCurrentMonth")).toBool() && cell.value(QStringLiteral("day")).toInt() == 28) {
            foundFeb28 = true;
            QCOMPARE(cell.value(QStringLiteral("count")).toInt(), 1);
            QCOMPARE(cell.value(QStringLiteral("markerColor")).toString(), store.familyColor());
        }
    }
    QVERIFY(foundFeb28);

    // Week start Sunday vs Monday produces different leading offset
    const QVariantList monGrid = store.buildMonthGrid(2026, 5, true);  // May 1, 2026 is Friday
    const QVariantList sunGrid = store.buildMonthGrid(2026, 5, false);
    QCOMPARE(monGrid.at(4).toMap().value(QStringLiteral("day")).toInt(), 1);
    QCOMPARE(sunGrid.at(5).toMap().value(QStringLiteral("day")).toInt(), 1);
}

void BirthdayTest::testTurkishLabels()
{
    QCOMPARE(BirthdayStore::monthNameTr(1), QStringLiteral("Ocak"));
    QCOMPARE(BirthdayStore::monthNameTr(2), QStringLiteral("Şubat"));
    QCOMPARE(BirthdayStore::monthNameTr(8), QStringLiteral("Ağustos"));
    QCOMPARE(BirthdayStore::monthNameTr(12), QStringLiteral("Aralık"));

    const QStringList monStart = BirthdayStore::weekdayLabelsTr(true);
    QCOMPARE(monStart.size(), 7);
    QCOMPARE(monStart.first(), QStringLiteral("Pzt"));
    QCOMPARE(monStart.last(), QStringLiteral("Paz"));

    const QStringList sunStart = BirthdayStore::weekdayLabelsTr(false);
    QCOMPARE(sunStart.size(), 7);
    QCOMPARE(sunStart.first(), QStringLiteral("Paz"));
    QCOMPARE(sunStart.last(), QStringLiteral("Cmt"));

    QCOMPARE(BirthdayStore::categoryLabelTr(QStringLiteral("family")), QStringLiteral("Aile"));
    QCOMPARE(BirthdayStore::categoryLabelTr(QStringLiteral("friend")), QStringLiteral("Yakın Arkadaş"));
    QCOMPARE(BirthdayStore::categoryLabelTr(QStringLiteral("other")), QStringLiteral("Diğer"));
}

void BirthdayTest::testQmlFullRepresentationAndResize()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    BirthdayStore store;
    store.setStorageDirectoryOverride(tempDir.path());
    store.addBirthday(QStringLiteral("Test"), QStringLiteral("Kişi"), 15, 6, QStringLiteral("family"));

    QQmlEngine engine;
    engine.addImportPath(QStringLiteral(BIRTHDAY_QML_IMPORT_DIR));

    QQmlComponent comp(&engine, QUrl::fromLocalFile(QStringLiteral(BIRTHDAY_UI_DIR "/FullRepresentation.qml")));
    QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

    QVariantMap props;
    props.insert(QStringLiteral("store"), QVariant::fromValue(&store));
    props.insert(QStringLiteral("fontSizeMode"), QStringLiteral("medium"));
    props.insert(QStringLiteral("cellScalePercent"), 100);
    props.insert(QStringLiteral("weekStartsMonday"), true);
    props.insert(QStringLiteral("showYearInHeader"), true);

    std::unique_ptr<QObject> obj(comp.createWithInitialProperties(props));
    QVERIFY2(obj != nullptr, qPrintable(comp.errorString()));

    auto *item = qobject_cast<QQuickItem *>(obj.get());
    QVERIFY(item != nullptr);

    // Test adaptive resize across narrow, medium, and wide widget sizes
    const QList<QSizeF> sizes = { {250, 290}, {340, 380}, {520, 520} };
    for (const QSizeF &sz : sizes) {
        item->setWidth(sz.width());
        item->setHeight(sz.height());
        QCoreApplication::processEvents();
        QCOMPARE(item->width(), sz.width());
        QCOMPARE(item->height(), sz.height());
    }

    // Test font size modes
    for (const QString &mode : { QStringLiteral("small"), QStringLiteral("medium"), QStringLiteral("large") }) {
        item->setProperty("fontSizeMode", mode);
        QCoreApplication::processEvents();
        QCOMPARE(item->property("fontSizeMode").toString(), mode);
    }
}

void BirthdayTest::testQmlConfigGeneral()
{
    QQmlEngine engine;
    engine.addImportPath(QStringLiteral(BIRTHDAY_QML_IMPORT_DIR));

    QQmlComponent comp(&engine, QUrl::fromLocalFile(QStringLiteral(BIRTHDAY_UI_DIR "/configGeneral.qml")));
    QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

    std::unique_ptr<QObject> obj(comp.create());
    QVERIFY2(obj != nullptr, qPrintable(comp.errorString()));
    QCOMPARE(obj->property("cfg_fontSizeMode").toString(), QStringLiteral("medium"));
    QCOMPARE(obj->property("cfg_cellScalePercent").toInt(), 100);
    QCOMPARE(obj->property("cfg_weekStartsMonday").toBool(), true);
}

QTEST_MAIN(BirthdayTest)
#include "BirthdayTest.moc"

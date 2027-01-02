#include "HubCatalog.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::hub;

class HubCatalogTest : public QObject {
    Q_OBJECT

private slots:
    void testClassifyCategories() {
        QCOMPARE(HubCatalog::classifyPackage("zethropol-control-center"), PackageCategory::Application);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-tv"), PackageCategory::Application);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-future-app"), PackageCategory::Application);

        QCOMPARE(HubCatalog::classifyPackage("zethropol-clock-widget"), PackageCategory::Widget);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-future-widget"), PackageCategory::Widget);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-weather"), PackageCategory::Widget);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-birthday"), PackageCategory::Widget);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-daily-info"), PackageCategory::Widget);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-widget-scaling"), PackageCategory::Application);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-window-glow"), PackageCategory::Application);
        QCOMPARE(HubCatalog::formatDisplayName("zethropol-window-glow"), QString("Zethropol Window Effect"));

        QCOMPARE(HubCatalog::classifyPackage("zethropol-theme"), PackageCategory::Theme);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-orbit-dark-theme"), PackageCategory::Theme);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-neon-icons"), PackageCategory::Theme);

        QCOMPARE(HubCatalog::classifyPackage("zethropol-recovery"), PackageCategory::System);
        QCOMPARE(HubCatalog::classifyPackage("zethropol-hardware"), PackageCategory::System);
    }

    void testParsePackageFilename() {
        QString name, ver, arch;
        QVERIFY(HubCatalog::parsePackageFilename(
            "zethropol-control-center-0.1.0-20-x86_64.pkg.tar.zst", &name, &ver, &arch));
        QCOMPARE(name, QString("zethropol-control-center"));
        QCOMPARE(ver, QString("0.1.0-20"));
        QCOMPARE(arch, QString("x86_64"));

        QVERIFY(HubCatalog::parsePackageFilename(
            "zethropol-theme-0.1.0-3-any.pkg.tar.zst", &name, &ver, &arch));
        QCOMPARE(name, QString("zethropol-theme"));
        QCOMPARE(ver, QString("0.1.0-3"));
        QCOMPARE(arch, QString("any"));

        QVERIFY(!HubCatalog::parsePackageFilename("not-a-package.txt", &name, &ver, &arch));
    }

    void testCompareVersions() {
        QVERIFY(HubCatalog::compareVersions("0.1.0-9", "0.1.0-10") < 0);
        QVERIFY(HubCatalog::compareVersions("0.1.0-20", "0.1.0-19") > 0);
        QCOMPARE(HubCatalog::compareVersions("0.2.0-4", "0.2.0-4"), 0);
        QVERIFY(HubCatalog::compareVersions("0.1.0-10", "0.2.0-1") < 0);
    }

    void testLoadPackagesAndStates() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto touch = [&](const QString &fname) {
            QFile f(tmp.filePath(fname));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("dummy");
        };
        touch("zethropol-control-center-0.1.0-20-x86_64.pkg.tar.zst");
        touch("zethropol-clock-widget-0.1.0-5-any.pkg.tar.zst");
        touch("zethropol-theme-0.1.0-3-any.pkg.tar.zst");

        QHash<QString, QString> installed;
        installed.insert("zethropol-control-center", "0.1.0-19");
        installed.insert("zethropol-clock-widget", "0.1.0-5");

        const auto pkgs = HubCatalog::loadPackages(tmp.path(), installed);
        QCOMPARE(pkgs.size(), 3);

        // Sorted: UpdateAvailable first, then NotInstalled, then UpToDate
        QCOMPARE(pkgs[0].name, QString("zethropol-control-center"));
        QCOMPARE(pkgs[0].state, InstallState::UpdateAvailable);
        QCOMPARE(pkgs[1].name, QString("zethropol-theme"));
        QCOMPARE(pkgs[1].state, InstallState::NotInstalled);
        QCOMPARE(pkgs[2].name, QString("zethropol-clock-widget"));
        QCOMPARE(pkgs[2].state, InstallState::UpToDate);

        // Sync repo newer version overrides stale local archive (e.g. Asus LAN repo)
        QHash<QString, QString> syncRepo;
        syncRepo.insert("zethropol-clock-widget", "0.1.0-6");
        syncRepo.insert("zethropol-zepica", "0.1.0-15");
        const auto merged = HubCatalog::loadPackages(tmp.path(), installed, syncRepo);
        QCOMPARE(merged.size(), 4);
        bool foundClockUpdate = false;
        bool foundZepicaSync = false;
        for (const auto &p : merged) {
            if (p.name == "zethropol-clock-widget") {
                QCOMPARE(p.state, InstallState::UpdateAvailable);
                QCOMPARE(p.repoVersion, QString("0.1.0-6"));
                QVERIFY(p.fromSyncRepo);
                foundClockUpdate = true;
            }
            if (p.name == "zethropol-zepica") {
                QCOMPARE(p.state, InstallState::NotInstalled);
                QCOMPARE(p.repoVersion, QString("0.1.0-15"));
                QVERIFY(p.fromSyncRepo);
                foundZepicaSync = true;
            }
        }
        QVERIFY(foundClockUpdate && foundZepicaSync);
    }
};

QTEST_MAIN(HubCatalogTest)
#include "HubCatalogTest.moc"

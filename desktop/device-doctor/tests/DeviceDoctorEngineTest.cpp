#include "DeviceDoctorEngine.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

class DeviceDoctorEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesHardwareOutputsAndExportsReports()
    {
        const QString lspciSample = QStringLiteral(
            "00:02.0 VGA compatible controller: AMD Radeon\n"
            "\tKernel driver in use: amdgpu\n"
            "02:00.0 Unassigned class: Mystery PCI Card\n");
        int missing = 0;
        const QVariantList pci = DeviceDoctorEngine::parseLspciOutput(lspciSample, &missing);
        QCOMPARE(pci.size(), 2);
        QCOMPARE(missing, 1);

        const QByteArray lsblkSample = R"({"blockdevices":[{"name":"nvme0n1","model":"Samsung SSD","size":"512G","tran":"nvme","type":"disk"}]})";
        const QVariantList disks = DeviceDoctorEngine::parseLsblkJson(lsblkSample);
        QCOMPARE(disks.size(), 1);
        QCOMPARE(disks.first().toMap().value(QStringLiteral("transport")).toString(), QStringLiteral("NVME"));

        QString memSum;
        int memPct = 0;
        QVERIFY(DeviceDoctorEngine::parseMemInfo(QStringLiteral("MemTotal: 16777216 kB\nMemAvailable: 8388608 kB\n"), &memSum, &memPct));
        QCOMPARE(memPct, 50);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeviceDoctorEngine doc;
        const QString mdPath = dir.filePath(QStringLiteral("report.md"));
        const QString jsonPath = dir.filePath(QStringLiteral("report.json"));
        QVERIFY(doc.exportReport(QStringLiteral("md"), mdPath));
        QVERIFY(doc.exportReport(QStringLiteral("json"), jsonPath));
        QVERIFY(QFile::exists(mdPath));
        QVERIFY(QFile::exists(jsonPath));

        const QVariantMap prev{{QStringLiteral("diskCount"), 1}, {QStringLiteral("pciCount"), 10}, {QStringLiteral("usbCount"), 3}, {QStringLiteral("maxTempC"), 50.0}};
        const QVariantMap curr{{QStringLiteral("diskCount"), 1}, {QStringLiteral("pciCount"), 10}, {QStringLiteral("usbCount"), 4}, {QStringLiteral("maxTempC"), 55.0}};
        const QString diff = DeviceDoctorEngine::compareSnapshots(prev, curr);
        QVERIFY(diff.contains(QStringLiteral("USB: +1")));
        QVERIFY(diff.contains(QStringLiteral("Sıcaklık: +5.0")));
    }
};

QTEST_MAIN(DeviceDoctorEngineTest)
#include "DeviceDoctorEngineTest.moc"

#include "DeviceDoctorEngine.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

DeviceDoctorEngine::DeviceDoctorEngine(QObject *parent)
    : QObject(parent)
{
    loadHistory();
}

void DeviceDoctorEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}

QVariantList DeviceDoctorEngine::parseLspciOutput(const QString &raw, int *missingDriversOut)
{
    QVariantList list;
    int missing = 0;
    QVariantMap current;

    auto flush = [&]() {
        if (current.isEmpty()) {
            return;
        }
        const bool hasDriver = !current.value(QStringLiteral("driver")).toString().isEmpty();
        current.insert(QStringLiteral("driverMissing"), !hasDriver);
        if (!hasDriver) {
            missing++;
        }
        list.append(current);
        current.clear();
    };

    for (const QString &line : raw.split(QLatin1Char('\n'))) {
        if (line.isEmpty()) {
            continue;
        }
        if (!line.startsWith(QLatin1Char('\t')) && !line.startsWith(QLatin1Char(' '))) {
            flush();
            const int sp = line.indexOf(QLatin1Char(' '));
            current.insert(QStringLiteral("slot"), sp > 0 ? line.left(sp) : line);
            current.insert(QStringLiteral("name"), sp > 0 ? line.mid(sp + 1).trimmed() : line);
            current.insert(QStringLiteral("driver"), QString());
        } else {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith(QStringLiteral("Kernel driver in use:"))) {
                current.insert(QStringLiteral("driver"),
                               trimmed.mid(QStringLiteral("Kernel driver in use:").size()).trimmed());
            }
        }
    }
    flush();

    if (missingDriversOut) {
        *missingDriversOut = missing;
    }
    return list;
}

QVariantList DeviceDoctorEngine::parseLsusbOutput(const QString &raw)
{
    QVariantList list;
    for (const QString &line : raw.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString t = line.trimmed();
        if (t.isEmpty()) {
            continue;
        }
        QVariantMap item;
        const int idPos = t.indexOf(QStringLiteral("ID "));
        if (idPos >= 0) {
            item.insert(QStringLiteral("bus"), t.left(idPos).trimmed());
            item.insert(QStringLiteral("description"), t.mid(idPos + 3).trimmed());
        } else {
            item.insert(QStringLiteral("bus"), QStringLiteral("USB"));
            item.insert(QStringLiteral("description"), t);
        }
        list.append(item);
    }
    return list;
}

QVariantList DeviceDoctorEngine::parseLsblkJson(const QByteArray &jsonBytes)
{
    QVariantList list;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) {
        return list;
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("blockdevices")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        if (obj.value(QStringLiteral("type")).toString() != QStringLiteral("disk")) {
            continue;
        }
        QVariantMap d;
        d.insert(QStringLiteral("name"), obj.value(QStringLiteral("name")).toString());
        d.insert(QStringLiteral("model"), obj.value(QStringLiteral("model")).toString(QStringLiteral("Bilinmeyen Disk")).trimmed());
        d.insert(QStringLiteral("size"), obj.value(QStringLiteral("size")).toString(QStringLiteral("-")));
        const QString tran = obj.value(QStringLiteral("tran")).toString(QStringLiteral("disk")).toUpper();
        d.insert(QStringLiteral("transport"), tran);
        d.insert(QStringLiteral("health"), QStringLiteral("Çevrimiçi"));
        list.append(d);
    }
    return list;
}

bool DeviceDoctorEngine::parseMemInfo(const QString &raw, QString *summaryOut, int *percentOut)
{
    quint64 totalKb = 0;
    quint64 availKb = 0;
    const QRegularExpression re(QStringLiteral("^(\\w+):\\s+(\\d+)"));
    for (const QString &line : raw.split(QLatin1Char('\n'))) {
        const auto m = re.match(line);
        if (!m.hasMatch()) {
            continue;
        }
        if (m.captured(1) == QStringLiteral("MemTotal")) {
            totalKb = m.captured(2).toULongLong();
        } else if (m.captured(1) == QStringLiteral("MemAvailable")) {
            availKb = m.captured(2).toULongLong();
        }
    }
    if (totalKb == 0) {
        return false;
    }
    const quint64 usedKb = (totalKb > availKb) ? (totalKb - availKb) : 0;
    const double totalGib = static_cast<double>(totalKb) / (1024.0 * 1024.0);
    const double usedGib = static_cast<double>(usedKb) / (1024.0 * 1024.0);
    const int pct = static_cast<int>((usedKb * 100) / totalKb);
    if (summaryOut) {
        *summaryOut = QStringLiteral("%1 / %2 GiB (%%3)")
                          .arg(usedGib, 0, 'f', 1)
                          .arg(totalGib, 0, 'f', 1)
                          .replace(QStringLiteral("%3"), QString::number(pct));
    }
    if (percentOut) {
        *percentOut = pct;
    }
    return true;
}

void DeviceDoctorEngine::scanThermals()
{
    m_thermals.clear();
    m_maxTempC = 0.0;
    QDir thermalDir(QStringLiteral("/sys/class/thermal"));
    const QStringList zones = thermalDir.entryList({QStringLiteral("thermal_zone*")}, QDir::Dirs, QDir::Name);
    for (const QString &z : zones) {
        QFile typeFile(thermalDir.filePath(z + QStringLiteral("/type")));
        QFile tempFile(thermalDir.filePath(z + QStringLiteral("/temp")));
        if (!tempFile.open(QIODevice::ReadOnly)) {
            continue;
        }
        const double tempC = QString::fromUtf8(tempFile.readAll()).trimmed().toDouble() / 1000.0;
        if (tempC <= 0.0 || tempC > 150.0) {
            continue;
        }
        QString typeName = z;
        if (typeFile.open(QIODevice::ReadOnly)) {
            typeName = QString::fromUtf8(typeFile.readAll()).trimmed();
        }
        if (tempC > m_maxTempC) {
            m_maxTempC = tempC;
        }
        QVariantMap item;
        item.insert(QStringLiteral("zone"), typeName);
        item.insert(QStringLiteral("tempC"), tempC);
        item.insert(QStringLiteral("tempText"), QStringLiteral("%1 °C").arg(tempC, 0, 'f', 1));
        item.insert(QStringLiteral("high"), tempC >= 80.0);
        m_thermals.append(item);
    }
}

void DeviceDoctorEngine::evaluateAlerts()
{
    m_alerts.clear();
    bool critical = false;
    bool warning = false;

    if (m_maxTempC >= 90.0) {
        critical = true;
        m_alerts.append(QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("KRİTİK")},
            {QStringLiteral("title"), QStringLiteral("Yüksek Donanım Sıcaklığı")},
            {QStringLiteral("detail"), QStringLiteral("En yüksek sensör %1 °C ölçtü; soğutma kontrolü önerilir.").arg(m_maxTempC, 0, 'f', 1)},
        });
    } else if (m_maxTempC >= 80.0) {
        warning = true;
        m_alerts.append(QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("DİKKAT")},
            {QStringLiteral("title"), QStringLiteral("Artan Donanım Sıcaklığı")},
            {QStringLiteral("detail"), QStringLiteral("Sensör sıcaklığı %1 °C seviyesinde.").arg(m_maxTempC, 0, 'f', 1)},
        });
    }

    if (m_memoryPercent >= 90) {
        warning = true;
        m_alerts.append(QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("DİKKAT")},
            {QStringLiteral("title"), QStringLiteral("Yüksek Bellek Kullanımı")},
            {QStringLiteral("detail"), QStringLiteral("Bellek doluluk oranı %%%1.").arg(m_memoryPercent)},
        });
    }

    if (m_missingDriverCount > 0) {
        warning = true;
        m_alerts.append(QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("BİLGİ")},
            {QStringLiteral("title"), QStringLiteral("Sürücüsüz PCI Aygıtları")},
            {QStringLiteral("detail"), QStringLiteral("%1 PCI aygıtında aktif çekirdek sürücüsü görünmüyor.").arg(m_missingDriverCount)},
        });
    }

    if (m_alerts.isEmpty()) {
        m_alerts.append(QVariantMap{
            {QStringLiteral("severity"), QStringLiteral("TEMİZ")},
            {QStringLiteral("title"), QStringLiteral("Arıza Belirtisi Saptanmadı")},
            {QStringLiteral("detail"), QStringLiteral("Tüm temel donanım, bellek ve sıcaklık kontrolleri normal aralıkta.")},
        });
    }

    m_overallHealth = critical ? QStringLiteral("Kritik")
                               : (warning ? QStringLiteral("Dikkat") : QStringLiteral("Sağlıklı"));
}

void DeviceDoctorEngine::runFullScan()
{
    auto runCmd = [](const QString &bin, const QStringList &args) -> QByteArray {
        QProcess p;
        p.start(bin, args);
        if (!p.waitForFinished(10000) || p.exitCode() != 0) {
            return {};
        }
        return p.readAllStandardOutput();
    };

    m_pciDevices = parseLspciOutput(QString::fromUtf8(runCmd(QStringLiteral("lspci"), {QStringLiteral("-k")})),
                                    &m_missingDriverCount);
    m_usbDevices = parseLsusbOutput(QString::fromUtf8(runCmd(QStringLiteral("lsusb"), {})));
    m_disks = parseLsblkJson(runCmd(QStringLiteral("lsblk"),
                                    {QStringLiteral("-J"), QStringLiteral("-d"), QStringLiteral("-o"),
                                     QStringLiteral("NAME,MODEL,SIZE,ROTA,TRAN,TYPE")}));

    QFile memFile(QStringLiteral("/proc/meminfo"));
    if (memFile.open(QIODevice::ReadOnly)) {
        parseMemInfo(QString::fromUtf8(memFile.readAll()), &m_memorySummary, &m_memoryPercent);
    }

    scanThermals();
    evaluateAlerts();
    recordHistorySnapshot();

    emit scanUpdated();
    setStatus(QStringLiteral("Tarama tamamlandı: %1 PCI, %2 USB, %3 disk, durum: %4.")
                  .arg(m_pciDevices.size())
                  .arg(m_usbDevices.size())
                  .arg(m_disks.size())
                  .arg(m_overallHealth));
}

bool DeviceDoctorEngine::exportReport(const QString &format, const QString &outputPathOrUrl)
{
    QString outPath = outputPathOrUrl.trimmed();
    if (outPath.startsWith(QStringLiteral("file://"))) {
        outPath = QUrl(outPath).toLocalFile();
    }
    if (outPath.isEmpty()) {
        return false;
    }

    const QString fmt = format.trimmed().toLower();
    QByteArray content;
    if (fmt == QStringLiteral("json")) {
        QJsonObject root;
        root.insert(QStringLiteral("generated_at"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        root.insert(QStringLiteral("overall_health"), m_overallHealth);
        root.insert(QStringLiteral("memory_summary"), m_memorySummary);
        root.insert(QStringLiteral("max_temp_c"), m_maxTempC);
        root.insert(QStringLiteral("missing_driver_count"), m_missingDriverCount);
        root.insert(QStringLiteral("alerts"), QJsonArray::fromVariantList(m_alerts));
        root.insert(QStringLiteral("disks"), QJsonArray::fromVariantList(m_disks));
        root.insert(QStringLiteral("pci_devices"), QJsonArray::fromVariantList(m_pciDevices));
        content = QJsonDocument(root).toJson(QJsonDocument::Indented);
    } else {
        QString md;
        md += QStringLiteral("# Zethropol DeviceDoctor Tanılama Raporu\n\n");
        md += QStringLiteral("- **Genel Sağlık:** %1\n").arg(m_overallHealth);
        md += QStringLiteral("- **Bellek:** %1\n").arg(m_memorySummary);
        md += QStringLiteral("- **Maks. Sıcaklık:** %1 °C\n").arg(m_maxTempC, 0, 'f', 1);
        md += QStringLiteral("- **Disk Sayısı:** %1 | **PCI:** %2 | **USB:** %3\n\n")
                  .arg(m_disks.size())
                  .arg(m_pciDevices.size())
                  .arg(m_usbDevices.size());
        md += QStringLiteral("## Uyarılar & Bulgular\n");
        for (const QVariant &v : m_alerts) {
            const QVariantMap m = v.toMap();
            md += QStringLiteral("- **[%1] %2:** %3\n")
                      .arg(m.value(QStringLiteral("severity")).toString(),
                           m.value(QStringLiteral("title")).toString(),
                           m.value(QStringLiteral("detail")).toString());
        }
        content = md.toUtf8();
    }

    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("Rapor yazılamadı: %1").arg(outPath));
        return false;
    }
    f.write(content);
    f.close();
    setStatus(QStringLiteral("Tanılama raporu kaydedildi: %1").arg(outPath));
    return true;
}

QString DeviceDoctorEngine::historyFilePath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("history.json"));
}

void DeviceDoctorEngine::loadHistory()
{
    m_historyEntries.clear();
    QFile f(historyFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (doc.isArray()) {
        m_historyEntries = doc.array().toVariantList();
    }
}

QString DeviceDoctorEngine::compareSnapshots(const QVariantMap &previous, const QVariantMap &current)
{
    if (previous.isEmpty()) {
        return QStringLiteral("İlk donanım taraması kaydedildi.");
    }
    QStringList diffs;
    const int dDisk = current.value(QStringLiteral("diskCount")).toInt()
                      - previous.value(QStringLiteral("diskCount")).toInt();
    const int dPci = current.value(QStringLiteral("pciCount")).toInt()
                     - previous.value(QStringLiteral("pciCount")).toInt();
    const int dUsb = current.value(QStringLiteral("usbCount")).toInt()
                     - previous.value(QStringLiteral("usbCount")).toInt();
    const double dTemp = current.value(QStringLiteral("maxTempC")).toDouble()
                         - previous.value(QStringLiteral("maxTempC")).toDouble();

    if (dDisk != 0) {
        diffs << QStringLiteral("Disk: %1%2").arg(dDisk > 0 ? QStringLiteral("+") : QString()).arg(dDisk);
    }
    if (dPci != 0) {
        diffs << QStringLiteral("PCI: %1%2").arg(dPci > 0 ? QStringLiteral("+") : QString()).arg(dPci);
    }
    if (dUsb != 0) {
        diffs << QStringLiteral("USB: %1%2").arg(dUsb > 0 ? QStringLiteral("+") : QString()).arg(dUsb);
    }
    if (qAbs(dTemp) >= 2.0) {
        diffs << QStringLiteral("Sıcaklık: %1%2 °C")
                     .arg(dTemp > 0 ? QStringLiteral("+") : QString())
                     .arg(dTemp, 0, 'f', 1);
    }

    if (diffs.isEmpty()) {
        return QStringLiteral("Önceki taramayla donanım farkı yok.");
    }
    return QStringLiteral("Önceki taramaya göre: ") + diffs.join(QStringLiteral(" · "));
}

void DeviceDoctorEngine::recordHistorySnapshot()
{
    QVariantMap snap;
    snap.insert(QStringLiteral("timestamp"), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    snap.insert(QStringLiteral("health"), m_overallHealth);
    snap.insert(QStringLiteral("diskCount"), m_disks.size());
    snap.insert(QStringLiteral("pciCount"), m_pciDevices.size());
    snap.insert(QStringLiteral("usbCount"), m_usbDevices.size());
    snap.insert(QStringLiteral("missingDrivers"), m_missingDriverCount);
    snap.insert(QStringLiteral("maxTempC"), m_maxTempC);
    snap.insert(QStringLiteral("memoryPercent"), m_memoryPercent);

    const QVariantMap prev = m_historyEntries.isEmpty() ? QVariantMap() : m_historyEntries.first().toMap();
    m_diffSummary = compareSnapshots(prev, snap);

    m_historyEntries.prepend(snap);
    while (m_historyEntries.size() > 30) {
        m_historyEntries.removeLast();
    }

    QFile f(historyFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(QJsonArray::fromVariantList(m_historyEntries)).toJson(QJsonDocument::Indented));
        f.close();
    }
}

void DeviceDoctorEngine::clearHistory()
{
    m_historyEntries.clear();
    m_diffSummary = QStringLiteral("Donanım geçmişi temizlendi.");
    QFile::remove(historyFilePath());
    emit scanUpdated();
    setStatus(m_diffSummary);
}

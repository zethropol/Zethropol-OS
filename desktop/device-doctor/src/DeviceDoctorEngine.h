#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class DeviceDoctorEngine : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString overallHealth READ overallHealth NOTIFY scanUpdated)
    Q_PROPERTY(QString memorySummary READ memorySummary NOTIFY scanUpdated)
    Q_PROPERTY(int memoryPercent READ memoryPercent NOTIFY scanUpdated)
    Q_PROPERTY(double maxTempC READ maxTempC NOTIFY scanUpdated)
    Q_PROPERTY(int missingDriverCount READ missingDriverCount NOTIFY scanUpdated)
    Q_PROPERTY(QVariantList pciDevices READ pciDevices NOTIFY scanUpdated)
    Q_PROPERTY(QVariantList usbDevices READ usbDevices NOTIFY scanUpdated)
    Q_PROPERTY(QVariantList disks READ disks NOTIFY scanUpdated)
    Q_PROPERTY(QVariantList thermals READ thermals NOTIFY scanUpdated)
    Q_PROPERTY(QVariantList alerts READ alerts NOTIFY scanUpdated)
    Q_PROPERTY(QVariantList historyEntries READ historyEntries NOTIFY scanUpdated)
    Q_PROPERTY(QString diffSummary READ diffSummary NOTIFY scanUpdated)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)

public:
    explicit DeviceDoctorEngine(QObject *parent = nullptr);

    QString overallHealth() const { return m_overallHealth; }
    QString memorySummary() const { return m_memorySummary; }
    int memoryPercent() const { return m_memoryPercent; }
    double maxTempC() const { return m_maxTempC; }
    int missingDriverCount() const { return m_missingDriverCount; }
    QVariantList pciDevices() const { return m_pciDevices; }
    QVariantList usbDevices() const { return m_usbDevices; }
    QVariantList disks() const { return m_disks; }
    QVariantList thermals() const { return m_thermals; }
    QVariantList alerts() const { return m_alerts; }
    QVariantList historyEntries() const { return m_historyEntries; }
    QString diffSummary() const { return m_diffSummary; }
    QString statusMessage() const { return m_statusMessage; }

    Q_INVOKABLE void runFullScan();
    Q_INVOKABLE bool exportReport(const QString &format, const QString &outputPathOrUrl);
    Q_INVOKABLE void clearHistory();

    static QVariantList parseLspciOutput(const QString &raw, int *missingDriversOut = nullptr);
    static QVariantList parseLsusbOutput(const QString &raw);
    static QVariantList parseLsblkJson(const QByteArray &jsonBytes);
    static bool parseMemInfo(const QString &raw, QString *summaryOut, int *percentOut);
    static QString compareSnapshots(const QVariantMap &previous, const QVariantMap &current);

signals:
    void scanUpdated();
    void statusMessageChanged();

private:
    void setStatus(const QString &msg);
    void scanThermals();
    void evaluateAlerts();
    void loadHistory();
    void recordHistorySnapshot();
    QString historyFilePath() const;

    QString m_overallHealth = QStringLiteral("Sağlıklı");
    QString m_memorySummary = QStringLiteral("-");
    int m_memoryPercent = 0;
    double m_maxTempC = 0.0;
    int m_missingDriverCount = 0;
    QVariantList m_pciDevices;
    QVariantList m_usbDevices;
    QVariantList m_disks;
    QVariantList m_thermals;
    QVariantList m_alerts;
    QVariantList m_historyEntries;
    QString m_diffSummary = QStringLiteral("İlk donanım taraması bekleniyor.");
    QString m_statusMessage = QStringLiteral("Donanım taraması hazır.");
};

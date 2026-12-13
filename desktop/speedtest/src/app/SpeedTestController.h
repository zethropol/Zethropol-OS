#pragma once

#include "HistoryStore.h"
#include "MeasurementEngine.h"
#include "NetworkInspector.h"
#include "ServerRegistry.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

namespace zethropol::speedtest {

class SpeedTestController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(QString phaseId READ phaseId NOTIFY stateChanged)
    Q_PROPERTY(QString phaseLabel READ phaseLabel NOTIFY stateChanged)
    Q_PROPERTY(double currentMbps READ currentMbps NOTIFY metricsChanged)
    Q_PROPERTY(double downloadMbps READ downloadMbps NOTIFY metricsChanged)
    Q_PROPERTY(double uploadMbps READ uploadMbps NOTIFY metricsChanged)
    Q_PROPERTY(double pingMs READ pingMs NOTIFY metricsChanged)
    Q_PROPERTY(double jitterMs READ jitterMs NOTIFY metricsChanged)
    Q_PROPERTY(double loadedPingDlMs READ loadedPingDlMs NOTIFY metricsChanged)
    Q_PROPERTY(double loadedPingUlMs READ loadedPingUlMs NOTIFY metricsChanged)
    Q_PROPERTY(int activeStreams READ activeStreams NOTIFY metricsChanged)
    Q_PROPERTY(double progress READ progress NOTIFY metricsChanged)
    Q_PROPERTY(QString serverName READ serverName NOTIFY stateChanged)
    Q_PROPERTY(QString serverLocation READ serverLocation NOTIFY stateChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY stateChanged)
    Q_PROPERTY(QVariantList downloadSamples READ downloadSamples NOTIFY samplesChanged)
    Q_PROPERTY(QVariantList uploadSamples READ uploadSamples NOTIFY samplesChanged)

    // Stage 2: Server management & Network detection
    Q_PROPERTY(QVariantList serverList READ serverList NOTIFY serversChanged)
    Q_PROPERTY(bool autoSelectServer READ autoSelectServer WRITE setAutoSelectServer NOTIFY serversChanged)
    Q_PROPERTY(QString selectedServerId READ selectedServerId NOTIFY serversChanged)
    Q_PROPERTY(bool probingServers READ probingServers NOTIFY serversChanged)
    Q_PROPERTY(bool networkOnline READ networkOnline NOTIFY networkChanged)
    Q_PROPERTY(QString connectionType READ connectionType NOTIFY networkChanged)
    Q_PROPERTY(QString interfaceName READ interfaceName NOTIFY networkChanged)
    Q_PROPERTY(bool vpnDetected READ vpnDetected NOTIFY networkChanged)
    Q_PROPERTY(QString ipProtocolSummary READ ipProtocolSummary NOTIFY networkChanged)

    // Stage 3: Persistent History, Trends, Summary & Export
    Q_PROPERTY(QVariantList historyRecords READ historyRecords NOTIFY historyChanged)
    Q_PROPERTY(QVariantMap historySummary READ historySummary NOTIFY historyChanged)
    Q_PROPERTY(QVariantList historyTrendDl READ historyTrendDl NOTIFY historyChanged)
    Q_PROPERTY(QVariantList historyTrendUl READ historyTrendUl NOTIFY historyChanged)
    Q_PROPERTY(QVariantList historyTrendPing READ historyTrendPing NOTIFY historyChanged)
    Q_PROPERTY(QString historyError READ historyError NOTIFY historyChanged)

public:
    explicit SpeedTestController(QObject *parent = nullptr);

    bool running() const { return m_engine.isRunning(); }
    QString phaseId() const;
    QString phaseLabel() const;
    double currentMbps() const { return m_currentMbps; }
    double downloadMbps() const { return m_downloadMbps; }
    double uploadMbps() const { return m_uploadMbps; }
    double pingMs() const { return m_pingMs; }
    double jitterMs() const { return m_jitterMs; }
    double loadedPingDlMs() const { return m_loadedPingDlMs; }
    double loadedPingUlMs() const { return m_loadedPingUlMs; }
    int activeStreams() const { return m_activeStreams; }
    double progress() const { return m_progress; }
    QString serverName() const { return m_serverName; }
    QString serverLocation() const { return m_serverLocation; }
    QString errorMessage() const { return m_errorMessage; }
    QVariantList downloadSamples() const { return m_downloadSamples; }
    QVariantList uploadSamples() const { return m_uploadSamples; }

    QVariantList serverList() const;
    bool autoSelectServer() const { return m_registry.autoSelectEnabled(); }
    void setAutoSelectServer(bool enabled);
    QString selectedServerId() const { return m_registry.selectedServerId(); }
    bool probingServers() const { return m_registry.isProbing(); }

    bool networkOnline() const { return m_network.snapshot().online; }
    QString connectionType() const { return m_network.snapshot().connectionType; }
    QString interfaceName() const { return m_network.snapshot().interfaceName; }
    bool vpnDetected() const { return m_network.snapshot().vpnDetected; }
    QString ipProtocolSummary() const;

    Q_INVOKABLE void startTest();
    Q_INVOKABLE void startCustomTest(const QString &baseUrl, const QString &name);
    Q_INVOKABLE void cancelTest();
    Q_INVOKABLE void probeServers();
    Q_INVOKABLE void selectServer(const QString &id);
    Q_INVOKABLE void addCustomServer(const QString &name, const QString &location, const QString &baseUrl);

    Q_INVOKABLE void refreshHistory(int daysBack = 0, const QString &serverQuery = QString(), int limit = 100);
    Q_INVOKABLE bool deleteHistoryRecord(qint64 id);
    Q_INVOKABLE bool clearHistory();
    Q_INVOKABLE bool exportHistoryCsv(const QString &fileUrlOrPath);
    Q_INVOKABLE bool exportHistoryJson(const QString &fileUrlOrPath);

    QVariantList historyRecords() const { return m_historyRecords; }
    QVariantMap historySummary() const { return m_historySummary; }
    QVariantList historyTrendDl() const { return m_historyTrendDl; }
    QVariantList historyTrendUl() const { return m_historyTrendUl; }
    QVariantList historyTrendPing() const { return m_historyTrendPing; }
    QString historyError() const { return m_historyError; }

    // Test accessors
    ServerRegistry &registry() { return m_registry; }
    NetworkInspector &networkInspector() { return m_network; }
    void setMeasurementConfigForTest(const MeasurementConfig &cfg) { m_testConfigOverride = cfg; m_hasTestConfig = true; }

signals:
    void stateChanged();
    void metricsChanged();
    void samplesChanged();
    void serversChanged();
    void networkChanged();
    void historyChanged();

private:
    void beginWithEndpoint(const ServerEndpoint &ep);
    void resetLiveMetrics();
    void recordResultToHistory(const MeasurementResult &res);

    MeasurementEngine m_engine;
    LibreSpeedProvider m_libreProvider;
    ServerRegistry m_registry;
    NetworkInspector m_network;
    HistoryStore m_history;

    QVariantList m_historyRecords;
    QVariantMap m_historySummary;
    QVariantList m_historyTrendDl;
    QVariantList m_historyTrendUl;
    QVariantList m_historyTrendPing;
    QString m_historyError;
    HistoryFilter m_lastHistoryFilter;

    QStringList m_failedServerIds;
    QString m_activeServerId;
    bool m_abortedByNetworkChange = false;
    MeasurementConfig m_testConfigOverride;
    bool m_hasTestConfig = false;

    double m_currentMbps = 0.0;
    double m_downloadMbps = 0.0;
    double m_uploadMbps = 0.0;
    double m_pingMs = 0.0;
    double m_jitterMs = 0.0;
    double m_loadedPingDlMs = 0.0;
    double m_loadedPingUlMs = 0.0;
    int m_activeStreams = 0;
    double m_progress = 0.0;
    QString m_serverName;
    QString m_serverLocation;
    QString m_errorMessage;
    QVariantList m_downloadSamples;
    QVariantList m_uploadSamples;
};

} // namespace zethropol::speedtest

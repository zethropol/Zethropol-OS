#pragma once

#include "performance/IPerformanceAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

class AndroidPerformanceAdapter final : public IPerformanceAdapter {
    Q_OBJECT

public:
    explicit AndroidPerformanceAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    PerformanceCapabilities capabilities() const noexcept override
    {
        return {QStringLiteral("Android"),
                /*canReadBattery=*/true,
                /*canReadRam=*/true,
                /*canReadCpu=*/true,
                /*canReadBatteryTemp=*/true,
                /*canReadSocTemp=*/false,
                /*canReadUptime=*/true};
    }

    static void parseBatteryOutput(const QString &stdoutText, PerformanceSnapshot &out);
    static void parseMemInfoOutput(const QString &stdoutText, PerformanceSnapshot &out);
    static double parseSystemCpuPercent(const QString &dumpsysCpuInfoText);
    static qint64 parseUptimeSeconds(const QString &procUptimeText);

    void fetchSnapshot(const QString &deviceId,
                       const QString &adbSerial,
                       FetchCallback callback) override;
    void cancel() override;

private:
    void runStep(quint64 gen, int stepIndex);

    IProcessRunner *m_runner = nullptr;
    quint64 m_generation = 0;
    QString m_bin;
    QString m_serial;
    PerformanceSnapshot m_working;
    int m_successCount = 0;
    QString m_lastErr;
    FetchCallback m_callback;
};

} // namespace zethropol::devicecenter

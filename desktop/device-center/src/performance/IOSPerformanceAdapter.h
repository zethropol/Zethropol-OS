#pragma once

#include "performance/IPerformanceAdapter.h"
#include "transports/IProcessRunner.h"

namespace zethropol::devicecenter {

/// iOS performance adapter using `ideviceinfo -u <udid> -q com.apple.mobile.battery`.
/// Honestly reports CPU, RAM, and temperature as unsupported on non-jailbroken iOS.
class IOSPerformanceAdapter final : public IPerformanceAdapter {
    Q_OBJECT

public:
    explicit IOSPerformanceAdapter(IProcessRunner *runner = nullptr, QObject *parent = nullptr);

    PerformanceCapabilities capabilities() const noexcept override
    {
        return {QStringLiteral("iOS"),
                /*canReadBattery=*/true,
                /*canReadRam=*/false,
                /*canReadCpu=*/false,
                /*canReadBatteryTemp=*/false,
                /*canReadSocTemp=*/false,
                /*canReadUptime=*/false};
    }

    static PerformanceSnapshot parseBatteryOutput(const QString &deviceId,
                                                  const QString &stdoutText,
                                                  bool *okOut = nullptr);

    void fetchSnapshot(const QString &deviceId,
                       const QString &udid,
                       FetchCallback callback) override;
    void cancel() override;

private:
    IProcessRunner *m_runner = nullptr;
};

} // namespace zethropol::devicecenter

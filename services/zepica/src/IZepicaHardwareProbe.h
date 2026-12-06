#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::zepica {

enum class CapabilityState {
    Available = 0,
    Unavailable = 1,
    Unsupported = 2,
    Unknown = 3
};

struct CpuInfo {
    QString architecture = QStringLiteral("Unknown");
    int logicalCores = -1;
    QStringList simdFeatures;
};

struct MemoryInfo {
    qint64 totalRamMb = -1;
    qint64 availableRamMb = -1;
};

struct SystemGpuInfo {
    QString vendor = QStringLiteral("Unknown");
    QString model = QStringLiteral("Unknown");
    QString architecture = QStringLiteral("Unknown");
    QString pciBdf; // Empty if unknown
    QString driver = QStringLiteral("Unknown");
    qint64 totalVramMb = -1;
    qint64 availableVramMb = -1;
};

struct ComputeApiStatus {
    CapabilityState vulkan = CapabilityState::Unknown;
    CapabilityState cuda = CapabilityState::Unknown;
    CapabilityState rocmHip = CapabilityState::Unknown;
    CapabilityState oneApiSycl = CapabilityState::Unknown;
    CapabilityState openCl = CapabilityState::Unknown;
    CapabilityState cpu = CapabilityState::Available;
};

struct HardwareProfile {
    CpuInfo cpu;
    MemoryInfo memory;
    QVector<SystemGpuInfo> gpus;
    ComputeApiStatus computeApis;
};

class IZepicaHardwareProbe {
public:
    virtual ~IZepicaHardwareProbe() = default;
    virtual HardwareProfile detect() const = 0;
};

QString capabilityStateToString(CapabilityState s);

} // namespace zethropol::zepica

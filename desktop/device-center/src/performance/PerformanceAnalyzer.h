#pragma once

#include "performance/PerformanceTypes.h"
#include "storage/StorageTypes.h"

namespace zethropol::devicecenter {

struct PerformanceAnalysisResult {
    QList<PerformanceAlert> alerts;
    QList<OptimizationRecommendation> recommendations;
};

class PerformanceAnalyzer {
public:
    static PerformanceAnalysisResult analyze(const QString &deviceId,
                                             const QList<PerformanceSnapshot> &samples,
                                             const StorageSummary &storageSummary,
                                             const PerformanceThresholds &thresholds = PerformanceThresholds{});
};

} // namespace zethropol::devicecenter

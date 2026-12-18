#pragma once

#include "MarketTypes.h"
#include <QVector>

namespace Zethropol::LiveMarket {

struct MacdResult {
    QVector<double> macdLine;
    QVector<double> signalLine;
    QVector<double> histogram;
};

struct BollingerResult {
    QVector<double> upper;
    QVector<double> middle;
    QVector<double> lower;
};

struct SupportResistance {
    double support = 0.0;
    double resistance = 0.0;
    bool valid = false;
};

class IndicatorEngine {
public:
    static QVector<double> computeSma(const QVector<Candle> &candles, int period);
    static QVector<double> computeEma(const QVector<Candle> &candles, int period);
    static QVector<double> computeRsi(const QVector<Candle> &candles, int period = 14);
    static MacdResult computeMacd(const QVector<Candle> &candles, int fastPeriod = 12, int slowPeriod = 26, int signalPeriod = 9);
    static BollingerResult computeBollinger(const QVector<Candle> &candles, int period = 20, double stdDevMultiplier = 2.0);
    static SupportResistance computeSupportResistance(const QVector<Candle> &candles);
};

} // namespace Zethropol::LiveMarket

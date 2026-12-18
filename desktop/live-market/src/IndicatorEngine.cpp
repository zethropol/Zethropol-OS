#include "IndicatorEngine.h"

#include <cmath>
#include <limits>

namespace Zethropol::LiveMarket {

QVector<double> IndicatorEngine::computeSma(const QVector<Candle> &candles, int period)
{
    QVector<double> out(candles.size(), std::numeric_limits<double>::quiet_NaN());
    if (period <= 0 || candles.size() < period)
        return out;

    double sum = 0.0;
    for (int i = 0; i < candles.size(); ++i) {
        sum += candles[i].close;
        if (i >= period)
            sum -= candles[i - period].close;
        if (i >= period - 1)
            out[i] = sum / static_cast<double>(period);
    }
    return out;
}

static QVector<double> computeEmaRaw(const QVector<double> &values, int period)
{
    QVector<double> out(values.size(), std::numeric_limits<double>::quiet_NaN());
    if (period <= 0 || values.size() < period)
        return out;

    int firstValid = 0;
    while (firstValid < values.size() && std::isnan(values[firstValid]))
        ++firstValid;
    if (values.size() - firstValid < period)
        return out;

    double sum = 0.0;
    for (int i = firstValid; i < firstValid + period; ++i)
        sum += values[i];
    double ema = sum / static_cast<double>(period);
    out[firstValid + period - 1] = ema;

    const double k = 2.0 / static_cast<double>(period + 1);
    for (int i = firstValid + period; i < values.size(); ++i) {
        if (std::isnan(values[i])) continue;
        ema = (values[i] - ema) * k + ema;
        out[i] = ema;
    }
    return out;
}

QVector<double> IndicatorEngine::computeEma(const QVector<Candle> &candles, int period)
{
    QVector<double> closes;
    closes.reserve(candles.size());
    for (const auto &c : candles)
        closes.push_back(c.close);
    return computeEmaRaw(closes, period);
}

QVector<double> IndicatorEngine::computeRsi(const QVector<Candle> &candles, int period)
{
    QVector<double> out(candles.size(), std::numeric_limits<double>::quiet_NaN());
    if (period <= 0 || candles.size() <= period)
        return out;

    double avgGain = 0.0;
    double avgLoss = 0.0;
    for (int i = 1; i <= period; ++i) {
        const double diff = candles[i].close - candles[i - 1].close;
        if (diff >= 0.0) avgGain += diff;
        else avgLoss += -diff;
    }
    avgGain /= static_cast<double>(period);
    avgLoss /= static_cast<double>(period);

    auto calc = [](double g, double l) {
        if (l <= 1e-12) return 100.0;
        const double rs = g / l;
        return 100.0 - (100.0 / (1.0 + rs));
    };
    out[period] = calc(avgGain, avgLoss);

    for (int i = period + 1; i < candles.size(); ++i) {
        const double diff = candles[i].close - candles[i - 1].close;
        const double gain = diff > 0.0 ? diff : 0.0;
        const double loss = diff < 0.0 ? -diff : 0.0;
        avgGain = (avgGain * (period - 1) + gain) / static_cast<double>(period);
        avgLoss = (avgLoss * (period - 1) + loss) / static_cast<double>(period);
        out[i] = calc(avgGain, avgLoss);
    }
    return out;
}

MacdResult IndicatorEngine::computeMacd(const QVector<Candle> &candles, int fastPeriod, int slowPeriod, int signalPeriod)
{
    MacdResult res;
    const int n = candles.size();
    res.macdLine.fill(std::numeric_limits<double>::quiet_NaN(), n);
    res.signalLine.fill(std::numeric_limits<double>::quiet_NaN(), n);
    res.histogram.fill(std::numeric_limits<double>::quiet_NaN(), n);
    if (fastPeriod <= 0 || slowPeriod <= fastPeriod || signalPeriod <= 0 || n < slowPeriod)
        return res;

    const auto fast = computeEma(candles, fastPeriod);
    const auto slow = computeEma(candles, slowPeriod);
    for (int i = 0; i < n; ++i) {
        if (!std::isnan(fast[i]) && !std::isnan(slow[i]))
            res.macdLine[i] = fast[i] - slow[i];
    }
    res.signalLine = computeEmaRaw(res.macdLine, signalPeriod);
    for (int i = 0; i < n; ++i) {
        if (!std::isnan(res.macdLine[i]) && !std::isnan(res.signalLine[i]))
            res.histogram[i] = res.macdLine[i] - res.signalLine[i];
    }
    return res;
}

BollingerResult IndicatorEngine::computeBollinger(const QVector<Candle> &candles, int period, double stdDevMultiplier)
{
    BollingerResult res;
    const int n = candles.size();
    res.upper.fill(std::numeric_limits<double>::quiet_NaN(), n);
    res.middle = computeSma(candles, period);
    res.lower.fill(std::numeric_limits<double>::quiet_NaN(), n);
    if (period <= 1 || n < period)
        return res;

    for (int i = period - 1; i < n; ++i) {
        const double mean = res.middle[i];
        double var = 0.0;
        for (int j = i - period + 1; j <= i; ++j) {
            const double d = candles[j].close - mean;
            var += d * d;
        }
        const double sd = std::sqrt(var / static_cast<double>(period));
        res.upper[i] = mean + stdDevMultiplier * sd;
        res.lower[i] = mean - stdDevMultiplier * sd;
    }
    return res;
}

SupportResistance IndicatorEngine::computeSupportResistance(const QVector<Candle> &candles)
{
    SupportResistance sr;
    if (candles.size() < 5)
        return sr;
    sr.support = candles.first().low;
    sr.resistance = candles.first().high;
    for (const auto &c : candles) {
        if (!std::isfinite(c.low) || !std::isfinite(c.high)) continue;
        sr.support = qMin(sr.support, c.low);
        sr.resistance = qMax(sr.resistance, c.high);
    }
    sr.valid = std::isfinite(sr.support) && std::isfinite(sr.resistance) && sr.resistance > sr.support;
    return sr;
}

} // namespace Zethropol::LiveMarket

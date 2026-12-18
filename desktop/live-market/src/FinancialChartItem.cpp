#include "FinancialChartItem.h"
#include "IndicatorEngine.h"

#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

namespace Zethropol::LiveMarket {

FinancialChartItem::FinancialChartItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setAntialiasing(true);
    setAcceptHoverEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
}

void FinancialChartItem::setCandles(const QVariantList &list)
{
    m_candlesVar = list;
    m_candles.clear();
    m_candles.reserve(list.size());
    for (const auto &v : list) {
        const QVariantMap m = v.toMap();
        const double o = m.value(QStringLiteral("o")).toDouble();
        const double h = m.value(QStringLiteral("h")).toDouble();
        const double l = m.value(QStringLiteral("l")).toDouble();
        const double c = m.value(QStringLiteral("c")).toDouble();
        const double vol = m.value(QStringLiteral("v")).toDouble();
        if (!std::isfinite(o) || !std::isfinite(h) || !std::isfinite(l) || !std::isfinite(c) || h < l)
            continue;
        m_candles.push_back({
            m.value(QStringLiteral("t")).toLongLong(),
            o, h, l, c,
            std::isfinite(vol) ? vol : 0.0,
        });
    }
    constexpr int kMaxRenderCandles = 300;
    if (m_candles.size() > kMaxRenderCandles) {
        QVector<Candle> bucketed;
        bucketed.reserve(kMaxRenderCandles);
        const double stride = static_cast<double>(m_candles.size()) / static_cast<double>(kMaxRenderCandles);
        for (int b = 0; b < kMaxRenderCandles; ++b) {
            const int start = static_cast<int>(b * stride);
            const int end = qMin(m_candles.size(), static_cast<int>((b + 1) * stride));
            if (start >= end) continue;
            Candle agg = m_candles[start];
            agg.close = m_candles[end - 1].close;
            for (int i = start + 1; i < end; ++i) {
                agg.high = qMax(agg.high, m_candles[i].high);
                agg.low = qMin(agg.low, m_candles[i].low);
                agg.volume += m_candles[i].volume;
            }
            bucketed.push_back(agg);
        }
        m_candles = std::move(bucketed);
    }
    m_panOffset = 0;
    emit candlesChanged();
    update();
}

void FinancialChartItem::setSymbol(const QString &symbol) { if (m_symbol != symbol) { m_symbol = symbol; emit symbolChanged(); update(); } }
void FinancialChartItem::setChartType(const QString &type) { if (m_chartType != type) { m_chartType = type; emit chartConfigChanged(); update(); } }
void FinancialChartItem::setDemoMode(bool demo) { if (m_demoMode != demo) { m_demoMode = demo; emit demoModeChanged(); update(); } }
void FinancialChartItem::setShowSma(bool show) { if (m_showSma != show) { m_showSma = show; emit chartConfigChanged(); update(); } }
void FinancialChartItem::setShowEma(bool show) { if (m_showEma != show) { m_showEma = show; emit chartConfigChanged(); update(); } }
void FinancialChartItem::setShowBollinger(bool show) { if (m_showBollinger != show) { m_showBollinger = show; emit chartConfigChanged(); update(); } }
void FinancialChartItem::setShowSupportResistance(bool show) { if (m_showSupportResistance != show) { m_showSupportResistance = show; emit chartConfigChanged(); update(); } }
void FinancialChartItem::setShowVolume(bool show) { if (m_showVolume != show) { m_showVolume = show; emit chartConfigChanged(); update(); } }
void FinancialChartItem::setSubPanelMode(const QString &mode) { if (m_subPanelMode != mode) { m_subPanelMode = mode; emit chartConfigChanged(); update(); } }

void FinancialChartItem::resetPan()
{
    m_panOffset = 0;
    update();
}

void FinancialChartItem::hoverMoveEvent(QHoverEvent *event)
{
    m_hoverActive = true;
    m_hoverPos = event->position();
    update();
}

void FinancialChartItem::hoverLeaveEvent(QHoverEvent *)
{
    m_hoverActive = false;
    if (!m_hoveredSummary.isEmpty()) {
        m_hoveredSummary.clear();
        emit hoverChanged();
    }
    update();
}

void FinancialChartItem::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStartX = event->position().x();
    }
}

void FinancialChartItem::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && !m_candles.isEmpty()) {
        const qreal dx = event->position().x() - m_dragStartX;
        if (std::abs(dx) >= 12.0) {
            const int delta = static_cast<int>(dx / 12.0);
            m_panOffset = qBound(0, m_panOffset + delta, qMax(0, m_candles.size() - 10));
            m_dragStartX = event->position().x();
            update();
        }
    }
}

void FinancialChartItem::mouseReleaseEvent(QMouseEvent *)
{
    m_dragging = false;
}

void FinancialChartItem::paint(QPainter *painter)
{
    const QRectF r = boundingRect();
    if (r.width() <= 4.0 || r.height() <= 4.0)
        return;

    painter->fillRect(r, QColor(QStringLiteral("#0B132B")));

    const bool hasSub = (m_subPanelMode == QStringLiteral("rsi") || m_subPanelMode == QStringLiteral("macd"));
    const qreal subH = hasSub ? qMin(68.0, r.height() * 0.28) : 0.0;
    const qreal padL = 14.0;
    const qreal padR = 62.0;
    const qreal padT = 24.0;
    const qreal padB = 18.0 + subH;
    const QRectF plot(padL, padT, qMax(10.0, r.width() - padL - padR), qMax(20.0, r.height() - padT - padB));

    painter->setPen(QPen(QColor(255, 255, 255, 22), 1.0));
    for (int i = 0; i <= 4; ++i) {
        const qreal y = plot.top() + plot.height() * (i / 4.0);
        painter->drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }

    if (m_candles.isEmpty()) {
        painter->setPen(QColor(QStringLiteral("#8FA6D1")));
        painter->drawText(plot, Qt::AlignCenter, QStringLiteral("Grafik verisi bekleniyor…"));
        return;
    }

    const int endIdx = qMax(1, m_candles.size() - m_panOffset);
    const int viewCount = qMin(endIdx, 80);
    const int startIdx = qMax(0, endIdx - viewCount);
    const QVector<Candle> view = m_candles.mid(startIdx, endIdx - startIdx);

    double minP = view.first().low;
    double maxP = view.first().high;
    double maxVol = 1.0;
    for (const auto &c : view) {
        minP = qMin(minP, c.low);
        maxP = qMax(maxP, c.high);
        maxVol = qMax(maxVol, c.volume);
    }
    const double span = qMax(1e-6, maxP - minP);
    auto yFor = [&](double price) -> qreal {
        return plot.bottom() - ((price - minP) / span) * plot.height();
    };

    const qreal step = plot.width() / static_cast<qreal>(view.size());
    const qreal bodyW = qMax(2.0, step * 0.6);

    // Volume bars at bottom of main plot
    if (m_showVolume) {
        for (int i = 0; i < view.size(); ++i) {
            const qreal vh = (view[i].volume / maxVol) * (plot.height() * 0.18);
            const qreal cx = plot.left() + step * (i + 0.5);
            painter->fillRect(QRectF(cx - bodyW * 0.4, plot.bottom() - vh, bodyW * 0.8, vh), QColor(41, 121, 255, 65));
        }
    }

    const QColor bullColor(QStringLiteral("#00E5FF"));
    const QColor bearColor(QStringLiteral("#FF5370"));

    if (m_chartType == QStringLiteral("line") || m_chartType == QStringLiteral("area")) {
        QPainterPath linePath;
        for (int i = 0; i < view.size(); ++i) {
            const QPointF pt(plot.left() + step * (i + 0.5), yFor(view[i].close));
            if (i == 0) linePath.moveTo(pt);
            else linePath.lineTo(pt);
        }
        if (m_chartType == QStringLiteral("area")) {
            QPainterPath areaPath = linePath;
            areaPath.lineTo(plot.left() + step * (view.size() - 0.5), plot.bottom());
            areaPath.lineTo(plot.left() + step * 0.5, plot.bottom());
            areaPath.closeSubpath();
            painter->fillPath(areaPath, QColor(0, 229, 255, 40));
        }
        painter->setPen(QPen(bullColor, 2.0));
        painter->drawPath(linePath);
    } else {
        for (int i = 0; i < view.size(); ++i) {
            const auto &c = view[i];
            const qreal cx = plot.left() + step * (i + 0.5);
            const bool bull = c.close >= c.open;
            const QColor col = bull ? bullColor : bearColor;
            painter->setPen(QPen(col, 1.2));
            painter->drawLine(QPointF(cx, yFor(c.high)), QPointF(cx, yFor(c.low)));
            const qreal top = qMin(yFor(c.open), yFor(c.close));
            const qreal h = qMax(1.5, std::abs(yFor(c.close) - yFor(c.open)));
            painter->fillRect(QRectF(cx - bodyW * 0.5, top, bodyW, h), col);
        }
    }

    auto drawSeries = [&](const QVector<double> &series, const QColor &col, qreal width) {
        QPainterPath path;
        bool started = false;
        for (int i = 0; i < series.size(); ++i) {
            if (std::isnan(series[i])) continue;
            const QPointF pt(plot.left() + step * (i + 0.5), yFor(series[i]));
            if (!started) { path.moveTo(pt); started = true; }
            else path.lineTo(pt);
        }
        if (started) {
            painter->setPen(QPen(col, width));
            painter->drawPath(path);
        }
    };

    if (m_showSma && view.size() >= 7)
        drawSeries(IndicatorEngine::computeSma(view, 7), QColor(QStringLiteral("#8055D9")), 1.6);
    if (m_showEma && view.size() >= 9)
        drawSeries(IndicatorEngine::computeEma(view, 9), QColor(QStringLiteral("#FFB84D")), 1.6);
    if (m_showBollinger && view.size() >= 20) {
        const auto bb = IndicatorEngine::computeBollinger(view, 20, 2.0);
        drawSeries(bb.upper, QColor(41, 121, 255, 180), 1.1);
        drawSeries(bb.lower, QColor(41, 121, 255, 180), 1.1);
    }
    if (m_showSupportResistance) {
        const auto sr = IndicatorEngine::computeSupportResistance(view);
        if (sr.valid) {
            painter->setPen(QPen(QColor(QStringLiteral("#00E5FF")), 1.0, Qt::DashLine));
            painter->drawLine(QPointF(plot.left(), yFor(sr.support)), QPointF(plot.right(), yFor(sr.support)));
            painter->setPen(QPen(QColor(QStringLiteral("#FF5370")), 1.0, Qt::DashLine));
            painter->drawLine(QPointF(plot.left(), yFor(sr.resistance)), QPointF(plot.right(), yFor(sr.resistance)));
        }
    }

    // Sub-panel (RSI or MACD)
    if (hasSub) {
        const QRectF subRect(padL, plot.bottom() + 8.0, plot.width(), subH - 12.0);
        painter->fillRect(subRect, QColor(QStringLiteral("#050A18")));
        painter->setPen(QColor(QStringLiteral("#1E305F")));
        painter->drawRect(subRect);
        if (m_subPanelMode == QStringLiteral("rsi") && view.size() > 14) {
            const auto rsi = IndicatorEngine::computeRsi(view, 14);
            QPainterPath p;
            bool started = false;
            for (int i = 0; i < rsi.size(); ++i) {
                if (std::isnan(rsi[i])) continue;
                const QPointF pt(subRect.left() + step * (i + 0.5), subRect.bottom() - (rsi[i] / 100.0) * subRect.height());
                if (!started) { p.moveTo(pt); started = true; }
                else p.lineTo(pt);
            }
            painter->setPen(QPen(QColor(QStringLiteral("#00E5FF")), 1.4));
            painter->drawPath(p);
        } else if (m_subPanelMode == QStringLiteral("macd") && view.size() >= 26) {
            const auto macd = IndicatorEngine::computeMacd(view);
            double maxAbs = 1e-6;
            for (double v : macd.macdLine) if (!std::isnan(v)) maxAbs = qMax(maxAbs, std::abs(v));
            const qreal midY = subRect.center().y();
            for (int i = 0; i < macd.histogram.size(); ++i) {
                if (std::isnan(macd.histogram[i])) continue;
                const qreal h = (macd.histogram[i] / maxAbs) * (subRect.height() * 0.45);
                const qreal cx = subRect.left() + step * (i + 0.5);
                painter->fillRect(QRectF(cx - 1.5, h >= 0 ? midY - h : midY, 3.0, std::abs(h)),
                                  h >= 0 ? bullColor : bearColor);
            }
        }
    }

    // Crosshair & Hover OHLC summary
    if (m_hoverActive && plot.contains(m_hoverPos)) {
        painter->setPen(QPen(QColor(255, 255, 255, 110), 1.0, Qt::DotLine));
        painter->drawLine(QPointF(m_hoverPos.x(), plot.top()), QPointF(m_hoverPos.x(), plot.bottom()));
        painter->drawLine(QPointF(plot.left(), m_hoverPos.y()), QPointF(plot.right(), m_hoverPos.y()));
        const int idx = qBound(0, static_cast<int>((m_hoverPos.x() - plot.left()) / step), view.size() - 1);
        const auto &hc = view[idx];
        const QString summary = QStringLiteral("O:%1 H:%2 L:%3 C:%4 V:%5")
                                    .arg(hc.open, 0, 'f', 2)
                                    .arg(hc.high, 0, 'f', 2)
                                    .arg(hc.low, 0, 'f', 2)
                                    .arg(hc.close, 0, 'f', 2)
                                    .arg(hc.volume, 0, 'f', 0);
        if (m_hoveredSummary != summary) {
            m_hoveredSummary = summary;
            emit hoverChanged();
        }
    }

    // Labels
    painter->setPen(QColor(QStringLiteral("#9FB3D9")));
    QFont f = painter->font();
    f.setPointSize(8);
    painter->setFont(f);
    painter->drawText(QRectF(plot.right() + 4, plot.top() - 6, padR - 6, 14), Qt::AlignLeft | Qt::AlignVCenter, QString::number(maxP, 'f', 2));
    painter->drawText(QRectF(plot.right() + 4, plot.bottom() - 8, padR - 6, 14), Qt::AlignLeft | Qt::AlignVCenter, QString::number(minP, 'f', 2));

    painter->setPen(QColor(QStringLiteral("#E6F1FF")));
    const QString header = m_symbol
        + (m_candles.isEmpty() ? QStringLiteral("  [BEKLEMEDE]") : QStringLiteral("  [CANLI]"))
        + (m_hoveredSummary.isEmpty() ? QString() : (QStringLiteral("  •  ") + m_hoveredSummary));
    painter->drawText(QRectF(padL, 4, plot.width(), 18), Qt::AlignLeft | Qt::AlignVCenter, header);
}

} // namespace Zethropol::LiveMarket

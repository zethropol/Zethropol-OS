#pragma once

#include "MarketTypes.h"
#include <QQuickPaintedItem>
#include <QVariantList>

namespace Zethropol::LiveMarket {

class FinancialChartItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantList candles READ candles WRITE setCandles NOTIFY candlesChanged)
    Q_PROPERTY(QString symbol READ symbol WRITE setSymbol NOTIFY symbolChanged)
    Q_PROPERTY(QString chartType READ chartType WRITE setChartType NOTIFY chartConfigChanged)
    Q_PROPERTY(bool demoMode READ demoMode WRITE setDemoMode NOTIFY demoModeChanged)
    Q_PROPERTY(bool showSma READ showSma WRITE setShowSma NOTIFY chartConfigChanged)
    Q_PROPERTY(bool showEma READ showEma WRITE setShowEma NOTIFY chartConfigChanged)
    Q_PROPERTY(bool showBollinger READ showBollinger WRITE setShowBollinger NOTIFY chartConfigChanged)
    Q_PROPERTY(bool showSupportResistance READ showSupportResistance WRITE setShowSupportResistance NOTIFY chartConfigChanged)
    Q_PROPERTY(bool showVolume READ showVolume WRITE setShowVolume NOTIFY chartConfigChanged)
    Q_PROPERTY(QString subPanelMode READ subPanelMode WRITE setSubPanelMode NOTIFY chartConfigChanged)
    Q_PROPERTY(QString hoveredSummary READ hoveredSummary NOTIFY hoverChanged)

public:
    explicit FinancialChartItem(QQuickItem *parent = nullptr);

    QVariantList candles() const { return m_candlesVar; }
    void setCandles(const QVariantList &list);

    QString symbol() const { return m_symbol; }
    void setSymbol(const QString &symbol);

    QString chartType() const { return m_chartType; }
    void setChartType(const QString &type);

    bool demoMode() const { return m_demoMode; }
    void setDemoMode(bool demo);

    bool showSma() const { return m_showSma; }
    void setShowSma(bool show);
    bool showEma() const { return m_showEma; }
    void setShowEma(bool show);
    bool showBollinger() const { return m_showBollinger; }
    void setShowBollinger(bool show);
    bool showSupportResistance() const { return m_showSupportResistance; }
    void setShowSupportResistance(bool show);
    bool showVolume() const { return m_showVolume; }
    void setShowVolume(bool show);
    QString subPanelMode() const { return m_subPanelMode; }
    void setSubPanelMode(const QString &mode);
    QString hoveredSummary() const { return m_hoveredSummary; }

    Q_INVOKABLE void resetPan();
    void paint(QPainter *painter) override;

signals:
    void candlesChanged();
    void symbolChanged();
    void demoModeChanged();
    void chartConfigChanged();
    void hoverChanged();

protected:
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QVariantList m_candlesVar;
    QVector<Candle> m_candles;
    QString m_symbol;
    QString m_chartType = QStringLiteral("candlestick"); // candlestick, line, area
    bool m_demoMode = false;
    bool m_showSma = true;
    bool m_showEma = false;
    bool m_showBollinger = false;
    bool m_showSupportResistance = false;
    bool m_showVolume = true;
    QString m_subPanelMode = QStringLiteral("none"); // none, rsi, macd

    bool m_hoverActive = false;
    QPointF m_hoverPos;
    QString m_hoveredSummary;
    bool m_dragging = false;
    qreal m_dragStartX = 0.0;
    int m_panOffset = 0;
};

} // namespace Zethropol::LiveMarket

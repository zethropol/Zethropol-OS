#pragma once

#include "MarketTypes.h"
#include <QObject>
#include <QVector>

namespace Zethropol::LiveMarket {

class AlertEngine : public QObject {
    Q_OBJECT
public:
    explicit AlertEngine(QObject *parent = nullptr);

    // Evaluates enabled alerts against fresh, valid quotes.
    // Skips stale (> maxAgeSec) or invalid (non-finite / <= 0) quotes and respects per-alert cooldown.
    QVector<AlertRule> evaluate(
        const QVector<Quote> &quotes,
        QVector<AlertRule> &rules,
        const QDateTime &nowUtc = QDateTime::currentDateTimeUtc(),
        int maxAgeSec = 120);

    static void dispatchDesktopNotification(const QString &title, const QString &body);

signals:
    void alertTriggered(int alertId, const QString &symbol, const QString &message);
};

} // namespace Zethropol::LiveMarket

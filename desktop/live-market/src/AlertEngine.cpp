#include "AlertEngine.h"

#ifdef ZETHROPOL_HAS_KNOTIFICATIONS
#include <KNotification>
#endif
#include <QHash>
#include <cmath>

namespace Zethropol::LiveMarket {

AlertEngine::AlertEngine(QObject *parent) : QObject(parent) {}

QVector<AlertRule> AlertEngine::evaluate(
    const QVector<Quote> &quotes,
    QVector<AlertRule> &rules,
    const QDateTime &nowUtc,
    int maxAgeSec)
{
    QHash<QString, Quote> bySymbol;
    for (const auto &q : quotes) {
        if (!std::isfinite(q.price) || q.price <= 0.0 || !q.timestampUtc.isValid())
            continue;
        if (q.timestampUtc.secsTo(nowUtc) > maxAgeSec)
            continue;
        bySymbol.insert(q.symbol, q);
    }

    QVector<AlertRule> fired;
    for (auto &rule : rules) {
        if (!rule.enabled)
            continue;
        if (rule.lastTriggeredUtc.isValid() && rule.lastTriggeredUtc.secsTo(nowUtc) < rule.cooldownSec)
            continue;
        const auto it = bySymbol.constFind(rule.symbol);
        if (it == bySymbol.constEnd())
            continue;
        const Quote &q = it.value();

        bool matched = false;
        QString msg;
        if (rule.condition == QStringLiteral("above") && q.price >= rule.threshold) {
            matched = true;
            msg = QStringLiteral("%1 fiyatı %2 üzerine çıktı (Güncel: %3)").arg(q.symbol).arg(rule.threshold, 0, 'f', 2).arg(q.price, 0, 'f', 2);
        } else if (rule.condition == QStringLiteral("below") && q.price <= rule.threshold) {
            matched = true;
            msg = QStringLiteral("%1 fiyatı %2 altına indi (Güncel: %3)").arg(q.symbol).arg(rule.threshold, 0, 'f', 2).arg(q.price, 0, 'f', 2);
        } else if (rule.condition == QStringLiteral("pct_change") && std::abs(q.changePercent24h) >= std::abs(rule.threshold)) {
            matched = true;
            msg = QStringLiteral("%1 değişim eşiği aşıldı: %2%").arg(q.symbol).arg(q.changePercent24h, 0, 'f', 2);
        }

        if (matched) {
            rule.lastTriggeredUtc = nowUtc;
            fired.push_back(rule);
            emit alertTriggered(rule.id, rule.symbol, msg);
        }
    }
    return fired;
}

void AlertEngine::dispatchDesktopNotification(const QString &title, const QString &body)
{
#ifdef ZETHROPOL_HAS_KNOTIFICATIONS
    auto *n = new KNotification(QStringLiteral("priceAlert"));
    n->setComponentName(QStringLiteral("zethropol-live-market"));
    n->setTitle(title);
    n->setText(body);
    n->sendEvent();
#else
    Q_UNUSED(title);
    Q_UNUSED(body);
#endif
}

} // namespace Zethropol::LiveMarket

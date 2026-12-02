#include "WidgetScalingController.h"

#include <algorithm>

namespace zethropol::scaling {

WidgetScalingController::WidgetScalingController(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_store(configDir)
{
    m_store.load(&m_config, nullptr);
    m_statusBanner = QStringLiteral("Konteyner: %1x%2 | Ölçek: %3% | Yazı: %4% | Etkin: %5x")
                         .arg(m_containerWidth)
                         .arg(m_containerHeight)
                         .arg(qRound(m_config.userScaleMultiplier * 100.0))
                         .arg(qRound(m_config.textScale * 100.0))
                         .arg(effectiveScale(), 0, 'f', 2);
}

WidgetMetrics WidgetScalingController::currentMetrics() const
{
    return computeDynamicMetrics(QStringLiteral("generic"), m_containerWidth, m_containerHeight, m_config);
}

QVariantMap WidgetScalingController::metricsForContainer(const QString &widgetId, int width, int height) const
{
    return computeDynamicMetrics(widgetId, width, height, m_config).toVariantMap();
}

int WidgetScalingController::px(int basePx, int minPx) const
{
    return std::max(minPx, static_cast<int>(qRound(static_cast<double>(basePx) * effectiveScale())));
}

int WidgetScalingController::sp(int basePx, int minPx) const
{
    return std::max(minPx, static_cast<int>(qRound(static_cast<double>(basePx) * effectiveTextScale())));
}

QVariantList WidgetScalingController::allWidgetMetrics() const
{
    static const QStringList kWidgets = {
        QStringLiteral("todo"),
        QStringLiteral("notes"),
        QStringLiteral("quick-launch"),
        QStringLiteral("quick-access")
    };
    QVariantList list;
    for (const QString &w : kWidgets) {
        QVariantMap map = metricsForContainer(w, m_containerWidth, m_containerHeight);
        if (w == QStringLiteral("todo")) map.insert(QStringLiteral("title"), QStringLiteral("Yapılacaklar Listesi"));
        else if (w == QStringLiteral("notes")) map.insert(QStringLiteral("title"), QStringLiteral("Notlar"));
        else if (w == QStringLiteral("quick-launch")) map.insert(QStringLiteral("title"), QStringLiteral("Hızlı Başlat"));
        else if (w == QStringLiteral("quick-access")) map.insert(QStringLiteral("title"), QStringLiteral("Hızlı Erişim"));
        list.append(map);
    }
    return list;
}

bool WidgetScalingController::setAutoFit(bool enabled)
{
    m_config.autoFit = enabled;
    QString err;
    if (!m_store.save(m_config, &err)) {
        m_statusBanner = QStringLiteral("Kayıt hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = QStringLiteral("Otomatik boyut uyumu %1 (etkin: %2x).")
                         .arg(enabled ? QStringLiteral("açıldı") : QStringLiteral("kapatıldı"))
                         .arg(effectiveScale(), 0, 'f', 2);
    emit stateChanged();
    return true;
}

bool WidgetScalingController::setUserScaleMultiplier(double multiplier)
{
    m_config.userScaleMultiplier = std::clamp(multiplier, 0.40, 1.50);
    QString err;
    if (!m_store.save(m_config, &err)) {
        m_statusBanner = QStringLiteral("Kayıt hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = QStringLiteral("Genel ölçek çarpanı %%1 olarak atomik kaydedildi (etkin: %2x).")
                         .arg(qRound(m_config.userScaleMultiplier * 100.0))
                         .arg(effectiveScale(), 0, 'f', 2);
    emit stateChanged();
    return true;
}

bool WidgetScalingController::setTextScale(double scale)
{
    m_config.textScale = std::clamp(scale, 0.40, 1.50);
    QString err;
    if (!m_store.save(m_config, &err)) {
        m_statusBanner = QStringLiteral("Kayıt hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = QStringLiteral("Yazı/ölçek çarpanı %%1 olarak atomik kaydedildi (yazı: %2/%3 px).")
                         .arg(qRound(m_config.textScale * 100.0))
                         .arg(headerFontSize())
                         .arg(bodyFontSize());
    emit stateChanged();
    return true;
}

void WidgetScalingController::setContainerSize(int width, int height)
{
    m_containerWidth = std::max(140, width);
    m_containerHeight = std::max(120, height);
    m_statusBanner = QStringLiteral("Konteyner: %1x%2 px | Etkin ölçek: %3x | Yazı: %4/%5 px")
                         .arg(m_containerWidth)
                         .arg(m_containerHeight)
                         .arg(effectiveScale(), 0, 'f', 2)
                         .arg(headerFontSize())
                         .arg(bodyFontSize());
    emit stateChanged();
}

} // namespace zethropol::scaling

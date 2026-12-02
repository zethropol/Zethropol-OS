#include "WidgetScalingController.h"

#include <QGuiApplication>
#include <QScreen>
#include <algorithm>

namespace zethropol::scaling {

WidgetScalingController::WidgetScalingController(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_store(configDir)
{
    m_store.load(&m_config, nullptr);
    detectPrimaryScreen();
    m_statusBanner = QStringLiteral("Aktif ekran: %1x%2 | Profil: %3 (%4)")
                         .arg(m_screenWidth)
                         .arg(m_screenHeight)
                         .arg(profile(), effectiveProfile());
}

void WidgetScalingController::detectPrimaryScreen()
{
    if (QScreen *scr = QGuiApplication::primaryScreen()) {
        const QSize sz = scr->size();
        if (sz.width() >= 320 && sz.height() >= 240) {
            m_screenWidth = sz.width();
            m_screenHeight = sz.height();
            return;
        }
    }
    m_screenWidth = 1366;
    m_screenHeight = 768;
}

WidgetMetrics WidgetScalingController::currentGenericMetrics() const
{
    return computeWidgetMetrics(QStringLiteral("generic"), m_screenWidth, m_screenHeight, m_config);
}

QString WidgetScalingController::effectiveProfile() const
{
    return profileToString(currentGenericMetrics().effectiveProfile);
}

bool WidgetScalingController::isCompact() const
{
    return currentGenericMetrics().isCompact;
}

double WidgetScalingController::scaleFactor() const
{
    return currentGenericMetrics().scaleFactor;
}

int WidgetScalingController::maxWidgetWidth() const
{
    return currentGenericMetrics().maxWidth;
}

int WidgetScalingController::maxWidgetHeight() const
{
    return currentGenericMetrics().maxHeight;
}

int WidgetScalingController::cardPadding() const
{
    return currentGenericMetrics().cardPadding;
}

int WidgetScalingController::itemSpacing() const
{
    return currentGenericMetrics().itemSpacing;
}

int WidgetScalingController::headerFontSize() const
{
    return currentGenericMetrics().headerFontSize;
}

int WidgetScalingController::bodyFontSize() const
{
    return currentGenericMetrics().bodyFontSize;
}

QVariantMap WidgetScalingController::metricsForWidget(const QString &widgetId) const
{
    return computeWidgetMetrics(widgetId, m_screenWidth, m_screenHeight, m_config).toVariantMap();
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
        QVariantMap map = metricsForWidget(w);
        if (w == QStringLiteral("todo")) map.insert(QStringLiteral("title"), QStringLiteral("Yapılacaklar Listesi"));
        else if (w == QStringLiteral("notes")) map.insert(QStringLiteral("title"), QStringLiteral("Notlar"));
        else if (w == QStringLiteral("quick-launch")) map.insert(QStringLiteral("title"), QStringLiteral("Hızlı Başlat"));
        else if (w == QStringLiteral("quick-access")) map.insert(QStringLiteral("title"), QStringLiteral("Hızlı Erişim"));
        list.append(map);
    }
    return list;
}

bool WidgetScalingController::setProfile(const QString &profileStr)
{
    m_config.profile = profileFromString(profileStr);
    QString err;
    if (!m_store.save(m_config, &err)) {
        m_statusBanner = QStringLiteral("Kayıt hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = QStringLiteral("Profil '%1' olarak atomik kaydedildi (etkin: %2, %3x%4).")
                         .arg(profile(), effectiveProfile())
                         .arg(m_screenWidth)
                         .arg(m_screenHeight);
    emit stateChanged();
    return true;
}

bool WidgetScalingController::setPanelReservePx(int px)
{
    m_config.panelReservePx = std::clamp(px, 0, 200);
    QString err;
    if (!m_store.save(m_config, &err)) {
        m_statusBanner = QStringLiteral("Kayıt hatası: %1").arg(err);
        emit stateChanged();
        return false;
    }
    m_statusBanner = QStringLiteral("Panel boşluğu %1px olarak kaydedildi.").arg(m_config.panelReservePx);
    emit stateChanged();
    return true;
}

void WidgetScalingController::setSimulatedScreenSize(int width, int height)
{
    m_screenWidth = std::max(320, width);
    m_screenHeight = std::max(240, height);
    m_statusBanner = QStringLiteral("Önizleme çözünürlüğü: %1x%2 | Etkin profil: %3")
                         .arg(m_screenWidth)
                         .arg(m_screenHeight)
                         .arg(effectiveProfile());
    emit stateChanged();
}

void WidgetScalingController::resetToPrimaryScreen()
{
    detectPrimaryScreen();
    m_statusBanner = QStringLiteral("Birincil ekran algılandı: %1x%2 | Etkin profil: %3")
                         .arg(m_screenWidth)
                         .arg(m_screenHeight)
                         .arg(effectiveProfile());
    emit stateChanged();
}

} // namespace zethropol::scaling

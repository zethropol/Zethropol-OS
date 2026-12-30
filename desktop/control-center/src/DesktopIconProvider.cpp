#include "DesktopIconProvider.h"

#include <QColor>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QUrl>

#include <algorithm>

namespace {

QIcon resolveDesktopIcon(const QString &rawSpec)
{
    const QString spec = rawSpec.trimmed();
    if (spec.isEmpty()) {
        return {};
    }

    // 1. Direct file path in .desktop Icon= field
    if (spec.startsWith(QLatin1Char('/')) && QFileInfo::exists(spec)) {
        QIcon direct(spec);
        if (!direct.isNull()) {
            return direct;
        }
    }

    // 2. Standard freedesktop icon theme lookup
    QIcon themed = QIcon::fromTheme(spec);
    if (!themed.isNull()) {
        return themed;
    }

    // 3. Fallback search in /usr/share/pixmaps and hicolor apps directories
    static const QStringList kExtensions = {
        QStringLiteral(".png"),
        QStringLiteral(".svg"),
        QStringLiteral(".xpm"),
    };
    static const QStringList kSearchDirs = {
        QStringLiteral("/usr/share/icons/hicolor/256x256/apps"),
        QStringLiteral("/usr/share/icons/hicolor/128x128/apps"),
        QStringLiteral("/usr/share/icons/hicolor/64x64/apps"),
        QStringLiteral("/usr/share/icons/hicolor/48x48/apps"),
        QStringLiteral("/usr/share/icons/hicolor/scalable/apps"),
        QStringLiteral("/usr/share/pixmaps"),
    };

    const bool hasExt = spec.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)
                        || spec.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)
                        || spec.endsWith(QStringLiteral(".xpm"), Qt::CaseInsensitive);

    for (const QString &dir : kSearchDirs) {
        if (hasExt) {
            const QString candidate = dir + QLatin1Char('/') + spec;
            if (QFileInfo::exists(candidate)) {
                QIcon icon(candidate);
                if (!icon.isNull()) {
                    return icon;
                }
            }
        } else {
            for (const QString &ext : kExtensions) {
                const QString candidate = dir + QLatin1Char('/') + spec + ext;
                if (QFileInfo::exists(candidate)) {
                    QIcon icon(candidate);
                    if (!icon.isNull()) {
                        return icon;
                    }
                }
            }
        }
    }

    return {};
}

QPixmap makeFallbackPixmap(const QSize &targetSize)
{
    QPixmap pm(targetSize);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(QColor(QStringLiteral("#182963")));
    p.setPen(QColor(QStringLiteral("#00E5FF")));
    p.drawRoundedRect(pm.rect().adjusted(2, 2, -2, -2), 6, 6);
    p.setPen(QColor(QStringLiteral("#DCE3EB")));
    p.drawText(pm.rect(), Qt::AlignCenter, QStringLiteral("APP"));
    return pm;
}

} // namespace

DesktopIconProvider::DesktopIconProvider()
    : QQuickImageProvider(QQuickImageProvider::Pixmap)
{
}

QPixmap DesktopIconProvider::requestPixmap(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int w = requestedSize.width() > 0 ? std::clamp(requestedSize.width(), 16, 128) : 32;
    const int h = requestedSize.height() > 0 ? std::clamp(requestedSize.height(), 16, 128) : 32;
    const QSize targetSize(w, h);

    const QString decoded = QUrl::fromPercentEncoding(id.toUtf8());
    QIcon icon = resolveDesktopIcon(decoded);
    if (icon.isNull()) {
        icon = QIcon::fromTheme(QStringLiteral("application-x-executable"));
    }

    QPixmap pm = icon.isNull() ? makeFallbackPixmap(targetSize) : icon.pixmap(targetSize);
    if (pm.isNull()) {
        pm = makeFallbackPixmap(targetSize);
    }

    if (size) {
        *size = pm.size();
    }
    return pm;
}

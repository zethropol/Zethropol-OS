#include "ui/QrCodeImageProvider.h"

#include <QUrl>

#if defined(ZETHROPOL_HAS_QRENCODE) && ZETHROPOL_HAS_QRENCODE
#include <qrencode.h>
#endif

namespace zethropol::devicecenter {

QrCodeImageProvider::QrCodeImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

bool QrCodeImageProvider::isBackendAvailable() noexcept
{
#if defined(ZETHROPOL_HAS_QRENCODE) && ZETHROPOL_HAS_QRENCODE
    return true;
#else
    return false;
#endif
}

QImage QrCodeImageProvider::renderPayload(const QString &payload, int targetSize)
{
    const QString trimmed = payload.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 2048) {
        return {};
    }

#if defined(ZETHROPOL_HAS_QRENCODE) && ZETHROPOL_HAS_QRENCODE
    const QByteArray utf8 = trimmed.toUtf8();
    QRcode *qr = QRcode_encodeString(utf8.constData(), 0, QR_ECLEVEL_M, QR_MODE_8, 1);
    if (!qr || qr->width <= 0 || !qr->data) {
        if (qr) {
            QRcode_free(qr);
        }
        return {};
    }

    const int modules = qr->width;
    const int quietZone = 4;
    const int totalModules = modules + (quietZone * 2);
    const int safeSize = qBound(totalModules, targetSize > 0 ? targetSize : 240, 1024);
    const int scale = qMax(1, safeSize / totalModules);
    const int imgDim = totalModules * scale;

    QImage img(imgDim, imgDim, QImage::Format_RGB32);
    img.fill(Qt::white);

    for (int y = 0; y < modules; ++y) {
        for (int x = 0; x < modules; ++x) {
            const bool isDark = (qr->data[y * modules + x] & 0x01) != 0;
            if (!isDark) {
                continue;
            }
            const int px0 = (x + quietZone) * scale;
            const int py0 = (y + quietZone) * scale;
            for (int dy = 0; dy < scale; ++dy) {
                QRgb *row = reinterpret_cast<QRgb *>(img.scanLine(py0 + dy));
                for (int dx = 0; dx < scale; ++dx) {
                    row[px0 + dx] = qRgb(0, 0, 0);
                }
            }
        }
    }

    QRcode_free(qr);
    return img;
#else
    Q_UNUSED(targetSize)
    return {};
#endif
}

QImage QrCodeImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    // Strip optional cache-buster query fragment (?v=...) if present, then percent-decode payload
    const int qPos = id.indexOf(QLatin1Char('?'));
    const QString encoded = (qPos >= 0) ? id.left(qPos) : id;
    const QString decoded = QUrl::fromPercentEncoding(encoded.toUtf8());
    const int dim = (requestedSize.width() > 0 && requestedSize.height() > 0)
        ? qMin(requestedSize.width(), requestedSize.height())
        : 240;

    QImage img = renderPayload(decoded, dim);
    if (size) {
        *size = img.size();
    }
    return img;
}

} // namespace zethropol::devicecenter

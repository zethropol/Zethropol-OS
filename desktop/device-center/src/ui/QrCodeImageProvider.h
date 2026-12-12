#pragma once

#include <QImage>
#include <QQuickImageProvider>
#include <QString>

namespace zethropol::devicecenter {

class QrCodeImageProvider final : public QQuickImageProvider {
public:
    QrCodeImageProvider();

    static bool isBackendAvailable() noexcept;
    static QImage renderPayload(const QString &payload, int targetSize = 240);

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};

} // namespace zethropol::devicecenter

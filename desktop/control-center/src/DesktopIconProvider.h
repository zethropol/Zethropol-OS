#pragma once

#include <QQuickImageProvider>

class DesktopIconProvider : public QQuickImageProvider
{
public:
    DesktopIconProvider();

    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requestedSize) override;
};

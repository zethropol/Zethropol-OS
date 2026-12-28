#include "ZepicaDesigner.h"
#include "SdCppBackend.h"

#include <QBuffer>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QPainter>
#include <QStandardPaths>
#include <QTransform>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace zethropol::zepica {

namespace {

QString normalizeLocalPath(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"))) {
        return QUrl(trimmed).toLocalFile();
    }
    return trimmed;
}

QPainter::CompositionMode toQtBlendMode(const QString &label)
{
    if (label.startsWith(QStringLiteral("Multiply"))) return QPainter::CompositionMode_Multiply;
    if (label.startsWith(QStringLiteral("Screen"))) return QPainter::CompositionMode_Screen;
    if (label.startsWith(QStringLiteral("Overlay"))) return QPainter::CompositionMode_Overlay;
    if (label.startsWith(QStringLiteral("Plus"))) return QPainter::CompositionMode_Plus;
    return QPainter::CompositionMode_SourceOver;
}

// Returns [0.0..1.0] soft weight for selective hue range targeting (Fireworks/Photoshop Hue Range style)
double selectiveHueWeight(const QString &rangeLabel, int hueDeg, double sat, int x, int y, int w, int h)
{
    if (rangeLabel == QStringLiteral("Tümü") || rangeLabel.isEmpty()) {
        return 1.0;
    }
    if (sat < 0.16 || hueDeg < 0) {
        return 0.0;
    }

    auto bandWeight = [](int hDeg, int minDeg, int maxDeg, int feather = 12) -> double {
        if (hDeg >= minDeg && hDeg <= maxDeg) return 1.0;
        if (hDeg >= minDeg - feather && hDeg < minDeg) return static_cast<double>(hDeg - (minDeg - feather)) / feather;
        if (hDeg > maxDeg && hDeg <= maxDeg + feather) return static_cast<double>((maxDeg + feather) - hDeg) / feather;
        return 0.0;
    };

    if (rangeLabel == QStringLiteral("Merkez Turkuaz/Camgöbeği")) {
        // Focus on center emblem region (leaves outer ZCI blue spikes untouched)
        if (y < static_cast<int>(h * 0.22) || y > static_cast<int>(h * 0.78)) return 0.0;
        const double dx = (x - w * 0.50) / std::max(1.0, w * 0.50);
        const double dy = (y - h * 0.51) / std::max(1.0, h * 0.50);
        if (dx * dx + dy * dy > 0.42) return 0.0;
        return bandWeight(hueDeg, 160, 196, 10);
    }
    if (rangeLabel == QStringLiteral("Turkuaz / Camgöbeği")) return bandWeight(hueDeg, 160, 198, 12);
    if (rangeLabel == QStringLiteral("Mavi")) return bandWeight(hueDeg, 200, 255, 12);
    if (rangeLabel == QStringLiteral("Yeşil")) return bandWeight(hueDeg, 85, 158, 12);
    if (rangeLabel == QStringLiteral("Sarı")) return bandWeight(hueDeg, 40, 82, 10);
    if (rangeLabel == QStringLiteral("Mor / Magenta")) return bandWeight(hueDeg, 260, 330, 12);
    if (rangeLabel == QStringLiteral("Kırmızı / Turuncu")) {
        return std::max(bandWeight(hueDeg, 0, 38, 10), bandWeight(hueDeg, 335, 360, 10));
    }
    return 1.0;
}

} // namespace

ZepicaDesigner::ZepicaDesigner(QObject *parent)
    : QObject(parent)
{
}

void ZepicaDesigner::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusChanged();
}

QStringList ZepicaDesigner::blendModes() const
{
    return {
        QStringLiteral("Normal (Alpha-Over)"),
        QStringLiteral("Multiply (Çarpma)"),
        QStringLiteral("Screen (Ekran)"),
        QStringLiteral("Overlay (Kaplama)"),
        QStringLiteral("Plus (Parlama / Glow)")
    };
}

QStringList ZepicaDesigner::filterTargets() const
{
    return {
        QStringLiteral("Tüm Görsel"),
        QStringLiteral("Sadece Alt Katman"),
        QStringLiteral("Sadece Üst Katman")
    };
}

QStringList ZepicaDesigner::selectiveColorRanges() const
{
    return {
        QStringLiteral("Tümü"),
        QStringLiteral("Merkez Turkuaz/Camgöbeği"),
        QStringLiteral("Turkuaz / Camgöbeği"),
        QStringLiteral("Mavi"),
        QStringLiteral("Yeşil"),
        QStringLiteral("Kırmızı / Turuncu"),
        QStringLiteral("Sarı"),
        QStringLiteral("Mor / Magenta")
    };
}

void ZepicaDesigner::setOverlayBlendMode(const QString &mode) { if (m_overlayBlendMode != mode) { m_overlayBlendMode = mode; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayScalePct(int pct) { const int c = std::clamp(pct, 10, 150); if (m_overlayScalePct != c) { m_overlayScalePct = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayOffsetX(int dx) { const int c = std::clamp(dx, -400, 400); if (m_overlayOffsetX != c) { m_overlayOffsetX = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayOffsetY(int dy) { const int c = std::clamp(dy, -400, 400); if (m_overlayOffsetY != c) { m_overlayOffsetY = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayRotationDeg(int deg) { const int c = std::clamp(deg, -180, 180); if (m_overlayRotationDeg != c) { m_overlayRotationDeg = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayOpacityPct(int pct) { const int c = std::clamp(pct, 0, 100); if (m_overlayOpacityPct != c) { m_overlayOpacityPct = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayRemoveBg(bool enabled) { if (m_overlayRemoveBg != enabled) { m_overlayRemoveBg = enabled; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setOverlayDropShadow(bool enabled) { if (m_overlayDropShadow != enabled) { m_overlayDropShadow = enabled; emit stateChanged(); rebuildPreview(); } }

void ZepicaDesigner::setFilterTarget(const QString &target) { if (m_filterTarget != target) { m_filterTarget = target; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setSelectiveColorRange(const QString &range) { if (m_selectiveColorRange != range) { m_selectiveColorRange = range; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setHueShiftDeg(int deg) { const int c = std::clamp(deg, -180, 180); if (m_hueShiftDeg != c) { m_hueShiftDeg = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setSaturationPct(int pct) { const int c = std::clamp(pct, 0, 200); if (m_saturationPct != c) { m_saturationPct = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setGamma(double g) { const double c = std::clamp(g, 0.35, 2.50); if (std::abs(m_gamma - c) > 0.005) { m_gamma = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setBrightness(int b) { const int c = std::clamp(b, -100, 100); if (m_brightness != c) { m_brightness = c; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setContrast(int c) { const int cl = std::clamp(c, -100, 100); if (m_contrast != cl) { m_contrast = cl; emit stateChanged(); rebuildPreview(); } }

void ZepicaDesigner::setBaseRemoveBg(bool enabled) { if (m_baseRemoveBg != enabled) { m_baseRemoveBg = enabled; emit stateChanged(); rebuildPreview(); } }
void ZepicaDesigner::setAutoTrimAlpha(bool enabled) { if (m_autoTrimAlpha != enabled) { m_autoTrimAlpha = enabled; emit stateChanged(); rebuildPreview(); } }

bool ZepicaDesigner::loadBaseLayer(const QString &filePathOrUrl)
{
    const QString path = normalizeLocalPath(filePathOrUrl);
    if (path.isEmpty()) return false;
    QImage img(path);
    if (img.isNull()) {
        setStatus(QStringLiteral("Alt katman yüklenemedi: %1").arg(path));
        return false;
    }
    m_baseLayerPath = path;
    m_baseImage = img.convertToFormat(QImage::Format_ARGB32);
    emit stateChanged();
    rebuildPreview();
    setStatus(QStringLiteral("Alt katman yüklendi: %1 (%2×%3)").arg(QFileInfo(path).fileName()).arg(img.width()).arg(img.height()));
    return true;
}

bool ZepicaDesigner::loadOverlayLayer(const QString &filePathOrUrl)
{
    const QString path = normalizeLocalPath(filePathOrUrl);
    if (path.isEmpty()) return false;
    QImage img(path);
    if (img.isNull()) {
        setStatus(QStringLiteral("Üst katman yüklenemedi: %1").arg(path));
        return false;
    }
    m_overlayLayerPath = path;
    m_overlayImage = img.convertToFormat(QImage::Format_ARGB32);
    emit stateChanged();
    rebuildPreview();
    setStatus(QStringLiteral("Üst katman yüklendi: %1 (%2×%3)").arg(QFileInfo(path).fileName()).arg(img.width()).arg(img.height()));
    return true;
}

void ZepicaDesigner::clearOverlayLayer()
{
    m_overlayLayerPath.clear();
    m_overlayImage = QImage();
    emit stateChanged();
    rebuildPreview();
    setStatus(QStringLiteral("Üst katman kaldırıldı."));
}

void ZepicaDesigner::resetAdjustments()
{
    m_overlayBlendMode = QStringLiteral("Normal (Alpha-Over)");
    m_overlayScalePct = 64;
    m_overlayOffsetX = 0;
    m_overlayOffsetY = 0;
    m_overlayRotationDeg = 0;
    m_overlayOpacityPct = 100;
    m_overlayRemoveBg = true;
    m_overlayDropShadow = true;

    m_filterTarget = QStringLiteral("Tüm Görsel");
    m_selectiveColorRange = QStringLiteral("Tümü");
    m_hueShiftDeg = 0;
    m_saturationPct = 100;
    m_gamma = 1.0;
    m_brightness = 0;
    m_contrast = 0;

    m_baseRemoveBg = false;
    m_autoTrimAlpha = false;

    emit stateChanged();
    rebuildPreview();
    setStatus(QStringLiteral("Tüm katman ve renk efektleri sıfırlandı."));
}

void ZepicaDesigner::setBaseImageForTesting(const QImage &img)
{
    m_baseImage = img.convertToFormat(QImage::Format_ARGB32);
    emit stateChanged();
    rebuildPreview();
}

void ZepicaDesigner::setOverlayImageForTesting(const QImage &img)
{
    m_overlayImage = img.convertToFormat(QImage::Format_ARGB32);
    emit stateChanged();
    rebuildPreview();
}

QImage ZepicaDesigner::trimTransparentBounds(const QImage &src, int pad)
{
    if (src.isNull()) return src;
    const QImage img = src.convertToFormat(QImage::Format_ARGB32);
    int minX = img.width(), minY = img.height(), maxX = -1, maxY = -1;
    for (int y = 0; y < img.height(); ++y) {
        const QRgb *row = reinterpret_cast<const QRgb *>(img.constScanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            if (qAlpha(row[x]) > 16) {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
        }
    }
    if (maxX <= minX || maxY <= minY) return img;
    const int rx = std::max(0, minX - pad);
    const int ry = std::max(0, minY - pad);
    const int rw = std::min(img.width() - rx, (maxX - minX + 1) + pad * 2);
    const int rh = std::min(img.height() - ry, (maxY - minY + 1) + pad * 2);
    return img.copy(rx, ry, rw, rh);
}

QImage ZepicaDesigner::applyColorFilters(const QImage &src) const
{
    if (src.isNull()) return src;
    const bool noOp = (m_hueShiftDeg == 0 && m_saturationPct == 100
                       && std::abs(m_gamma - 1.0) < 0.005
                       && m_brightness == 0 && m_contrast == 0);
    if (noOp) return src;

    QImage out = src.convertToFormat(QImage::Format_ARGB32);
    const int w = out.width();
    const int h = out.height();
    const double satScale = static_cast<double>(m_saturationPct) / 100.0;
    const double contrastFactor = (259.0 * (m_contrast + 255.0)) / (255.0 * (259.0 - m_contrast));

    for (int y = 0; y < h; ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const QRgb px = row[x];
            const int a = qAlpha(px);
            if (a == 0) continue;

            const QColor col(qRed(px), qGreen(px), qBlue(px));
            int hue = col.hsvHue();
            const double sat = col.hsvSaturationF();
            const double val = col.valueF();

            const double weight = selectiveHueWeight(m_selectiveColorRange, hue, sat, x, y, w, h);
            if (weight <= 0.001) continue;

            // HSV shift + saturation + gamma
            int newHue = hue;
            if (hue >= 0 && m_hueShiftDeg != 0) {
                newHue = (hue + static_cast<int>(std::round(m_hueShiftDeg * weight)) + 360) % 360;
            }
            const double newSat = std::clamp(sat * (1.0 + (satScale - 1.0) * weight), 0.0, 1.0);
            const double gammaVal = std::pow(std::clamp(val, 0.0, 1.0), m_gamma);
            const double newVal = std::clamp(val * (1.0 - weight) + gammaVal * weight, 0.0, 1.0);

            QColor adjusted = QColor::fromHsvF(newHue >= 0 ? (newHue / 360.0) : 0.0, newSat, newVal);
            double r = adjusted.red();
            double g = adjusted.green();
            double b = adjusted.blue();

            // Brightness & Contrast
            if (m_brightness != 0 || m_contrast != 0) {
                auto applyBC = [&](double ch) -> double {
                    double v = ch + (m_brightness * 1.25 * weight);
                    if (m_contrast != 0) {
                        const double cv = contrastFactor * (v - 128.0) + 128.0;
                        v = v * (1.0 - weight) + cv * weight;
                    }
                    return std::clamp(v, 0.0, 255.0);
                };
                r = applyBC(r);
                g = applyBC(g);
                b = applyBC(b);
            }

            row[x] = qRgba(static_cast<int>(std::round(r)),
                           static_cast<int>(std::round(g)),
                           static_cast<int>(std::round(b)),
                           a);
        }
    }
    return out;
}

QImage ZepicaDesigner::renderFullComposite() const
{
    if (m_baseImage.isNull() && m_overlayImage.isNull()) return {};

    QImage base = m_baseImage.isNull()
        ? QImage(m_overlayImage.size(), QImage::Format_ARGB32)
        : m_baseImage.copy();
    if (m_baseImage.isNull()) {
        base.fill(Qt::transparent);
    } else if (m_baseRemoveBg) {
        base = SdCppBackend::applyBorderConnectedBgRemoval(base);
    }

    if (m_filterTarget == QStringLiteral("Sadece Alt Katman")) {
        base = applyColorFilters(base);
    }

    if (!m_overlayImage.isNull()) {
        QImage ov = m_overlayImage.copy();
        if (m_overlayRemoveBg) {
            ov = SdCppBackend::applyBorderConnectedBgRemoval(ov);
            ov = trimTransparentBounds(ov, 2);
        }
        if (m_filterTarget == QStringLiteral("Sadece Üst Katman")) {
            ov = applyColorFilters(ov);
        }

        const int baseMin = std::min(base.width(), base.height());
        const int targetBox = std::max(16, static_cast<int>(baseMin * (m_overlayScalePct / 100.0)));
        QImage scaledOv = ov.scaled(targetBox, targetBox, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (m_overlayRotationDeg != 0) {
            QTransform tr;
            tr.rotate(m_overlayRotationDeg);
            scaledOv = scaledOv.transformed(tr, Qt::SmoothTransformation);
        }

        const int drawX = (base.width() - scaledOv.width()) / 2 + m_overlayOffsetX;
        const int drawY = (base.height() - scaledOv.height()) / 2 + m_overlayOffsetY;

        QPainter p(&base);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setOpacity(m_overlayOpacityPct / 100.0);

        if (m_overlayDropShadow) {
            QImage shadow(scaledOv.size(), QImage::Format_ARGB32_Premultiplied);
            shadow.fill(Qt::transparent);
            {
                QPainter sp(&shadow);
                sp.drawImage(0, 0, scaledOv);
                sp.setCompositionMode(QPainter::CompositionMode_SourceIn);
                sp.fillRect(shadow.rect(), QColor(2, 6, 22, 130));
            }
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
            p.drawImage(drawX, drawY + std::max(2, baseMin / 140), shadow);
        }

        p.setCompositionMode(toQtBlendMode(m_overlayBlendMode));
        p.drawImage(drawX, drawY, scaledOv);
        p.end();
    }

    if (m_filterTarget == QStringLiteral("Tüm Görsel")) {
        base = applyColorFilters(base);
    }
    if (m_autoTrimAlpha) {
        base = trimTransparentBounds(base, 4);
    }
    return base;
}

void ZepicaDesigner::rebuildPreview()
{
    const QImage full = renderFullComposite();
    if (full.isNull()) {
        m_previewDataUrl.clear();
        m_canvasInfo = QStringLiteral("Görsel yüklenmedi — Alt Katman (Base) seçin.");
        emit previewChanged();
        return;
    }

    const QImage thumb = (full.width() > 512 || full.height() > 512)
        ? full.scaled(512, 512, Qt::KeepAspectRatio, Qt::SmoothTransformation)
        : full;

    QByteArray pngBytes;
    QBuffer buf(&pngBytes);
    if (buf.open(QIODevice::WriteOnly) && thumb.save(&buf, "PNG")) {
        m_previewDataUrl = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(pngBytes.toBase64());
    }
    m_canvasInfo = QStringLiteral("Çıktı: %1 × %2 px · RGBA Alfa · Katmanlar: %3")
                       .arg(full.width())
                       .arg(full.height())
                       .arg(hasOverlayLayer() ? QStringLiteral("2 (Base + Overlay)") : QStringLiteral("1 (Base)"));
    emit previewChanged();
}

bool ZepicaDesigner::exportPng(const QString &filePathOrUrl)
{
    const QString path = normalizeLocalPath(filePathOrUrl);
    const QImage full = renderFullComposite();
    if (path.isEmpty() || full.isNull()) {
        setStatus(QStringLiteral("Dışa aktarma başarısız: görsel veya hedef yol boş."));
        return false;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    const bool ok = full.save(path, "PNG");
    setStatus(ok
                  ? QStringLiteral("PNG kaydedildi: %1 (%2×%3)").arg(QFileInfo(path).fileName()).arg(full.width()).arg(full.height())
                  : QStringLiteral("PNG kaydedilemedi: %1").arg(path));
    return ok;
}

bool ZepicaDesigner::exportHicolorIconPack(const QString &dirPathOrUrl, const QString &baseName)
{
    const QString dirPath = normalizeLocalPath(dirPathOrUrl);
    const QString cleanName = baseName.trimmed();
    const QImage full = renderFullComposite();
    if (dirPath.isEmpty() || cleanName.isEmpty() || full.isNull()) {
        setStatus(QStringLiteral("İkon paketi için klasör, dosya adı ve görsel gerekli."));
        return false;
    }
    QDir().mkpath(dirPath);
    const QDir d(dirPath);

    struct SizeSpec { int px; const char *suffix; };
    constexpr SizeSpec kSizes[] = {{512, ""}, {256, "-256"}, {128, "-128"}, {64, "-64"}};
    for (const auto &s : kSizes) {
        const QImage scaled = full.scaled(s.px, s.px, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const QString outPath = d.filePath(QStringLiteral("%1%2.png").arg(cleanName, QString::fromLatin1(s.suffix)));
        if (!scaled.save(outPath, "PNG")) {
            setStatus(QStringLiteral("İkon yazılamadı: %1").arg(outPath));
            return false;
        }
    }
    setStatus(QStringLiteral("Hicolor ikon paketi üretildi (512/256/128/64 px): %1/%2*.png").arg(dirPath, cleanName));
    return true;
}

QString ZepicaDesigner::defaultExportDir() const
{
    const QString pics = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return pics.isEmpty() ? QDir::homePath() : pics;
}

} // namespace zethropol::zepica

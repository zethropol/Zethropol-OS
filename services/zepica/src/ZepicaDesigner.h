#pragma once

#include <QImage>
#include <QObject>
#include <QString>
#include <QStringList>

namespace zethropol::zepica {

class ZepicaDesigner : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString baseLayerPath READ baseLayerPath NOTIFY stateChanged)
    Q_PROPERTY(QString overlayLayerPath READ overlayLayerPath NOTIFY stateChanged)
    Q_PROPERTY(bool hasBaseLayer READ hasBaseLayer NOTIFY stateChanged)
    Q_PROPERTY(bool hasOverlayLayer READ hasOverlayLayer NOTIFY stateChanged)
    Q_PROPERTY(QString previewDataUrl READ previewDataUrl NOTIFY previewChanged)
    Q_PROPERTY(QString canvasInfo READ canvasInfo NOTIFY previewChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

    // Overlay layer controls
    Q_PROPERTY(QStringList blendModes READ blendModes CONSTANT)
    Q_PROPERTY(QString overlayBlendMode READ overlayBlendMode WRITE setOverlayBlendMode NOTIFY stateChanged)
    Q_PROPERTY(int overlayScalePct READ overlayScalePct WRITE setOverlayScalePct NOTIFY stateChanged)
    Q_PROPERTY(int overlayOffsetX READ overlayOffsetX WRITE setOverlayOffsetX NOTIFY stateChanged)
    Q_PROPERTY(int overlayOffsetY READ overlayOffsetY WRITE setOverlayOffsetY NOTIFY stateChanged)
    Q_PROPERTY(int overlayRotationDeg READ overlayRotationDeg WRITE setOverlayRotationDeg NOTIFY stateChanged)
    Q_PROPERTY(int overlayOpacityPct READ overlayOpacityPct WRITE setOverlayOpacityPct NOTIFY stateChanged)
    Q_PROPERTY(bool overlayRemoveBg READ overlayRemoveBg WRITE setOverlayRemoveBg NOTIFY stateChanged)
    Q_PROPERTY(bool overlayDropShadow READ overlayDropShadow WRITE setOverlayDropShadow NOTIFY stateChanged)

    // Color & Fireworks-style selective HSV/Gamma/Contrast filters
    Q_PROPERTY(QStringList filterTargets READ filterTargets CONSTANT)
    Q_PROPERTY(QStringList selectiveColorRanges READ selectiveColorRanges CONSTANT)
    Q_PROPERTY(QString filterTarget READ filterTarget WRITE setFilterTarget NOTIFY stateChanged)
    Q_PROPERTY(QString selectiveColorRange READ selectiveColorRange WRITE setSelectiveColorRange NOTIFY stateChanged)
    Q_PROPERTY(int hueShiftDeg READ hueShiftDeg WRITE setHueShiftDeg NOTIFY stateChanged)
    Q_PROPERTY(int saturationPct READ saturationPct WRITE setSaturationPct NOTIFY stateChanged)
    Q_PROPERTY(double gamma READ gamma WRITE setGamma NOTIFY stateChanged)
    Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY stateChanged)
    Q_PROPERTY(int contrast READ contrast WRITE setContrast NOTIFY stateChanged)

    // Base alpha tools
    Q_PROPERTY(bool baseRemoveBg READ baseRemoveBg WRITE setBaseRemoveBg NOTIFY stateChanged)
    Q_PROPERTY(bool autoTrimAlpha READ autoTrimAlpha WRITE setAutoTrimAlpha NOTIFY stateChanged)

public:
    explicit ZepicaDesigner(QObject *parent = nullptr);

    QString baseLayerPath() const { return m_baseLayerPath; }
    QString overlayLayerPath() const { return m_overlayLayerPath; }
    bool hasBaseLayer() const { return !m_baseImage.isNull(); }
    bool hasOverlayLayer() const { return !m_overlayImage.isNull(); }
    QString previewDataUrl() const { return m_previewDataUrl; }
    QString canvasInfo() const { return m_canvasInfo; }
    QString statusMessage() const { return m_statusMessage; }

    QStringList blendModes() const;
    QString overlayBlendMode() const { return m_overlayBlendMode; }
    void setOverlayBlendMode(const QString &mode);
    int overlayScalePct() const { return m_overlayScalePct; }
    void setOverlayScalePct(int pct);
    int overlayOffsetX() const { return m_overlayOffsetX; }
    void setOverlayOffsetX(int dx);
    int overlayOffsetY() const { return m_overlayOffsetY; }
    void setOverlayOffsetY(int dy);
    int overlayRotationDeg() const { return m_overlayRotationDeg; }
    void setOverlayRotationDeg(int deg);
    int overlayOpacityPct() const { return m_overlayOpacityPct; }
    void setOverlayOpacityPct(int pct);
    bool overlayRemoveBg() const { return m_overlayRemoveBg; }
    void setOverlayRemoveBg(bool enabled);
    bool overlayDropShadow() const { return m_overlayDropShadow; }
    void setOverlayDropShadow(bool enabled);

    QStringList filterTargets() const;
    QStringList selectiveColorRanges() const;
    QString filterTarget() const { return m_filterTarget; }
    void setFilterTarget(const QString &target);
    QString selectiveColorRange() const { return m_selectiveColorRange; }
    void setSelectiveColorRange(const QString &range);
    int hueShiftDeg() const { return m_hueShiftDeg; }
    void setHueShiftDeg(int deg);
    int saturationPct() const { return m_saturationPct; }
    void setSaturationPct(int pct);
    double gamma() const { return m_gamma; }
    void setGamma(double g);
    int brightness() const { return m_brightness; }
    void setBrightness(int b);
    int contrast() const { return m_contrast; }
    void setContrast(int c);

    bool baseRemoveBg() const { return m_baseRemoveBg; }
    void setBaseRemoveBg(bool enabled);
    bool autoTrimAlpha() const { return m_autoTrimAlpha; }
    void setAutoTrimAlpha(bool enabled);

    // Layer loading & clearing
    Q_INVOKABLE bool loadBaseLayer(const QString &filePathOrUrl);
    Q_INVOKABLE bool loadOverlayLayer(const QString &filePathOrUrl);
    Q_INVOKABLE void clearOverlayLayer();
    Q_INVOKABLE void resetAdjustments();

    // Direct QImage setters for unit testing
    void setBaseImageForTesting(const QImage &img);
    void setOverlayImageForTesting(const QImage &img);
    QImage renderFullComposite() const;

    // Export
    Q_INVOKABLE bool exportPng(const QString &filePathOrUrl);
    Q_INVOKABLE bool exportHicolorIconPack(const QString &dirPathOrUrl, const QString &baseName);
    Q_INVOKABLE QString defaultExportDir() const;

signals:
    void stateChanged();
    void previewChanged();
    void statusChanged();

private:
    void rebuildPreview();
    void setStatus(const QString &msg);

    QImage applyColorFilters(const QImage &src) const;
    static QImage trimTransparentBounds(const QImage &src, int pad = 4);

    QString m_baseLayerPath;
    QString m_overlayLayerPath;
    QImage m_baseImage;
    QImage m_overlayImage;

    QString m_overlayBlendMode = QStringLiteral("Normal (Alpha-Over)");
    int m_overlayScalePct = 64;
    int m_overlayOffsetX = 0;
    int m_overlayOffsetY = 0;
    int m_overlayRotationDeg = 0;
    int m_overlayOpacityPct = 100;
    bool m_overlayRemoveBg = true;
    bool m_overlayDropShadow = true;

    QString m_filterTarget = QStringLiteral("Tüm Görsel");
    QString m_selectiveColorRange = QStringLiteral("Tümü");
    int m_hueShiftDeg = 0;
    int m_saturationPct = 100;
    double m_gamma = 1.0;
    int m_brightness = 0;
    int m_contrast = 0;

    bool m_baseRemoveBg = false;
    bool m_autoTrimAlpha = false;

    QString m_previewDataUrl;
    QString m_canvasInfo = QStringLiteral("Görsel yüklenmedi — Alt Katman (Base) seçin.");
    QString m_statusMessage = QStringLiteral("ZEPICA Designer hazır — katman birleştirme, seçici HSV/Gamma ve alfa araçları.");
};

} // namespace zethropol::zepica

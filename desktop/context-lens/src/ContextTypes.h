#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>

namespace zethropol::lens {

enum class ContextKind {
    Unknown,
    QrCode,
    Url,
    ColorCode,
    Timestamp,
    Definition,
    Translation,
    PlainText
};

enum class ResolveSource {
    Local,
    Online,
    HybridFallback
};

struct LensResult {
    ContextKind kind = ContextKind::Unknown;
    ResolveSource source = ResolveSource::Local;
    QString badge;          // e.g. "QR KOD", "ÇEVİRİ", "TANIM", "RENK"
    QString sourceLabel;    // e.g. "Yerel", "Çevrimiçi"
    QString inputPreview;   // Original text or OCR output
    QString title;          // Main heading
    QString body;           // Translation, definition, or decoded QR content
    QString copyText;       // Text copied when user clicks "Kopyala"
    QString actionUrl;      // Optional safe URL (only opened on explicit click)
    bool isLoading = false;
    bool isError = false;
};

struct CaptureResult {
    bool ok = false;
    bool cancelled = false;
    bool fromQr = false;
    QString text;
    QString errorMessage;
};

} // namespace zethropol::lens

Q_DECLARE_METATYPE(zethropol::lens::LensResult)

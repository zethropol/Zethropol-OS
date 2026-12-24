#pragma once

#include "ContextTypes.h"
#include <QString>

namespace zethropol::lens {

class CaptureEngine {
public:
    static CaptureResult captureRegionAndExtract(int timeoutMs = 20000);
    static CaptureResult extractFromImageFile(const QString &imagePath);
    static QString detectBestTesseractLangs();
};

} // namespace zethropol::lens

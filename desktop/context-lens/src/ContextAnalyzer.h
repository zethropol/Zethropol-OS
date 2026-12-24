#pragma once

#include "ContextTypes.h"
#include <optional>

namespace zethropol::lens {

class ContextAnalyzer {
public:
    static QString sanitizeInput(const QString &raw);
    static QString truncatePreview(const QString &text, int maxLen = 120);

    static bool isSafeHttpUrl(const QString &text);
    static bool looksLikeTurkish(const QString &text);
    static bool looksLikeShortTermOrAcronym(const QString &text);

    static std::optional<LensResult> analyzeQrPayload(const QString &payload);
    static std::optional<LensResult> analyzeLocalInstant(const QString &input);
    static std::optional<QString> lookupLocalGlossary(const QString &term);
    static std::optional<QString> lookupLocalTranslation(const QString &word);
};

} // namespace zethropol::lens

#pragma once

#include "NewsItem.h"

#include <QString>

namespace zethropol::teknohaber {

class NewsFilter {
public:
    // Returns true if the article is a consumer product promo / review / deal
    // that should be excluded from high-signal tech news.
    static bool isPromotionalOrConsumerNoise(const QString &title, const QString &summary);

    // Computes a relevance score (>= 0) based on high-value tech keywords.
    static int computeRelevanceScore(const QString &title, const QString &summary);

    // Infers a clean category label ("AI", "Linux", "Güvenlik", "Bilim", "Teknoloji").
    static QString inferCategory(const QString &title, const QString &summary);

    // Strips HTML tags and normalizes whitespace into a clean 1-2 sentence summary.
    static QString cleanPlainText(const QString &rawHtml, int maxChars = 260);
};

} // namespace zethropol::teknohaber

#pragma once

#include <QDateTime>
#include <QString>

namespace zethropol::teknohaber {

struct NewsItem {
    QString id;
    QString title;
    QString summary;
    QString fullText;
    QString translatedTitle;
    QString translatedSummary;
    QString translatedFullText;
    QString url;
    QString sourceName;
    QString sourceLang;   // e.g. "en", "tr"
    QString category;     // e.g. "AI", "Linux", "Bilim", "Güvenlik", "Teknoloji"
    QDateTime publishedAt;
    int score = 0;
};

} // namespace zethropol::teknohaber

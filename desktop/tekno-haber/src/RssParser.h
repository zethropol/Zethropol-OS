#pragma once

#include "NewsItem.h"

#include <QByteArray>
#include <QList>
#include <QString>

namespace zethropol::teknohaber {

class RssParser {
public:
    static QList<NewsItem> parseFeed(const QByteArray &xmlData,
                                     const QString &sourceName,
                                     const QString &sourceLang);
};

} // namespace zethropol::teknohaber

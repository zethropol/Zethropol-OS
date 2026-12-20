#include "RssParser.h"
#include "NewsFilter.h"

#include <QCryptographicHash>
#include <QXmlStreamReader>

namespace zethropol::teknohaber {

namespace {

QDateTime parseDate(const QString &raw) {
    const QString trimmed = raw.trimmed();
    QDateTime dt = QDateTime::fromString(trimmed, Qt::RFC2822Date);
    if (dt.isValid()) return dt.toUTC();
    dt = QDateTime::fromString(trimmed, Qt::ISODate);
    if (dt.isValid()) return dt.toUTC();
    return QDateTime::currentDateTimeUtc();
}

QString makeId(const QString &url, const QString &title) {
    const QByteArray basis = (url.isEmpty() ? title : url).toUtf8();
    return QString::fromLatin1(
        QCryptographicHash::hash(basis, QCryptographicHash::Sha1).toHex().left(16));
}

} // namespace

QList<NewsItem> RssParser::parseFeed(const QByteArray &xmlData,
                                     const QString &sourceName,
                                     const QString &sourceLang) {
    QList<NewsItem> items;
    QXmlStreamReader xml(xmlData);

    bool inItem = false;
    QString title, link, desc, content, pubDate;

    auto flushItem = [&]() {
        const QString cleanTitle = NewsFilter::cleanPlainText(title, 200);
        const QString rawBody = content.size() > desc.size() ? content : desc;
        const QString cleanSummary = NewsFilter::cleanPlainText(rawBody, 220);
        const QString cleanFull = NewsFilter::cleanPlainText(rawBody, 2400);

        if (!cleanTitle.isEmpty() && !link.trimmed().isEmpty() &&
            !NewsFilter::isPromotionalOrConsumerNoise(cleanTitle, cleanSummary)) {
            NewsItem item;
            item.id = makeId(link.trimmed(), cleanTitle);
            item.title = cleanTitle;
            item.summary = cleanSummary.isEmpty() ? cleanTitle : cleanSummary;
            item.fullText = cleanFull.isEmpty() ? item.summary : cleanFull;
            item.url = link.trimmed();
            item.sourceName = sourceName;
            item.sourceLang = sourceLang;
            item.category = NewsFilter::inferCategory(cleanTitle, cleanSummary);
            item.publishedAt = parseDate(pubDate);
            item.score = NewsFilter::computeRelevanceScore(cleanTitle, cleanSummary);
            items.append(item);
        }
        title.clear();
        link.clear();
        desc.clear();
        content.clear();
        pubDate.clear();
    };

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString tag = xml.name().toString().toLower();
            if (tag == QStringLiteral("item") || tag == QStringLiteral("entry")) {
                inItem = true;
                title.clear();
                link.clear();
                desc.clear();
                content.clear();
                pubDate.clear();
            } else if (inItem) {
                if (tag == QStringLiteral("title")) {
                    title = xml.readElementText();
                } else if (tag == QStringLiteral("link")) {
                    const QString href = xml.attributes().value(QStringLiteral("href")).toString();
                    if (!href.isEmpty()) {
                        if (link.isEmpty()) link = href;
                    } else {
                        link = xml.readElementText();
                    }
                } else if (tag == QStringLiteral("description") || tag == QStringLiteral("summary")) {
                    desc = xml.readElementText();
                } else if (tag == QStringLiteral("encoded") || tag == QStringLiteral("content")) {
                    content = xml.readElementText();
                } else if (tag == QStringLiteral("pubdate") || tag == QStringLiteral("published") ||
                           tag == QStringLiteral("updated")) {
                    pubDate = xml.readElementText();
                }
            }
        } else if (xml.isEndElement()) {
            const QString tag = xml.name().toString().toLower();
            if (inItem && (tag == QStringLiteral("item") || tag == QStringLiteral("entry"))) {
                flushItem();
                inItem = false;
            }
        }
    }

    return items;
}

} // namespace zethropol::teknohaber

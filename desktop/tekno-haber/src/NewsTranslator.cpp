#include "NewsTranslator.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace zethropol::teknohaber {

NewsTranslator::NewsTranslator(QNetworkAccessManager *nam, QObject *parent)
    : QObject(parent)
    , m_nam(nam) {}

void NewsTranslator::translate(const QString &text,
                               const QString &targetLang,
                               std::function<void(const QString &translated, bool ok)> callback) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || targetLang.isEmpty() || !m_nam) {
        callback(trimmed, false);
        return;
    }

    const QString cacheKey = targetLang + QLatin1Char('|') + trimmed;
    if (m_cache.contains(cacheKey)) {
        callback(m_cache.value(cacheKey), true);
        return;
    }

    QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
    query.addQueryItem(QStringLiteral("sl"), QStringLiteral("auto"));
    query.addQueryItem(QStringLiteral("tl"), targetLang);
    query.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
    query.addQueryItem(QStringLiteral("q"), trimmed);
    url.setQuery(query);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zethropol-TeknoHaber/1.0"));
    req.setTransferTimeout(8000);

    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, cacheKey, trimmed, callback]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            callback(trimmed, false);
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isArray()) {
            callback(trimmed, false);
            return;
        }
        const QJsonArray outer = doc.array();
        if (outer.isEmpty() || !outer.at(0).isArray()) {
            callback(trimmed, false);
            return;
        }
        QString result;
        const QJsonArray segments = outer.at(0).toArray();
        for (const QJsonValue &segVal : segments) {
            if (segVal.isArray() && !segVal.toArray().isEmpty()) {
                result.append(segVal.toArray().at(0).toString());
            }
        }
        result = result.trimmed();
        if (result.isEmpty()) {
            callback(trimmed, false);
            return;
        }
        m_cache.insert(cacheKey, result);
        callback(result, true);
    });
}

} // namespace zethropol::teknohaber

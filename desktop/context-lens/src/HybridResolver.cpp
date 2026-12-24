#include "HybridResolver.h"
#include "ContextAnalyzer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace zethropol::lens {

namespace {
constexpr int kNetworkTimeoutMs = 4000;
} // namespace

HybridResolver::HybridResolver(QObject *parent)
    : QObject(parent) {}

void HybridResolver::setOfflineOnly(bool offlineOnly) {
    m_offlineOnly = offlineOnly;
}

void HybridResolver::resolveText(const QString &rawText, bool fromQr) {
    if (fromQr) {
        if (const auto qr = ContextAnalyzer::analyzeQrPayload(rawText); qr.has_value()) {
            emit resolved(*qr);
            return;
        }
    }

    const QString clean = ContextAnalyzer::sanitizeInput(rawText);
    if (clean.isEmpty()) {
        LensResult err;
        err.kind = ContextKind::Unknown;
        err.badge = QStringLiteral("BOŞ");
        err.sourceLabel = QStringLiteral("Yerel");
        err.title = QStringLiteral("Metin Bulunamadı");
        err.body = QStringLiteral("Seçili metin yok. Ekran bölgesi seçerek QR veya OCR taraması yapabilirsiniz.");
        err.isError = true;
        emit resolved(err);
        return;
    }

    // 1. Instant local resolution (URL, color, timestamp, local glossary, local dictionary)
    if (const auto localRes = ContextAnalyzer::analyzeLocalInstant(clean); localRes.has_value()) {
        emit resolved(*localRes);
        return;
    }

    // 2. Offline-only guard
    if (m_offlineOnly) {
        emitFallbackPlain(clean, QStringLiteral("Çevrimdışı mod etkin; yerel sözlükte eşleşme bulunamadı."));
        return;
    }

    // 3. Emit loading state first so UI feels instantaneous
    LensResult loading;
    loading.kind = ContextKind::Unknown;
    loading.source = ResolveSource::Online;
    loading.badge = QStringLiteral("ARANIYOR");
    loading.sourceLabel = QStringLiteral("Hibrit");
    loading.inputPreview = ContextAnalyzer::truncatePreview(clean);
    loading.title = QStringLiteral("İçerik çözümleniyor…");
    loading.body = QStringLiteral("Çevrimiçi çeviri ve kısa tanım sorgulanıyor.");
    loading.copyText = clean;
    loading.isLoading = true;
    emit resolved(loading);

    // 4. Decide online strategy:
    // - Short Turkish term/concept -> Turkish Wikipedia summary
    // - Short non-Turkish acronym/term -> Wikipedia summary, fallback to EN->TR translation
    // - Foreign phrase/sentence -> Online translation to Turkish
    // - Longer Turkish text -> Online translation to English
    const bool isTr = ContextAnalyzer::looksLikeTurkish(clean);
    const bool isShort = ContextAnalyzer::looksLikeShortTermOrAcronym(clean);

    if (isTr && isShort) {
        fetchWikipediaSummary(clean, QStringLiteral("tr"), true);
    } else if (!isTr && isShort && clean.contains(QLatin1Char(' ')) == false && clean.size() <= 16) {
        fetchWikipediaSummary(clean, QStringLiteral("tr"), true);
    } else if (!isTr) {
        fetchOnlineTranslation(clean, QStringLiteral("auto"), QStringLiteral("tr"));
    } else {
        fetchOnlineTranslation(clean, QStringLiteral("tr"), QStringLiteral("en"));
    }
}

void HybridResolver::fetchWikipediaSummary(const QString &term,
                                           const QString &wikiLang,
                                           bool fallbackToTranslation) {
    QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(term));
    encoded.replace(QStringLiteral("%20"), QStringLiteral("_"));
    const QUrl url(QStringLiteral("https://%1.wikipedia.org/api/rest_v1/page/summary/%2").arg(wikiLang, encoded));

    QNetworkRequest req(url);
    req.setTransferTimeout(kNetworkTimeoutMs);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolContextLens/0.1"));
    req.setRawHeader("Accept", "application/json");

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, term, wikiLang, fallbackToTranslation]() {
        const auto error = reply->error();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (error == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(payload);
            const QJsonObject obj = doc.object();
            const QString extract = obj.value(QStringLiteral("extract")).toString().trimmed();
            const QString title = obj.value(QStringLiteral("title")).toString().trimmed();
            const QString pageUrl = obj.value(QStringLiteral("content_urls"))
                                        .toObject()
                                        .value(QStringLiteral("desktop"))
                                        .toObject()
                                        .value(QStringLiteral("page"))
                                        .toString();

            if (!extract.isEmpty()) {
                LensResult res;
                res.kind = ContextKind::Definition;
                res.source = ResolveSource::Online;
                res.badge = QStringLiteral("TANIM");
                res.sourceLabel = QStringLiteral("Wikipedia (%1)").arg(wikiLang.toUpper());
                res.inputPreview = ContextAnalyzer::truncatePreview(term);
                res.title = title.isEmpty() ? term : title;
                res.body = ContextAnalyzer::truncatePreview(extract, 320);
                res.copyText = extract;
                if (ContextAnalyzer::isSafeHttpUrl(pageUrl)) {
                    res.actionUrl = pageUrl;
                }
                emit resolved(res);
                return;
            }
        }

        if (fallbackToTranslation) {
            const bool isTr = ContextAnalyzer::looksLikeTurkish(term);
            fetchOnlineTranslation(term, isTr ? QStringLiteral("tr") : QStringLiteral("auto"),
                                   isTr ? QStringLiteral("en") : QStringLiteral("tr"));
        } else {
            emitFallbackPlain(term, QStringLiteral("Çevrimiçi tanım alınamadı."));
        }
    });
}

void HybridResolver::fetchOnlineTranslation(const QString &text,
                                            const QString &sourceLang,
                                            const QString &targetLang) {
    QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
    q.addQueryItem(QStringLiteral("sl"), sourceLang);
    q.addQueryItem(QStringLiteral("tl"), targetLang);
    q.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
    q.addQueryItem(QStringLiteral("q"), text);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setTransferTimeout(kNetworkTimeoutMs);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("ZethropolContextLens/0.1"));

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, text, sourceLang, targetLang]() {
        const auto error = reply->error();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();

        if (error == QNetworkReply::NoError) {
            const QJsonDocument doc = QJsonDocument::fromJson(payload);
            if (doc.isArray()) {
                const QJsonArray root = doc.array();
                const QJsonArray segments = root.isEmpty() ? QJsonArray() : root.at(0).toArray();
                QString translated;
                for (const QJsonValue &seg : segments) {
                    const QJsonArray pair = seg.toArray();
                    if (!pair.isEmpty()) {
                        translated += pair.at(0).toString();
                    }
                }
                const QString detectedLang = (root.size() > 2 && root.at(2).isString())
                                                 ? root.at(2).toString().toUpper()
                                                 : sourceLang.toUpper();
                translated = translated.trimmed();
                if (!translated.isEmpty()) {
                    LensResult res;
                    res.kind = ContextKind::Translation;
                    res.source = ResolveSource::Online;
                    res.badge = QStringLiteral("ÇEVİRİ");
                    res.sourceLabel = QStringLiteral("Çevrimiçi");
                    res.inputPreview = ContextAnalyzer::truncatePreview(text);
                    res.title = QStringLiteral("%1 → %2").arg(detectedLang, targetLang.toUpper());
                    res.body = translated;
                    res.copyText = translated;
                    emit resolved(res);
                    return;
                }
            }
        }

        emitFallbackPlain(text, QStringLiteral("Çevrimiçi çeviriye ulaşılamadı (çevrimdışı veya ağ hatası)."));
    });
}

void HybridResolver::emitFallbackPlain(const QString &clean, const QString &reason) {
    LensResult res;
    res.kind = ContextKind::PlainText;
    res.source = ResolveSource::HybridFallback;
    res.badge = QStringLiteral("METİN");
    res.sourceLabel = QStringLiteral("Yerel Yedek");
    res.inputPreview = ContextAnalyzer::truncatePreview(clean);
    res.title = QStringLiteral("Yakalanan İçerik");
    res.body = QStringLiteral("%1\n\n(%2)").arg(clean, reason);
    res.copyText = clean;
    emit resolved(res);
}

} // namespace zethropol::lens

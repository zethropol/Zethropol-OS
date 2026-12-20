#include "NewsFilter.h"

#include <QRegularExpression>
#include <QStringList>

namespace zethropol::teknohaber {

namespace {

const QStringList &promoBlacklist() {
    static const QStringList kList = {
        // Turkish consumer / promo noise
        QStringLiteral("inceleme"),
        QStringLiteral("kutu açılışı"),
        QStringLiteral("fiyatı belli oldu"),
        QStringLiteral("satışa çıktı"),
        QStringLiteral("kampanya"),
        QStringLiteral("indirim"),
        QStringLiteral("fırsat"),
        QStringLiteral("en iyi telefon"),
        QStringLiteral("en iyi laptop"),
        QStringLiteral("akıllı telefon tanıtıldı"),
        QStringLiteral("akıllı saat"),
        QStringLiteral("kulaklık tanıtıldı"),
        QStringLiteral("ekran kartı fiyatı"),
        QStringLiteral("kılıf"),
        QStringLiteral("aksesuar"),
        QStringLiteral("sızıntı"),
        QStringLiteral("özellikleri sızdırıldı"),
        // English consumer / promo noise
        QStringLiteral("review:"),
        QStringLiteral("hands-on"),
        QStringLiteral("unboxing"),
        QStringLiteral("buying guide"),
        QStringLiteral("best laptops"),
        QStringLiteral("best phones"),
        QStringLiteral("best earbuds"),
        QStringLiteral("best deals"),
        QStringLiteral("prime day"),
        QStringLiteral("black friday"),
        QStringLiteral("cyber monday"),
        QStringLiteral("discount"),
        QStringLiteral("coupon"),
        QStringLiteral("on sale for"),
        QStringLiteral("price drop"),
        QStringLiteral("iphone case"),
        QStringLiteral("galaxy s2"),
        QStringLiteral("sponsored"),
    };
    return kList;
}

const QStringList &highValueKeywords() {
    static const QStringList kBoost = {
        QStringLiteral("ai"),
        QStringLiteral("artificial intelligence"),
        QStringLiteral("yapay zekâ"),
        QStringLiteral("yapay zeka"),
        QStringLiteral("llm"),
        QStringLiteral("quantum"),
        QStringLiteral("kuantum"),
        QStringLiteral("linux"),
        QStringLiteral("kernel"),
        QStringLiteral("çekirdek"),
        QStringLiteral("open source"),
        QStringLiteral("açık kaynak"),
        QStringLiteral("semiconductor"),
        QStringLiteral("yarı iletken"),
        QStringLiteral("architecture"),
        QStringLiteral("security"),
        QStringLiteral("siber güvenlik"),
        QStringLiteral("zero-day"),
        QStringLiteral("cve-"),
        QStringLiteral("vulnerability"),
        QStringLiteral("breakthrough"),
        QStringLiteral("fusion"),
        QStringLiteral("füzyon"),
        QStringLiteral("robotics"),
        QStringLiteral("robotik"),
        QStringLiteral("nasa"),
        QStringLiteral("esa"),
        QStringLiteral("compiler"),
        QStringLiteral("cryptography"),
        QStringLiteral("chiplet"),
        QStringLiteral("photonics"),
        QStringLiteral("rust"),
        QStringLiteral("webassembly"),
    };
    return kBoost;
}

} // namespace

bool NewsFilter::isPromotionalOrConsumerNoise(const QString &title, const QString &summary) {
    const QString combined = (title + QLatin1Char(' ') + summary).toLower();
    for (const QString &term : promoBlacklist()) {
        if (combined.contains(term)) {
            return true;
        }
    }
    return false;
}

int NewsFilter::computeRelevanceScore(const QString &title, const QString &summary) {
    const QString titleLower = title.toLower();
    const QString combined = titleLower + QLatin1Char(' ') + summary.toLower();
    int score = 10;
    for (const QString &kw : highValueKeywords()) {
        if (titleLower.contains(kw)) {
            score += 6;
        } else if (combined.contains(kw)) {
            score += 3;
        }
    }
    return score;
}

QString NewsFilter::inferCategory(const QString &title, const QString &summary) {
    const QString text = (title + QLatin1Char(' ') + summary).toLower();
    if (text.contains(QStringLiteral("yapay zek")) || text.contains(QStringLiteral("artificial intelligence")) ||
        text.contains(QStringLiteral("llm")) || text.contains(QStringLiteral("neural")) ||
        text.contains(QStringLiteral("openai")) || text.contains(QStringLiteral("deepmind"))) {
        return QStringLiteral("Yapay Zekâ");
    }
    if (text.contains(QStringLiteral("linux")) || text.contains(QStringLiteral("kernel")) ||
        text.contains(QStringLiteral("open source")) || text.contains(QStringLiteral("açık kaynak")) ||
        text.contains(QStringLiteral("kde")) || text.contains(QStringLiteral("wayland"))) {
        return QStringLiteral("Açık Kaynak");
    }
    if (text.contains(QStringLiteral("security")) || text.contains(QStringLiteral("güvenlik")) ||
        text.contains(QStringLiteral("cve-")) || text.contains(QStringLiteral("zero-day")) ||
        text.contains(QStringLiteral("vulnerability")) || text.contains(QStringLiteral("cryptography"))) {
        return QStringLiteral("Güvenlik");
    }
    if (text.contains(QStringLiteral("quantum")) || text.contains(QStringLiteral("kuantum")) ||
        text.contains(QStringLiteral("fusion")) || text.contains(QStringLiteral("nasa")) ||
        text.contains(QStringLiteral("space")) || text.contains(QStringLiteral("uzay")) ||
        text.contains(QStringLiteral("science")) || text.contains(QStringLiteral("bilim"))) {
        return QStringLiteral("Bilim & Uzay");
    }
    return QStringLiteral("Teknoloji");
}

QString NewsFilter::cleanPlainText(const QString &rawHtml, int maxChars) {
    QString text = rawHtml;
    text.replace(QRegularExpression(QStringLiteral("<[^>]*>")), QStringLiteral(" "));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    text.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    text = text.trimmed();
    if (maxChars > 0 && text.size() > maxChars) {
        int cut = text.lastIndexOf(QLatin1Char(' '), maxChars - 3);
        if (cut < maxChars / 2) cut = maxChars - 3;
        text = text.left(cut).trimmed() + QStringLiteral("...");
    }
    return text;
}

} // namespace zethropol::teknohaber

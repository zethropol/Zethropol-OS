#include "CurrencyProvider.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QUrl>

namespace zethropol::converter {

CurrencyProvider::CurrencyProvider(QObject *parent)
    : QObject(parent) {
    initFallbackRates();
    const QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (!cacheDir.isEmpty()) {
        m_cachePath = QDir(cacheDir).filePath(QStringLiteral("rates.json"));
    }
    loadCache();
}

void CurrencyProvider::initFallbackRates() {
    m_usdRates = {
        {QStringLiteral("USD"), 1.0},
        {QStringLiteral("TRY"), 35.30},
        {QStringLiteral("EUR"), 0.95},
        {QStringLiteral("GBP"), 0.79},
        {QStringLiteral("JPY"), 156.50},
        {QStringLiteral("CHF"), 0.89},
        {QStringLiteral("CAD"), 1.43},
        {QStringLiteral("AUD"), 1.60},
        {QStringLiteral("CNY"), 7.29},
        {QStringLiteral("RUB"), 101.0},
        {QStringLiteral("SAR"), 3.75},
        {QStringLiteral("AED"), 3.67},
        {QStringLiteral("SEK"), 11.05},
        {QStringLiteral("NOK"), 11.35},
        {QStringLiteral("PLN"), 4.08},
        {QStringLiteral("INR"), 85.10},
        {QStringLiteral("KRW"), 1450.0},
        {QStringLiteral("BRL"), 6.15},
        {QStringLiteral("AZN"), 1.70},
        {QStringLiteral("BTC"), 0.0000105},
        {QStringLiteral("ETH"), 0.000295},
    };
    m_sourceLabel = QStringLiteral("Varsayılan kur");
}

void CurrencyProvider::setOfflineOnly(bool offline) {
    m_offlineOnly = offline;
}

void CurrencyProvider::setCachePath(const QString &path) {
    m_cachePath = path;
}

void CurrencyProvider::loadCache() {
    if (m_cachePath.isEmpty()) {
        return;
    }
    QFile file(m_cachePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject root = doc.object();
    const QJsonObject ratesObj = root.value(QStringLiteral("rates")).toObject();
    if (ratesObj.isEmpty()) {
        return;
    }
    for (auto it = ratesObj.begin(); it != ratesObj.end(); ++it) {
        if (it.value().isDouble() && it.value().toDouble() > 0.0) {
            m_usdRates.insert(it.key().toUpper(), it.value().toDouble());
        }
    }
    const QString ts = root.value(QStringLiteral("updated_utc")).toString();
    const QDateTime parsed = QDateTime::fromString(ts, Qt::ISODate);
    if (parsed.isValid()) {
        m_lastUpdatedUtc = parsed.toUTC();
        const QDateTime localTs = m_lastUpdatedUtc.toLocalTime();
        m_sourceLabel = QStringLiteral("Önbellek · %1").arg(localTs.toString(QStringLiteral("dd.MM HH:mm")));
    } else {
        m_sourceLabel = QStringLiteral("Önbellek");
    }
}

void CurrencyProvider::saveCache() const {
    if (m_cachePath.isEmpty()) {
        return;
    }
    const QFileInfo fi(m_cachePath);
    QDir().mkpath(fi.absolutePath());

    QJsonObject ratesObj;
    for (auto it = m_usdRates.constBegin(); it != m_usdRates.constEnd(); ++it) {
        ratesObj.insert(it.key(), it.value());
    }
    QJsonObject root;
    root.insert(QStringLiteral("updated_utc"), m_lastUpdatedUtc.toUTC().toString(Qt::ISODate));
    root.insert(QStringLiteral("rates"), ratesObj);

    QFile file(m_cachePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }
}

void CurrencyProvider::refreshIfStale() {
    if (m_offlineOnly || m_refreshInFlight) {
        return;
    }
    const QDateTime nowUtc = QDateTime::currentDateTimeUtc();
    if (m_lastUpdatedUtc.isValid() && m_lastUpdatedUtc.secsTo(nowUtc) < 6 * 3600) {
        return;
    }

    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
    }

    m_refreshInFlight = true;
    QNetworkRequest req(QUrl(QStringLiteral("https://open.er-api.com/v6/latest/USD")));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zethropol-QuickConverter/0.1.0"));
    req.setTransferTimeout(4500);

    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_refreshInFlight = false;
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            return;
        }
        const QJsonObject ratesObj = doc.object().value(QStringLiteral("rates")).toObject();
        if (ratesObj.isEmpty()) {
            return;
        }
        for (auto it = ratesObj.begin(); it != ratesObj.end(); ++it) {
            if (it.value().isDouble() && it.value().toDouble() > 0.0) {
                m_usdRates.insert(it.key().toUpper(), it.value().toDouble());
            }
        }
        m_lastUpdatedUtc = QDateTime::currentDateTimeUtc();
        const QDateTime localTs = m_lastUpdatedUtc.toLocalTime();
        m_sourceLabel = QStringLiteral("Canlı kur · %1").arg(localTs.toString(QStringLiteral("HH:mm")));
        saveCache();
        emit ratesUpdated();
    });
}

bool CurrencyProvider::hasCurrency(const QString &code) const {
    return m_usdRates.contains(code.toUpper());
}

QString CurrencyProvider::normalizeCode(const QString &token) const {
    const QString t = token.trimmed().toLower();
    if (t.isEmpty()) {
        return {};
    }
    static const QHash<QString, QString> kAliases = {
        {QStringLiteral("$"), QStringLiteral("USD")},
        {QStringLiteral("usd"), QStringLiteral("USD")},
        {QStringLiteral("dolar"), QStringLiteral("USD")},
        {QStringLiteral("dollar"), QStringLiteral("USD")},
        {QStringLiteral("dollars"), QStringLiteral("USD")},
        {QStringLiteral("€"), QStringLiteral("EUR")},
        {QStringLiteral("eur"), QStringLiteral("EUR")},
        {QStringLiteral("euro"), QStringLiteral("EUR")},
        {QStringLiteral("avro"), QStringLiteral("EUR")},
        {QStringLiteral("₺"), QStringLiteral("TRY")},
        {QStringLiteral("tl"), QStringLiteral("TRY")},
        {QStringLiteral("try"), QStringLiteral("TRY")},
        {QStringLiteral("lira"), QStringLiteral("TRY")},
        {QStringLiteral("£"), QStringLiteral("GBP")},
        {QStringLiteral("gbp"), QStringLiteral("GBP")},
        {QStringLiteral("sterlin"), QStringLiteral("GBP")},
        {QStringLiteral("pound"), QStringLiteral("GBP")},
        {QStringLiteral("¥"), QStringLiteral("JPY")},
        {QStringLiteral("jpy"), QStringLiteral("JPY")},
        {QStringLiteral("yen"), QStringLiteral("JPY")},
        {QStringLiteral("chf"), QStringLiteral("CHF")},
        {QStringLiteral("frank"), QStringLiteral("CHF")},
        {QStringLiteral("cad"), QStringLiteral("CAD")},
        {QStringLiteral("aud"), QStringLiteral("AUD")},
        {QStringLiteral("cny"), QStringLiteral("CNY")},
        {QStringLiteral("yuan"), QStringLiteral("CNY")},
        {QStringLiteral("rub"), QStringLiteral("RUB")},
        {QStringLiteral("ruble"), QStringLiteral("RUB")},
        {QStringLiteral("sar"), QStringLiteral("SAR")},
        {QStringLiteral("aed"), QStringLiteral("AED")},
        {QStringLiteral("sek"), QStringLiteral("SEK")},
        {QStringLiteral("nok"), QStringLiteral("NOK")},
        {QStringLiteral("pln"), QStringLiteral("PLN")},
        {QStringLiteral("inr"), QStringLiteral("INR")},
        {QStringLiteral("krw"), QStringLiteral("KRW")},
        {QStringLiteral("brl"), QStringLiteral("BRL")},
        {QStringLiteral("azn"), QStringLiteral("AZN")},
        {QStringLiteral("manat"), QStringLiteral("AZN")},
        {QStringLiteral("btc"), QStringLiteral("BTC")},
        {QStringLiteral("bitcoin"), QStringLiteral("BTC")},
        {QStringLiteral("eth"), QStringLiteral("ETH")},
        {QStringLiteral("ethereum"), QStringLiteral("ETH")},
    };
    const auto it = kAliases.constFind(t);
    if (it != kAliases.constEnd()) {
        return it.value();
    }
    const QString upper = t.toUpper();
    if (upper.size() == 3 && m_usdRates.contains(upper)) {
        return upper;
    }
    return {};
}

QString CurrencyProvider::symbolFor(const QString &code) const {
    const QString c = code.toUpper();
    if (c == QStringLiteral("TRY")) return QStringLiteral("₺");
    if (c == QStringLiteral("USD")) return QStringLiteral("$");
    if (c == QStringLiteral("EUR")) return QStringLiteral("€");
    if (c == QStringLiteral("GBP")) return QStringLiteral("£");
    if (c == QStringLiteral("JPY")) return QStringLiteral("¥");
    return c;
}

bool CurrencyProvider::convert(double amount, const QString &fromCode, const QString &toCode, double &outValue) const {
    const QString from = fromCode.toUpper();
    const QString to = toCode.toUpper();
    if (!m_usdRates.contains(from) || !m_usdRates.contains(to)) {
        return false;
    }
    const double fromRate = m_usdRates.value(from);
    const double toRate = m_usdRates.value(to);
    if (fromRate <= 0.0 || toRate <= 0.0) {
        return false;
    }
    const double inUsd = amount / fromRate;
    outValue = inUsd * toRate;
    return true;
}

void CurrencyProvider::setCustomRates(const QHash<QString, double> &usdRates, const QString &sourceLabel) {
    m_usdRates = usdRates;
    m_sourceLabel = sourceLabel;
}

QString CurrencyProvider::sourceLabel() const {
    return m_sourceLabel;
}

} // namespace zethropol::converter

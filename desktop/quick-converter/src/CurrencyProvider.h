#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace zethropol::converter {

class CurrencyProvider : public QObject {
    Q_OBJECT
public:
    explicit CurrencyProvider(QObject *parent = nullptr);

    void setOfflineOnly(bool offline);
    bool isOfflineOnly() const { return m_offlineOnly; }

    void setCachePath(const QString &path);
    void loadCache();
    void refreshIfStale();

    bool hasCurrency(const QString &code) const;
    QString normalizeCode(const QString &token) const;
    QString symbolFor(const QString &code) const;

    // Converts amount from `fromCode` to `toCode` via USD pivot.
    bool convert(double amount, const QString &fromCode, const QString &toCode, double &outValue) const;

    // For deterministic unit testing.
    void setCustomRates(const QHash<QString, double> &usdRates, const QString &sourceLabel);

    QString sourceLabel() const;

signals:
    void ratesUpdated();

private:
    void initFallbackRates();
    void saveCache() const;

    QHash<QString, double> m_usdRates; // 1 USD = X currency
    QDateTime m_lastUpdatedUtc;
    QString m_sourceLabel;
    QString m_cachePath;
    bool m_offlineOnly = false;
    bool m_refreshInFlight = false;
    QNetworkAccessManager *m_nam = nullptr;
};

} // namespace zethropol::converter

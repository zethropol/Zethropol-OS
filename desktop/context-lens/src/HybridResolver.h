#pragma once

#include "ContextTypes.h"
#include <QNetworkAccessManager>
#include <QObject>

namespace zethropol::lens {

class HybridResolver : public QObject {
    Q_OBJECT
public:
    explicit HybridResolver(QObject *parent = nullptr);

    void setOfflineOnly(bool offlineOnly);
    bool offlineOnly() const { return m_offlineOnly; }

    void resolveText(const QString &rawText, bool fromQr = false);

signals:
    void resolved(const zethropol::lens::LensResult &result);

private:
    void fetchOnlineTranslation(const QString &text, const QString &sourceLang, const QString &targetLang);
    void fetchWikipediaSummary(const QString &term, const QString &wikiLang, bool fallbackToTranslation);
    void emitFallbackPlain(const QString &clean, const QString &reason);

    QNetworkAccessManager m_nam;
    bool m_offlineOnly = false;
};

} // namespace zethropol::lens

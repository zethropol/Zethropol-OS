#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace zethropol::serendipity {

class SerendipityModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QVariantMap currentLocation READ currentLocation NOTIFY currentLocationChanged)
    Q_PROPERTY(QString currentSummary READ currentSummary NOTIFY currentLocationChanged)
    Q_PROPERTY(QString currentImageUrl READ currentImageUrl NOTIFY imageChanged)
    Q_PROPERTY(bool imageAvailable READ imageAvailable NOTIFY imageChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool offlineFallback READ offlineFallback NOTIFY imageChanged)
    Q_PROPERTY(QString imageStatusText READ imageStatusText NOTIFY imageChanged)
    Q_PROPERTY(QString activeCycleKey READ activeCycleKey NOTIFY stateChanged)
    Q_PROPERTY(int catalogSize READ catalogSize NOTIFY catalogChanged)
    Q_PROPERTY(int shownCount READ shownCount NOTIFY stateChanged)
    Q_PROPERTY(int cycleCount READ cycleCount NOTIFY stateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorChanged)
    Q_PROPERTY(bool stateCorrupted READ stateCorrupted NOTIFY errorChanged)

public:
    explicit SerendipityModel(QObject *parent = nullptr);
    ~SerendipityModel() override;

    QVariantMap currentLocation() const { return m_currentLocation; }
    QString currentSummary() const { return m_currentSummary; }
    QString currentImageUrl() const { return m_currentImageUrl; }
    bool imageAvailable() const { return m_imageAvailable; }
    bool loading() const { return m_loading; }
    bool offlineFallback() const { return m_offlineFallback; }
    QString imageStatusText() const { return m_imageStatusText; }
    QString activeCycleKey() const { return m_activeCycleKey; }
    int catalogSize() const { return m_catalog.size(); }
    int shownCount() const { return m_shownIds.size(); }
    int cycleCount() const { return m_cycleCount; }
    QString lastError() const { return m_lastError; }
    bool stateCorrupted() const { return m_stateCorrupted; }

    Q_INVOKABLE static QString computeCycleKey(const QDateTime &utcDateTime);
    Q_INVOKABLE static QString categoryLabelTr(const QString &categoryId);
    Q_INVOKABLE static bool isAllowedHttpsUrl(const QUrl &url);
    Q_INVOKABLE static QUrl buildGibsImageUrl(double latitude, double longitude, int zoomLevel);
    Q_INVOKABLE static QUrl resolvePrimaryImageUrl(const QVariantMap &loc);
    Q_INVOKABLE static QString buildMapUrl(double latitude, double longitude, int zoomLevel);
    Q_INVOKABLE static QString formatTwoSentences(const QString &rawText,
                                                  const QString &fallback1,
                                                  const QString &fallback2);

    Q_INVOKABLE void discoverNext();
    Q_INVOKABLE void refreshDailyCycle();
    Q_INVOKABLE bool reloadCatalog();
    Q_INVOKABLE void clearImageCache();

    // Test seams (not exposed to QML)
    void setDataDirectoryOverride(const QString &dirPath);
    void setCacheDirectoryOverride(const QString &dirPath);
    void setClockOverride(const QDateTime &utcNow);
    void clearClockOverride();
    void setNetworkEnabled(bool enabled);
    void setMaxCacheBytes(qint64 maxBytes);
    QVariantList allLocations() const { return m_catalog; }
    QStringList shownIds() const { return m_shownIds; }
    QString lastShownId() const { return m_lastShownId; }

signals:
    void currentLocationChanged();
    void imageChanged();
    void loadingChanged();
    void stateChanged();
    void catalogChanged();
    void errorChanged();

private:
    QDateTime nowUtc() const;
    QString stateFilePath() const;
    QString externalCatalogDirPath() const;
    QString imageCacheDirPath() const;

    bool loadCatalogInternal();
    bool loadCatalogFromFile(const QString &filePath, QVariantList &outList) const;
    void loadStateInternal();
    bool saveStateInternal() const;
    void pruneShownIdsAgainstCatalog();

    void ensureActiveLocation(bool forceNew);
    QVariantMap pickNextUnshownLocation();
    void applyLocation(const QVariantMap &loc);
    void fetchRemoteAssets(const QVariantMap &loc);
    void downloadImageUrl(const QString &id, const QString &cachedPath, const QUrl &url, const QUrl &fallbackUrl);
    void cancelPendingRequests();
    void enforceCacheLruLimit() const;
    void setLoading(bool v);
    void setLastError(const QString &err);

    QVariantList m_catalog;
    QVariantMap m_currentLocation;
    QString m_currentSummary;
    QString m_currentImageUrl;
    bool m_imageAvailable = false;
    bool m_loading = false;
    bool m_offlineFallback = false;
    QString m_imageStatusText;

    QString m_activeCycleKey;
    QString m_activeLocationId;
    QString m_lastShownId;
    QStringList m_shownIds;
    QStringList m_recentCategories;
    int m_cycleCount = 1;
    bool m_stateCorrupted = false;
    QString m_lastError;

    QString m_dataDirOverride;
    QString m_cacheDirOverride;
    QDateTime m_clockOverride;
    bool m_hasClockOverride = false;
    bool m_networkEnabled = true;
    qint64 m_maxCacheBytes = 128LL * 1024 * 1024; // 128 MiB LRU cap for high-res imagery

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_imageReply;
    QPointer<QNetworkReply> m_wikiReply;
    QTimer m_cycleTimer;
};

} // namespace zethropol::serendipity

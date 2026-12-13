#include "SerendipityModel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimeZone>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>

static void initSerendipityResources()
{
    Q_INIT_RESOURCE(serendipity_data);
}

namespace zethropol::serendipity {

namespace {

constexpr qint64 kMaxStateFileBytes = 512 * 1024;    // 512 KiB
constexpr qint64 kMaxImageBytes = 12 * 1024 * 1024;  // 12 MiB per high-res image
constexpr int kNetworkTimeoutMs = 15000;

const QStringList &allowedHttpsHosts()
{
    static const QStringList kHosts = {
        QStringLiteral("gibs.earthdata.nasa.gov"),
        QStringLiteral("tr.wikipedia.org"),
        QStringLiteral("en.wikipedia.org"),
        QStringLiteral("upload.wikimedia.org"),
        QStringLiteral("thumb.wikimedia.org"),
        QStringLiteral("commons.wikimedia.org"),
    };
    return kHosts;
}

bool isValidLocationObject(const QJsonObject &obj)
{
    const QString id = obj.value(QStringLiteral("id")).toString().trimmed();
    const QString name = obj.value(QStringLiteral("name")).toString().trimmed();
    const QString country = obj.value(QStringLiteral("country")).toString().trimmed();
    const QString category = obj.value(QStringLiteral("category")).toString().trimmed();
    if (id.isEmpty() || name.isEmpty() || country.isEmpty() || category.isEmpty()) {
        return false;
    }
    if (!obj.value(QStringLiteral("latitude")).isDouble() || !obj.value(QStringLiteral("longitude")).isDouble()) {
        return false;
    }
    const double lat = obj.value(QStringLiteral("latitude")).toDouble();
    const double lon = obj.value(QStringLiteral("longitude")).toDouble();
    if (lat < -90.0 || lat > 90.0 || lon < -180.0 || lon > 180.0) {
        return false;
    }
    const QJsonArray summary = obj.value(QStringLiteral("fallbackSummaryTr")).toArray();
    if (summary.size() < 2 || summary.at(0).toString().trimmed().isEmpty()
        || summary.at(1).toString().trimmed().isEmpty()) {
        return false;
    }
    return true;
}

} // namespace

SerendipityModel::SerendipityModel(QObject *parent)
    : QObject(parent)
{
    initSerendipityResources();
    loadCatalogInternal();
    loadStateInternal();
    ensureActiveLocation(false);

    // Check every 60s for 19:00 Europe/Istanbul daily cycle transition
    m_cycleTimer.setInterval(60 * 1000);
    connect(&m_cycleTimer, &QTimer::timeout, this, &SerendipityModel::refreshDailyCycle);
    m_cycleTimer.start();
}

SerendipityModel::~SerendipityModel()
{
    cancelPendingRequests();
}

QString SerendipityModel::computeCycleKey(const QDateTime &utcDateTime)
{
    const QTimeZone istanbulTz(QByteArrayLiteral("Europe/Istanbul"));
    const QDateTime utc = utcDateTime.isValid() ? utcDateTime.toUTC() : QDateTime::currentDateTimeUtc();
    const QDateTime local = istanbulTz.isValid() ? utc.toTimeZone(istanbulTz) : utc;

    QDate cycleDate = local.date();
    if (local.time().hour() < 19) {
        cycleDate = cycleDate.addDays(-1);
    }
    return cycleDate.toString(QStringLiteral("yyyy-MM-dd"));
}

QString SerendipityModel::categoryLabelTr(const QString &categoryId)
{
    if (categoryId == QLatin1String("natural"))  return QStringLiteral("Doğal Oluşumlar");
    if (categoryId == QLatin1String("historic")) return QStringLiteral("Tarihî Alanlar");
    if (categoryId == QLatin1String("unusual"))  return QStringLiteral("Sıra Dışı Yerler");
    if (categoryId == QLatin1String("island"))   return QStringLiteral("Adalar ve Uzak Yerleşimler");
    if (categoryId == QLatin1String("geology"))  return QStringLiteral("Jeolojik Oluşumlar");
    if (categoryId == QLatin1String("culture"))  return QStringLiteral("Kültürel Miras");
    return QStringLiteral("Keşif");
}

bool SerendipityModel::isAllowedHttpsUrl(const QUrl &url)
{
    if (!url.isValid() || url.scheme().compare(QLatin1String("https"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    const QString host = url.host().toLower();
    return allowedHttpsHosts().contains(host);
}

QUrl SerendipityModel::buildGibsImageUrl(double latitude, double longitude, int zoomLevel)
{
    const int z = qBound(4, zoomLevel, 10);
    // Approximate half-span in degrees based on zoom level
    const double halfLat = std::max(0.12, 32.0 / std::pow(2.0, z - 2));
    const double halfLon = halfLat * 1.6;

    const double minLat = std::max(-85.0, latitude - halfLat);
    const double maxLat = std::min(85.0, latitude + halfLat);
    const double minLon = std::max(-180.0, longitude - halfLon);
    const double maxLon = std::min(180.0, longitude + halfLon);

    QUrl url(QStringLiteral("https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("SERVICE"), QStringLiteral("WMS"));
    query.addQueryItem(QStringLiteral("REQUEST"), QStringLiteral("GetMap"));
    query.addQueryItem(QStringLiteral("VERSION"), QStringLiteral("1.1.1"));
    query.addQueryItem(QStringLiteral("LAYERS"), QStringLiteral("BlueMarble_ShadedRelief_Bathymetry"));
    query.addQueryItem(QStringLiteral("STYLES"), QString());
    query.addQueryItem(QStringLiteral("FORMAT"), QStringLiteral("image/jpeg"));
    query.addQueryItem(QStringLiteral("SRS"), QStringLiteral("EPSG:4326"));
    query.addQueryItem(QStringLiteral("BBOX"),
                       QStringLiteral("%1,%2,%3,%4")
                           .arg(minLon, 0, 'f', 4)
                           .arg(minLat, 0, 'f', 4)
                           .arg(maxLon, 0, 'f', 4)
                           .arg(maxLat, 0, 'f', 4));
    query.addQueryItem(QStringLiteral("WIDTH"), QStringLiteral("1024"));
    query.addQueryItem(QStringLiteral("HEIGHT"), QStringLiteral("640"));
    url.setQuery(query);
    return url;
}

QUrl SerendipityModel::resolvePrimaryImageUrl(const QVariantMap &loc)
{
    const QVariantMap imagery = loc.value(QStringLiteral("imagery")).toMap();
    const QString photoUrlStr = imagery.value(QStringLiteral("photoUrl")).toString().trimmed();
    if (!photoUrlStr.isEmpty()) {
        const QUrl photoUrl(photoUrlStr);
        if (isAllowedHttpsUrl(photoUrl)) {
            return photoUrl;
        }
    }
    const double lat = loc.value(QStringLiteral("latitude")).toDouble();
    const double lon = loc.value(QStringLiteral("longitude")).toDouble();
    const int zoom = imagery.value(QStringLiteral("zoomLevel"), 8).toInt();
    return buildGibsImageUrl(lat, lon, zoom);
}

QString SerendipityModel::buildMapUrl(double latitude, double longitude, int zoomLevel)
{
    const int z = qBound(4, zoomLevel, 14);
    return QStringLiteral("https://www.openstreetmap.org/?mlat=%1&mlon=%2#map=%3/%1/%2")
        .arg(latitude, 0, 'f', 4)
        .arg(longitude, 0, 'f', 4)
        .arg(z);
}

QString SerendipityModel::formatTwoSentences(const QString &rawText,
                                             const QString &fallback1,
                                             const QString &fallback2)
{
    const QString cleaned = rawText.simplified();
    if (!cleaned.isEmpty()) {
        static const QStringList kAbbrevs = {
            QStringLiteral("M.Ö."), QStringLiteral("M.S."), QStringLiteral("km."),
            QStringLiteral("vb."), QStringLiteral("örn."), QStringLiteral("yy."),
            QStringLiteral("Dr."), QStringLiteral("Prof.")
        };

        QStringList sentences;
        int start = 0;
        for (int i = 0; i < cleaned.size(); ++i) {
            const QChar ch = cleaned.at(i);
            if (ch == QLatin1Char('.') || ch == QLatin1Char('!') || ch == QLatin1Char('?')) {
                const bool atEnd = (i + 1 >= cleaned.size());
                const bool followedBySpace = (!atEnd && cleaned.at(i + 1).isSpace());
                if (!atEnd && !followedBySpace) {
                    continue;
                }
                const QString candidate = cleaned.mid(start, i - start + 1).trimmed();
                bool isAbbrev = false;
                for (const QString &ab : kAbbrevs) {
                    if (candidate.endsWith(ab, Qt::CaseInsensitive)) {
                        isAbbrev = true;
                        break;
                    }
                }
                if (isAbbrev) {
                    continue;
                }
                if (candidate.size() >= 15) {
                    sentences.append(candidate);
                    start = i + 1;
                    if (sentences.size() == 2) {
                        break;
                    }
                }
            }
        }
        if (sentences.size() == 2) {
            return sentences.at(0) + QLatin1Char(' ') + sentences.at(1);
        }
    }

    const QString f1 = fallback1.trimmed();
    const QString f2 = fallback2.trimmed();
    if (!f1.isEmpty() && !f2.isEmpty()) {
        return f1 + QLatin1Char(' ') + f2;
    }
    return f1.isEmpty() ? f2 : f1;
}

QDateTime SerendipityModel::nowUtc() const
{
    return m_hasClockOverride ? m_clockOverride : QDateTime::currentDateTimeUtc();
}

QString SerendipityModel::stateFilePath() const
{
    const QString base = m_dataDirOverride.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : m_dataDirOverride;
    QDir().mkpath(base);
    return base + QStringLiteral("/zethropol_serendipity_state.json");
}

QString SerendipityModel::externalCatalogDirPath() const
{
    const QString base = m_dataDirOverride.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : m_dataDirOverride;
    return base + QStringLiteral("/catalogs");
}

QString SerendipityModel::imageCacheDirPath() const
{
    const QString base = m_cacheDirOverride.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/serendipity")
        : m_cacheDirOverride;
    const QString imgDir = base + QStringLiteral("/images");
    QDir().mkpath(imgDir);
    return imgDir;
}

bool SerendipityModel::loadCatalogFromFile(const QString &filePath, QVariantList &outList) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("locations")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        if (isValidLocationObject(obj)) {
            outList.append(obj.toVariantMap());
        }
    }
    return !outList.isEmpty();
}

bool SerendipityModel::loadCatalogInternal()
{
    QVariantList merged;
    QHash<QString, int> idToIndex;

    auto mergeFrom = [&](const QString &path) {
        QVariantList items;
        if (!loadCatalogFromFile(path, items)) {
            return;
        }
        for (const QVariant &v : items) {
            const QVariantMap map = v.toMap();
            const QString id = map.value(QStringLiteral("id")).toString();
            if (idToIndex.contains(id)) {
                merged[idToIndex.value(id)] = map;
            } else {
                idToIndex.insert(id, merged.size());
                merged.append(map);
            }
        }
    };

    // 1. Embedded 100-location catalog
    mergeFrom(QStringLiteral(":/serendipity/data/locations.json"));

    // 2. Optional external catalogs (supports unlimited expansion)
    const QDir extDir(externalCatalogDirPath());
    if (extDir.exists()) {
        const QStringList files = extDir.entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        for (const QString &f : files) {
            mergeFrom(extDir.filePath(f));
        }
    }

    if (merged.isEmpty()) {
        setLastError(QStringLiteral("Konum kataloğu yüklenemedi."));
        return false;
    }

    m_catalog = merged;
    pruneShownIdsAgainstCatalog();
    emit catalogChanged();
    return true;
}

void SerendipityModel::loadStateInternal()
{
    m_stateCorrupted = false;
    const QString path = stateFilePath();
    QFile file(path);
    if (!file.exists()) {
        return; // Clean first run
    }
    if (file.size() > kMaxStateFileBytes || !file.open(QIODevice::ReadOnly)) {
        m_stateCorrupted = true;
        setLastError(QStringLiteral("Kalıcı durum dosyası okunamadı; mevcut dosya korunuyor."));
        return;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_stateCorrupted = true;
        setLastError(QStringLiteral("Kalıcı durum dosyası bozuk; mevcut dosya üzerine yazılmayacak."));
        return;
    }

    const QJsonObject root = doc.object();
    m_activeCycleKey = root.value(QStringLiteral("activeCycleKey")).toString();
    m_activeLocationId = root.value(QStringLiteral("activeLocationId")).toString();
    m_lastShownId = root.value(QStringLiteral("lastShownId")).toString();
    m_cycleCount = std::max(1, root.value(QStringLiteral("cycleCount")).toInt(1));

    m_shownIds.clear();
    const QJsonArray shownArr = root.value(QStringLiteral("shownIds")).toArray();
    for (const QJsonValue &v : shownArr) {
        const QString id = v.toString().trimmed();
        if (!id.isEmpty() && !m_shownIds.contains(id)) {
            m_shownIds.append(id);
        }
    }

    m_recentCategories.clear();
    const QJsonArray catArr = root.value(QStringLiteral("recentCategories")).toArray();
    for (const QJsonValue &v : catArr) {
        const QString c = v.toString().trimmed();
        if (!c.isEmpty()) {
            m_recentCategories.append(c);
        }
    }

    pruneShownIdsAgainstCatalog();
    emit stateChanged();
}

bool SerendipityModel::saveStateInternal() const
{
    // Never overwrite a corrupted state file silently
    if (m_stateCorrupted) {
        return false;
    }

    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("activeCycleKey"), m_activeCycleKey);
    root.insert(QStringLiteral("activeLocationId"), m_activeLocationId);
    root.insert(QStringLiteral("lastShownId"), m_lastShownId);
    root.insert(QStringLiteral("cycleCount"), m_cycleCount);

    QJsonArray shownArr;
    for (const QString &id : m_shownIds) {
        shownArr.append(id);
    }
    root.insert(QStringLiteral("shownIds"), shownArr);

    QJsonArray catArr;
    for (const QString &c : m_recentCategories) {
        catArr.append(c);
    }
    root.insert(QStringLiteral("recentCategories"), catArr);

    QSaveFile out(stateFilePath());
    if (!out.open(QIODevice::WriteOnly)) {
        return false;
    }
    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return out.commit();
}

void SerendipityModel::pruneShownIdsAgainstCatalog()
{
    QSet<QString> validIds;
    for (const QVariant &v : m_catalog) {
        validIds.insert(v.toMap().value(QStringLiteral("id")).toString());
    }
    QStringList cleaned;
    for (const QString &id : m_shownIds) {
        if (validIds.contains(id)) {
            cleaned.append(id);
        }
    }
    m_shownIds = cleaned;
    if (!m_activeLocationId.isEmpty() && !validIds.contains(m_activeLocationId)) {
        m_activeLocationId.clear();
    }
}

QVariantMap SerendipityModel::pickNextUnshownLocation()
{
    if (m_catalog.isEmpty()) {
        return {};
    }

    QSet<QString> shownSet(m_shownIds.begin(), m_shownIds.end());
    QVariantList unshown;
    for (const QVariant &v : m_catalog) {
        const QVariantMap m = v.toMap();
        if (!shownSet.contains(m.value(QStringLiteral("id")).toString())) {
            unshown.append(m);
        }
    }

    // Only reset when the entire catalog has been exhausted
    if (unshown.isEmpty()) {
        m_shownIds.clear();
        m_cycleCount += 1;
        for (const QVariant &v : m_catalog) {
            const QVariantMap m = v.toMap();
            const QString id = m.value(QStringLiteral("id")).toString();
            // New cycle must not start with the previous cycle's last shown location
            if (m_catalog.size() > 1 && id == m_lastShownId) {
                continue;
            }
            unshown.append(m);
        }
    }

    // Prefer categories not used in the last 2 discoveries for balanced variety
    QVariantList preferred;
    for (const QVariant &v : unshown) {
        const QString cat = v.toMap().value(QStringLiteral("category")).toString();
        if (!m_recentCategories.contains(cat)) {
            preferred.append(v);
        }
    }

    const QVariantList &pool = preferred.isEmpty() ? unshown : preferred;
    const int idx = static_cast<int>(QRandomGenerator::global()->bounded(pool.size()));
    const QVariantMap chosen = pool.at(idx).toMap();

    const QString chosenId = chosen.value(QStringLiteral("id")).toString();
    const QString chosenCat = chosen.value(QStringLiteral("category")).toString();
    if (!m_shownIds.contains(chosenId)) {
        m_shownIds.append(chosenId);
    }
    m_lastShownId = chosenId;
    m_recentCategories.append(chosenCat);
    while (m_recentCategories.size() > 2) {
        m_recentCategories.removeFirst();
    }

    return chosen;
}

void SerendipityModel::ensureActiveLocation(bool forceNew)
{
    if (m_catalog.isEmpty()) {
        return;
    }

    const QString todayKey = computeCycleKey(nowUtc());
    const bool cycleChanged = (m_activeCycleKey != todayKey);

    if (!forceNew && !cycleChanged && !m_activeLocationId.isEmpty()) {
        for (const QVariant &v : m_catalog) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("id")).toString() == m_activeLocationId) {
                applyLocation(m);
                return;
            }
        }
    }

    const QVariantMap chosen = pickNextUnshownLocation();
    if (chosen.isEmpty()) {
        return;
    }

    m_activeCycleKey = todayKey;
    m_activeLocationId = chosen.value(QStringLiteral("id")).toString();
    saveStateInternal();
    emit stateChanged();
    applyLocation(chosen);
}

void SerendipityModel::applyLocation(const QVariantMap &loc)
{
    cancelPendingRequests();
    m_currentLocation = loc;

    const QVariantList fb = loc.value(QStringLiteral("fallbackSummaryTr")).toList();
    const QString f1 = fb.size() > 0 ? fb.at(0).toString() : QString();
    const QString f2 = fb.size() > 1 ? fb.at(1).toString() : QString();
    m_currentSummary = formatTwoSentences(QString(), f1, f2);
    emit currentLocationChanged();

    // Check LRU disk image cache first (_hq.img invalidates legacy 512x320 blobs)
    const QString id = loc.value(QStringLiteral("id")).toString();
    const QString cachedPath = imageCacheDirPath() + QLatin1Char('/') + id + QStringLiteral("_hq.img");
    if (QFile::exists(cachedPath) && QFileInfo(cachedPath).size() > 0) {
        m_currentImageUrl = QUrl::fromLocalFile(cachedPath).toString();
        m_imageAvailable = true;
        m_offlineFallback = false;
        m_imageStatusText = QString();
        emit imageChanged();
        if (m_networkEnabled) {
            fetchRemoteAssets(loc);
        }
        return;
    }

    if (!m_networkEnabled) {
        m_currentImageUrl.clear();
        m_imageAvailable = false;
        m_offlineFallback = true;
        m_imageStatusText = QStringLiteral("Çevrimdışı mod — uydu görüntüsü önbellekte yok");
        emit imageChanged();
        return;
    }

    m_currentImageUrl.clear();
    m_imageAvailable = false;
    m_offlineFallback = false;
    m_imageStatusText = QStringLiteral("Uydu görüntüsü yükleniyor...");
    emit imageChanged();
    fetchRemoteAssets(loc);
}

void SerendipityModel::fetchRemoteAssets(const QVariantMap &loc)
{
    const QString id = loc.value(QStringLiteral("id")).toString();
    const double lat = loc.value(QStringLiteral("latitude")).toDouble();
    const double lon = loc.value(QStringLiteral("longitude")).toDouble();
    const QVariantMap imagery = loc.value(QStringLiteral("imagery")).toMap();
    const int zoom = imagery.value(QStringLiteral("zoomLevel"), 8).toInt();

    // 1. Fetch primary high-res photo (Wikimedia Commons) with automatic NASA GIBS 1024x640 fallback
    const QString cachedPath = imageCacheDirPath() + QLatin1Char('/') + id + QStringLiteral("_hq.img");
    if (!QFile::exists(cachedPath)) {
        const QUrl primaryUrl = resolvePrimaryImageUrl(loc);
        const QUrl gibsFallback = buildGibsImageUrl(lat, lon, zoom);
        const QUrl fallbackUrl = (primaryUrl != gibsFallback) ? gibsFallback : QUrl();
        downloadImageUrl(id, cachedPath, primaryUrl, fallbackUrl);
    }

    // 2. Fetch Turkish Wikipedia REST summary
    const QString wikiTitle = loc.value(QStringLiteral("wikipediaTitleTr")).toString().trimmed();
    if (!wikiTitle.isEmpty()) {
        const QUrl wikiUrl(QStringLiteral("https://tr.wikipedia.org/api/rest_v1/page/summary/")
                           + QString::fromUtf8(QUrl::toPercentEncoding(wikiTitle)));
        if (isAllowedHttpsUrl(wikiUrl)) {
            QNetworkRequest req(wikiUrl);
            req.setHeader(QNetworkRequest::UserAgentHeader,
                          QStringLiteral("ZethropolSerendipity/0.1 (https://github.com/zethropol/Zethropol-OS)"));
            req.setTransferTimeout(kNetworkTimeoutMs);
            m_wikiReply = m_nam.get(req);
            connect(m_wikiReply, &QNetworkReply::finished, this, [this, id, loc]() {
                if (!m_wikiReply) {
                    return;
                }
                QNetworkReply *reply = m_wikiReply;
                m_wikiReply = nullptr;
                reply->deleteLater();
                setLoading(m_imageReply != nullptr);

                if (m_activeLocationId != id || reply->error() != QNetworkReply::NoError) {
                    return;
                }
                const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
                const QString extract = doc.object().value(QStringLiteral("extract")).toString();
                if (!extract.trimmed().isEmpty()) {
                    const QVariantList fb = loc.value(QStringLiteral("fallbackSummaryTr")).toList();
                    const QString f1 = fb.size() > 0 ? fb.at(0).toString() : QString();
                    const QString f2 = fb.size() > 1 ? fb.at(1).toString() : QString();
                    m_currentSummary = formatTwoSentences(extract, f1, f2);
                    emit currentLocationChanged();
                }
            });
        }
    }
}

void SerendipityModel::downloadImageUrl(const QString &id,
                                        const QString &cachedPath,
                                        const QUrl &url,
                                        const QUrl &fallbackUrl)
{
    if (!isAllowedHttpsUrl(url)) {
        if (fallbackUrl.isValid() && fallbackUrl != url) {
            downloadImageUrl(id, cachedPath, fallbackUrl, QUrl());
        }
        return;
    }

    setLoading(true);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("ZethropolSerendipity/0.2 (https://github.com/zethropol/Zethropol-OS)"));
    req.setTransferTimeout(kNetworkTimeoutMs);
    m_imageReply = m_nam.get(req);
    connect(m_imageReply, &QNetworkReply::finished, this, [this, id, cachedPath, fallbackUrl]() {
        if (!m_imageReply) {
            return;
        }
        QNetworkReply *reply = m_imageReply;
        m_imageReply = nullptr;
        reply->deleteLater();
        setLoading(m_wikiReply != nullptr);

        if (m_activeLocationId != id) {
            return;
        }
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray bytes = reply->readAll();
            QImage img;
            if (bytes.size() > 0 && bytes.size() <= kMaxImageBytes && img.loadFromData(bytes)
                && img.width() >= 320 && img.height() >= 200) {
                QSaveFile out(cachedPath);
                if (out.open(QIODevice::WriteOnly)) {
                    out.write(bytes);
                    out.commit();
                    enforceCacheLruLimit();
                }
                m_currentImageUrl = QUrl::fromLocalFile(cachedPath).toString();
                m_imageAvailable = true;
                m_offlineFallback = false;
                m_imageStatusText.clear();
                emit imageChanged();
                return;
            }
        }
        // Seamless fallback to NASA GIBS 1024x640 if primary photo failed
        if (fallbackUrl.isValid() && isAllowedHttpsUrl(fallbackUrl)) {
            downloadImageUrl(id, cachedPath, fallbackUrl, QUrl());
            return;
        }
        m_currentImageUrl.clear();
        m_imageAvailable = false;
        m_offlineFallback = true;
        m_imageStatusText = QStringLiteral("Görsel alınamadı — yerel bilgi gösteriliyor");
        emit imageChanged();
    });
}

void SerendipityModel::cancelPendingRequests()
{
    if (m_imageReply) {
        QNetworkReply *reply = m_imageReply;
        m_imageReply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (m_wikiReply) {
        QNetworkReply *reply = m_wikiReply;
        m_wikiReply = nullptr;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    setLoading(false);
}

void SerendipityModel::enforceCacheLruLimit() const
{
    QDir dir(imageCacheDirPath());
    QFileInfoList files = dir.entryInfoList({QStringLiteral("*.img"), QStringLiteral("*.jpg")}, QDir::Files);
    qint64 total = 0;
    for (const QFileInfo &fi : files) {
        total += fi.size();
    }
    if (total <= m_maxCacheBytes) {
        return;
    }
    // Sort oldest lastModified first (LRU eviction)
    std::sort(files.begin(), files.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return a.lastModified() < b.lastModified();
    });
    for (const QFileInfo &fi : files) {
        if (total <= m_maxCacheBytes) {
            break;
        }
        const qint64 sz = fi.size();
        if (QFile::remove(fi.absoluteFilePath())) {
            total -= sz;
        }
    }
}

void SerendipityModel::discoverNext()
{
    ensureActiveLocation(true);
}

void SerendipityModel::refreshDailyCycle()
{
    const QString todayKey = computeCycleKey(nowUtc());
    if (todayKey != m_activeCycleKey) {
        ensureActiveLocation(false);
    }
}

bool SerendipityModel::reloadCatalog()
{
    const bool ok = loadCatalogInternal();
    if (ok) {
        ensureActiveLocation(false);
        saveStateInternal();
        emit stateChanged();
    }
    return ok;
}

void SerendipityModel::clearImageCache()
{
    QDir dir(imageCacheDirPath());
    const QStringList files = dir.entryList({QStringLiteral("*.jpg")}, QDir::Files);
    for (const QString &f : files) {
        dir.remove(f);
    }
}

void SerendipityModel::setDataDirectoryOverride(const QString &dirPath)
{
    m_dataDirOverride = dirPath;
    m_activeCycleKey.clear();
    m_activeLocationId.clear();
    m_lastShownId.clear();
    m_shownIds.clear();
    m_recentCategories.clear();
    m_cycleCount = 1;
    m_stateCorrupted = false;
    loadCatalogInternal();
    loadStateInternal();
    ensureActiveLocation(false);
}

void SerendipityModel::setCacheDirectoryOverride(const QString &dirPath)
{
    m_cacheDirOverride = dirPath;
}

void SerendipityModel::setClockOverride(const QDateTime &utcNow)
{
    m_clockOverride = utcNow.toUTC();
    m_hasClockOverride = true;
}

void SerendipityModel::clearClockOverride()
{
    m_hasClockOverride = false;
}

void SerendipityModel::setNetworkEnabled(bool enabled)
{
    m_networkEnabled = enabled;
}

void SerendipityModel::setMaxCacheBytes(qint64 maxBytes)
{
    m_maxCacheBytes = std::max<qint64>(1024, maxBytes);
}

void SerendipityModel::setLoading(bool v)
{
    if (m_loading != v) {
        m_loading = v;
        emit loadingChanged();
    }
}

void SerendipityModel::setLastError(const QString &err)
{
    if (m_lastError != err) {
        m_lastError = err;
        emit errorChanged();
    }
}

} // namespace zethropol::serendipity

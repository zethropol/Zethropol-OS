#include "NewsModel.h"
#include "RssParser.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>

namespace zethropol::teknohaber {

namespace {

QList<QPair<QString, QPair<QString, QString>>> defaultFeeds() {
    // { SourceName, { FeedURL, SourceLang } }
    return {
        {QStringLiteral("Ars Technica"),        {QStringLiteral("https://feeds.arstechnica.com/arstechnica/technology-lab"), QStringLiteral("en")}},
        {QStringLiteral("MIT Tech Review"),     {QStringLiteral("https://www.technologyreview.com/feed/"),                  QStringLiteral("en")}},
        {QStringLiteral("IEEE Spectrum"),       {QStringLiteral("https://spectrum.ieee.org/feeds/feed.rss"),                QStringLiteral("en")}},
        {QStringLiteral("Hacker News (150+)"),  {QStringLiteral("https://hnrss.org/frontpage?points=150"),                  QStringLiteral("en")}},
        {QStringLiteral("Phoronix"),            {QStringLiteral("https://www.phoronix.com/rss.php"),                        QStringLiteral("en")}},
        {QStringLiteral("Evrim Ağacı"),         {QStringLiteral("https://evrimagaci.org/rss.xml"),                          QStringLiteral("tr")}},
    };
}

} // namespace

NewsModel::NewsModel(QObject *parent)
    : QAbstractListModel(parent)
    , m_translator(&m_nam, this) {
    m_systemLang = QLocale::system().name().left(2).toLower();
    if (m_systemLang.isEmpty() || m_systemLang == QStringLiteral("c")) {
        m_systemLang = QStringLiteral("tr");
    }

    QSettings settings(QStringLiteral("Zethropol"), QStringLiteral("TeknoHaber"));
    m_themeIndex = qBound(0, settings.value(QStringLiteral("themeIndex"), 0).toInt(), 2);

    loadCache();

    // Auto-refresh every 30 minutes
    m_refreshTimer.setInterval(30 * 60 * 1000);
    connect(&m_refreshTimer, &QTimer::timeout, this, &NewsModel::refresh);
    m_refreshTimer.start();

    refresh();
}

int NewsModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return m_visibleIndices.size();
}

QVariant NewsModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleIndices.size()) {
        return {};
    }
    const NewsItem &item = m_allItems.at(m_visibleIndices.at(index.row()));
    switch (role) {
    case IdRole:          return item.id;
    case TitleRole:       return item.title;
    case SummaryRole:     return item.summary;
    case DisplayTitleRole:
        return (m_widgetMode && !item.translatedTitle.isEmpty()) ? item.translatedTitle : item.title;
    case DisplaySummaryRole:
        return (m_widgetMode && !item.translatedSummary.isEmpty()) ? item.translatedSummary : item.summary;
    case UrlRole:         return item.url;
    case SourceNameRole:  return item.sourceName;
    case SourceLangRole:  return item.sourceLang;
    case CategoryRole:    return item.category;
    case PublishedTextRole:
        return item.publishedAt.toLocalTime().toString(QStringLiteral("dd.MM HH:mm"));
    }
    return {};
}

QHash<int, QByteArray> NewsModel::roleNames() const {
    return {
        {IdRole, "articleId"},
        {TitleRole, "originalTitle"},
        {SummaryRole, "originalSummary"},
        {DisplayTitleRole, "displayTitle"},
        {DisplaySummaryRole, "displaySummary"},
        {UrlRole, "articleUrl"},
        {SourceNameRole, "sourceName"},
        {SourceLangRole, "sourceLang"},
        {CategoryRole, "category"},
        {PublishedTextRole, "publishedText"},
    };
}

QString NewsModel::systemLanguageLabel() const {
    if (m_systemLang == QStringLiteral("tr")) return QStringLiteral("Türkçe");
    if (m_systemLang == QStringLiteral("en")) return QStringLiteral("English");
    if (m_systemLang == QStringLiteral("de")) return QStringLiteral("Deutsch");
    if (m_systemLang == QStringLiteral("fr")) return QStringLiteral("Français");
    return m_systemLang.toUpper();
}

void NewsModel::setWidgetMode(bool wm) {
    if (m_widgetMode == wm) return;
    m_widgetMode = wm;
    emit widgetModeChanged();
    if (m_widgetMode) {
        translateWidgetPreviewItems();
    }
    if (!m_visibleIndices.isEmpty()) {
        emit dataChanged(index(0), index(m_visibleIndices.size() - 1),
                         {DisplayTitleRole, DisplaySummaryRole});
    }
}

void NewsModel::setActiveCategory(const QString &cat) {
    if (m_activeCategory == cat) return;
    m_activeCategory = cat;
    emit activeCategoryChanged();
    rebuildVisible();
}

void NewsModel::setSearchQuery(const QString &query) {
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    emit searchQueryChanged();
    rebuildVisible();
}

void NewsModel::setThemeIndex(int idx) {
    const int clamped = qBound(0, idx, 2);
    if (m_themeIndex == clamped) return;
    m_themeIndex = clamped;
    QSettings settings(QStringLiteral("Zethropol"), QStringLiteral("TeknoHaber"));
    settings.setValue(QStringLiteral("themeIndex"), m_themeIndex);
    emit themeIndexChanged();
}

const NewsItem *NewsModel::findSelected() const {
    for (const NewsItem &item : m_allItems) {
        if (item.id == m_selectedId) return &item;
    }
    return nullptr;
}

NewsItem *NewsModel::findSelectedMutable() {
    for (NewsItem &item : m_allItems) {
        if (item.id == m_selectedId) return &item;
    }
    return nullptr;
}

QString NewsModel::selectedId() const { return m_selectedId; }

QString NewsModel::selectedTitle() const {
    const auto *item = findSelected();
    if (!item) return {};
    if (m_showTranslated && !item->translatedTitle.isEmpty()) return item->translatedTitle;
    return item->title;
}

QString NewsModel::selectedBody() const {
    const auto *item = findSelected();
    if (!item) return {};
    if (m_showTranslated && !item->translatedFullText.isEmpty()) return item->translatedFullText;
    return item->fullText;
}

QString NewsModel::selectedSource() const {
    const auto *item = findSelected();
    return item ? item->sourceName : QString{};
}

QString NewsModel::selectedSourceLang() const {
    const auto *item = findSelected();
    return item ? item->sourceLang.toUpper() : QString{};
}

QString NewsModel::selectedUrl() const {
    const auto *item = findSelected();
    return item ? item->url : QString{};
}

QString NewsModel::selectedCategory() const {
    const auto *item = findSelected();
    return item ? item->category : QString{};
}

QString NewsModel::selectedDate() const {
    const auto *item = findSelected();
    return item ? item->publishedAt.toLocalTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")) : QString{};
}

bool NewsModel::canTranslateSelected() const {
    const auto *item = findSelected();
    return item && item->sourceLang.toLower() != m_systemLang;
}

void NewsModel::setShowTranslated(bool show) {
    if (m_showTranslated == show) return;
    m_showTranslated = show;
    emit selectionChanged();
    if (m_showTranslated) {
        translateSelectedIfNeeded();
    }
}

void NewsModel::selectArticleById(const QString &id) {
    if (id.isEmpty()) return;
    m_selectedId = id;
    // Always open in original language first in the app so the user can choose
    m_showTranslated = false;
    emit selectionChanged();
}

void NewsModel::openArticleInApp(const QString &id) {
    saveCache();
    QProcess::startDetached(QStringLiteral("zethropol-tekno-haber"),
                            {QStringLiteral("--article"), id});
}

void NewsModel::openSelectedInBrowser() {
    const auto *item = findSelected();
    if (item && !item->url.isEmpty()) {
        QDesktopServices::openUrl(QUrl(item->url));
    }
}

void NewsModel::copySelectedUrl() {
    const auto *item = findSelected();
    if (!item || item->url.isEmpty()) return;
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(item->url);
        setStatusMessage(QStringLiteral("Kaynak bağlantısı panoya kopyalandı"));
    }
}

void NewsModel::refresh() {
    if (m_loading) return;
    const auto feeds = defaultFeeds();
    m_pendingFeeds = feeds.size();
    m_incomingBatch.clear();
    setLoading(true);
    setStatusMessage(QStringLiteral("Teknoloji kaynakları taranıyor..."));

    for (const auto &entry : feeds) {
        const QString sourceName = entry.first;
        const QString urlStr = entry.second.first;
        const QString lang = entry.second.second;

        QNetworkRequest req{QUrl(urlStr)};
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Zethropol-TeknoHaber/1.0"));
        req.setTransferTimeout(10000);

        QNetworkReply *reply = m_nam.get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, sourceName, lang]() {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError) {
                const auto parsed = RssParser::parseFeed(reply->readAll(), sourceName, lang);
                m_incomingBatch.append(parsed);
            }
            --m_pendingFeeds;
            if (m_pendingFeeds <= 0) {
                setLoading(false);
                if (!m_incomingBatch.isEmpty()) {
                    // Deduplicate by id
                    QSet<QString> seen;
                    QList<NewsItem> merged;
                    for (const NewsItem &it : m_incomingBatch) {
                        if (!seen.contains(it.id)) {
                            seen.insert(it.id);
                            merged.append(it);
                        }
                    }
                    std::sort(merged.begin(), merged.end(), [](const NewsItem &a, const NewsItem &b) {
                        if (a.publishedAt.date() != b.publishedAt.date()) {
                            return a.publishedAt > b.publishedAt;
                        }
                        if (a.score != b.score) {
                            return a.score > b.score;
                        }
                        return a.publishedAt > b.publishedAt;
                    });
                    if (merged.size() > 60) {
                        merged = merged.mid(0, 60);
                    }
                    m_allItems = merged;
                    saveCache();
                    rebuildVisible();
                    if (m_selectedId.isEmpty() && !m_allItems.isEmpty()) {
                        selectArticleById(m_allItems.first().id);
                    } else {
                        emit selectionChanged();
                    }
                    if (m_widgetMode) {
                        translateWidgetPreviewItems();
                    }
                    setStatusMessage(QStringLiteral("%1 önemli teknoloji haberi güncellendi").arg(m_allItems.size()));
                } else {
                    setStatusMessage(QStringLiteral("Çevrimdışı veya kaynaklara ulaşılamadı (önbellek gösteriliyor)"));
                }
            }
        });
    }
}

void NewsModel::rebuildVisible() {
    beginResetModel();
    m_visibleIndices.clear();
    const QString q = m_searchQuery.trimmed();
    for (int i = 0; i < m_allItems.size(); ++i) {
        const NewsItem &it = m_allItems[i];
        if (m_activeCategory != QStringLiteral("Tümü") && it.category != m_activeCategory) {
            continue;
        }
        if (!q.isEmpty()) {
            const bool matched = it.title.contains(q, Qt::CaseInsensitive)
                || it.summary.contains(q, Qt::CaseInsensitive)
                || it.sourceName.contains(q, Qt::CaseInsensitive)
                || it.category.contains(q, Qt::CaseInsensitive)
                || it.translatedTitle.contains(q, Qt::CaseInsensitive);
            if (!matched) continue;
        }
        m_visibleIndices.append(i);
    }
    endResetModel();
}

void NewsModel::translateWidgetPreviewItems() {
    // Translate top 12 items for widget display into system language
    const int limit = std::min<int>(12, m_allItems.size());
    for (int i = 0; i < limit; ++i) {
        NewsItem &item = m_allItems[i];
        if (item.sourceLang.toLower() == m_systemLang) continue;
        const QString itemId = item.id;
        if (item.translatedTitle.isEmpty()) {
            m_translator.translate(item.title, m_systemLang, [this, itemId](const QString &trText, bool ok) {
                if (!ok) return;
                for (int idx = 0; idx < m_allItems.size(); ++idx) {
                    if (m_allItems[idx].id == itemId) {
                        m_allItems[idx].translatedTitle = trText;
                        const int visRow = m_visibleIndices.indexOf(idx);
                        if (visRow >= 0) {
                            emit dataChanged(index(visRow), index(visRow), {DisplayTitleRole});
                        }
                        break;
                    }
                }
            });
        }
        if (item.translatedSummary.isEmpty()) {
            m_translator.translate(item.summary, m_systemLang, [this, itemId](const QString &trText, bool ok) {
                if (!ok) return;
                for (int idx = 0; idx < m_allItems.size(); ++idx) {
                    if (m_allItems[idx].id == itemId) {
                        m_allItems[idx].translatedSummary = trText;
                        const int visRow = m_visibleIndices.indexOf(idx);
                        if (visRow >= 0) {
                            emit dataChanged(index(visRow), index(visRow), {DisplaySummaryRole});
                        }
                        break;
                    }
                }
            });
        }
    }
}

void NewsModel::translateSelectedIfNeeded() {
    NewsItem *item = findSelectedMutable();
    if (!item || item->sourceLang.toLower() == m_systemLang) return;
    if (!item->translatedTitle.isEmpty() && !item->translatedFullText.isEmpty()) {
        emit selectionChanged();
        return;
    }

    const QString itemId = item->id;
    setTranslating(true);
    m_translator.translate(item->title, m_systemLang, [this, itemId](const QString &trTitle, bool ok) {
        if (ok) {
            for (NewsItem &it : m_allItems) {
                if (it.id == itemId) {
                    it.translatedTitle = trTitle;
                    break;
                }
            }
            emit selectionChanged();
        }
    });
    m_translator.translate(item->fullText, m_systemLang, [this, itemId](const QString &trBody, bool ok) {
        setTranslating(false);
        if (ok) {
            for (NewsItem &it : m_allItems) {
                if (it.id == itemId) {
                    it.translatedFullText = trBody;
                    break;
                }
            }
            emit selectionChanged();
        }
    });
}

QString NewsModel::cacheFilePath() const {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/feed-cache.json");
}

void NewsModel::loadCache() {
    QFile f(cacheFilePath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isArray()) return;

    m_allItems.clear();
    for (const QJsonValue &val : doc.array()) {
        const QJsonObject o = val.toObject();
        NewsItem it;
        it.id = o.value(QStringLiteral("id")).toString();
        it.title = o.value(QStringLiteral("title")).toString();
        it.summary = o.value(QStringLiteral("summary")).toString();
        it.fullText = o.value(QStringLiteral("fullText")).toString();
        it.translatedTitle = o.value(QStringLiteral("translatedTitle")).toString();
        it.translatedSummary = o.value(QStringLiteral("translatedSummary")).toString();
        it.url = o.value(QStringLiteral("url")).toString();
        it.sourceName = o.value(QStringLiteral("sourceName")).toString();
        it.sourceLang = o.value(QStringLiteral("sourceLang")).toString();
        it.category = o.value(QStringLiteral("category")).toString();
        it.publishedAt = QDateTime::fromString(o.value(QStringLiteral("publishedAt")).toString(), Qt::ISODate);
        it.score = o.value(QStringLiteral("score")).toInt();
        if (!it.id.isEmpty()) m_allItems.append(it);
    }
    rebuildVisible();
    if (!m_allItems.isEmpty() && m_selectedId.isEmpty()) {
        m_selectedId = m_allItems.first().id;
    }
}

void NewsModel::saveCache() const {
    QJsonArray arr;
    for (const NewsItem &it : m_allItems) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), it.id);
        o.insert(QStringLiteral("title"), it.title);
        o.insert(QStringLiteral("summary"), it.summary);
        o.insert(QStringLiteral("fullText"), it.fullText);
        o.insert(QStringLiteral("translatedTitle"), it.translatedTitle);
        o.insert(QStringLiteral("translatedSummary"), it.translatedSummary);
        o.insert(QStringLiteral("url"), it.url);
        o.insert(QStringLiteral("sourceName"), it.sourceName);
        o.insert(QStringLiteral("sourceLang"), it.sourceLang);
        o.insert(QStringLiteral("category"), it.category);
        o.insert(QStringLiteral("publishedAt"), it.publishedAt.toString(Qt::ISODate));
        o.insert(QStringLiteral("score"), it.score);
        arr.append(o);
    }
    QFile f(cacheFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    }
}

void NewsModel::setLoading(bool l) {
    if (m_loading == l) return;
    m_loading = l;
    emit loadingChanged();
}

void NewsModel::setTranslating(bool t) {
    if (m_translating == t) return;
    m_translating = t;
    emit translatingChanged();
}

void NewsModel::setStatusMessage(const QString &msg) {
    if (m_statusMessage == msg) return;
    m_statusMessage = msg;
    emit statusMessageChanged();
}

} // namespace zethropol::teknohaber

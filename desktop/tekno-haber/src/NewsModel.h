#pragma once

#include "NewsItem.h"
#include "NewsTranslator.h"

#include <QAbstractListModel>
#include <QList>
#include <QNetworkAccessManager>
#include <QString>
#include <QTimer>

namespace zethropol::teknohaber {

class NewsModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString systemLanguage READ systemLanguage CONSTANT)
    Q_PROPERTY(QString systemLanguageLabel READ systemLanguageLabel CONSTANT)
    Q_PROPERTY(bool widgetMode READ widgetMode WRITE setWidgetMode NOTIFY widgetModeChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool translating READ translating NOTIFY translatingChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString activeCategory READ activeCategory WRITE setActiveCategory NOTIFY activeCategoryChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(int themeIndex READ themeIndex WRITE setThemeIndex NOTIFY themeIndexChanged)
    Q_PROPERTY(QString selectedId READ selectedId NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTitle READ selectedTitle NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedBody READ selectedBody NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedSource READ selectedSource NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedSourceLang READ selectedSourceLang NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedUrl READ selectedUrl NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedCategory READ selectedCategory NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedDate READ selectedDate NOTIFY selectionChanged)
    Q_PROPERTY(bool showTranslated READ showTranslated WRITE setShowTranslated NOTIFY selectionChanged)
    Q_PROPERTY(bool canTranslateSelected READ canTranslateSelected NOTIFY selectionChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        TitleRole,
        SummaryRole,
        DisplayTitleRole,
        DisplaySummaryRole,
        UrlRole,
        SourceNameRole,
        SourceLangRole,
        CategoryRole,
        PublishedTextRole
    };

    explicit NewsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString systemLanguage() const { return m_systemLang; }
    QString systemLanguageLabel() const;

    bool widgetMode() const { return m_widgetMode; }
    void setWidgetMode(bool wm);

    bool loading() const { return m_loading; }
    bool translating() const { return m_translating; }
    QString statusMessage() const { return m_statusMessage; }

    QString activeCategory() const { return m_activeCategory; }
    void setActiveCategory(const QString &cat);

    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);

    int themeIndex() const { return m_themeIndex; }
    void setThemeIndex(int idx);

    QString selectedId() const;
    QString selectedTitle() const;
    QString selectedBody() const;
    QString selectedSource() const;
    QString selectedSourceLang() const;
    QString selectedUrl() const;
    QString selectedCategory() const;
    QString selectedDate() const;
    bool showTranslated() const { return m_showTranslated; }
    void setShowTranslated(bool show);
    bool canTranslateSelected() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void selectArticleById(const QString &id);
    Q_INVOKABLE void openArticleInApp(const QString &id);
    Q_INVOKABLE void openSelectedInBrowser();
    Q_INVOKABLE void copySelectedUrl();

signals:
    void widgetModeChanged();
    void loadingChanged();
    void translatingChanged();
    void statusMessageChanged();
    void activeCategoryChanged();
    void searchQueryChanged();
    void themeIndexChanged();
    void selectionChanged();

private:
    struct FeedSource {
        QString name;
        QString url;
        QString lang;
    };

    void loadCache();
    void saveCache() const;
    QString cacheFilePath() const;
    void rebuildVisible();
    void translateWidgetPreviewItems();
    void translateSelectedIfNeeded();
    const NewsItem *findSelected() const;
    NewsItem *findSelectedMutable();
    void setLoading(bool l);
    void setTranslating(bool t);
    void setStatusMessage(const QString &msg);

    QNetworkAccessManager m_nam;
    NewsTranslator m_translator;
    QTimer m_refreshTimer;

    QString m_systemLang;
    bool m_widgetMode = false;
    bool m_loading = false;
    bool m_translating = false;
    QString m_statusMessage;
    QString m_activeCategory = QStringLiteral("Tümü");
    QString m_searchQuery;
    int m_themeIndex = 0;

    QList<NewsItem> m_allItems;
    QList<int> m_visibleIndices;
    QString m_selectedId;
    bool m_showTranslated = false;

    int m_pendingFeeds = 0;
    QList<NewsItem> m_incomingBatch;
};

} // namespace zethropol::teknohaber

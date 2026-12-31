#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class ReadSpaceEngine : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QVariantList readingBooks READ readingBooks NOTIFY dataChanged)
    Q_PROPERTY(QVariantList libraryBooks READ libraryBooks NOTIFY libraryFilterChanged)
    Q_PROPERTY(QVariantList seriesGroups READ seriesGroups NOTIFY dataChanged)
    Q_PROPERTY(QVariantList loanedBooks READ loanedBooks NOTIFY dataChanged)
    Q_PROPERTY(QVariantList quotes READ quotes NOTIFY quotesFilterChanged)
    Q_PROPERTY(QVariantList recommendations READ recommendations NOTIFY dataChanged)
    Q_PROPERTY(QStringList availableThemes READ availableThemes CONSTANT)
    Q_PROPERTY(QVariantMap readingDna READ readingDna NOTIFY dataChanged)
    Q_PROPERTY(QVariantMap stats READ stats NOTIFY dataChanged)
    Q_PROPERTY(QVariantList onlineResults READ onlineResults NOTIFY onlineSearchChanged)
    Q_PROPERTY(bool onlineSearchBusy READ onlineSearchBusy NOTIFY onlineSearchChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)

    Q_PROPERTY(int yearlyGoal READ yearlyGoal WRITE setYearlyGoal NOTIFY dataChanged)
    Q_PROPERTY(int dailyPageGoal READ dailyPageGoal WRITE setDailyPageGoal NOTIFY dataChanged)
    Q_PROPERTY(QString libraryStatusFilter READ libraryStatusFilter WRITE setLibraryStatusFilter NOTIFY libraryFilterChanged)
    Q_PROPERTY(QString librarySearchQuery READ librarySearchQuery WRITE setLibrarySearchQuery NOTIFY libraryFilterChanged)
    Q_PROPERTY(QString quoteSearchQuery READ quoteSearchQuery WRITE setQuoteSearchQuery NOTIFY quotesFilterChanged)

    // Reading session stopwatch
    Q_PROPERTY(bool sessionRunning READ sessionRunning NOTIFY sessionChanged)
    Q_PROPERTY(QString sessionBookId READ sessionBookId NOTIFY sessionChanged)
    Q_PROPERTY(int sessionElapsedSeconds READ sessionElapsedSeconds NOTIFY sessionChanged)
    Q_PROPERTY(QString sessionElapsedText READ sessionElapsedText NOTIFY sessionChanged)

public:
    explicit ReadSpaceEngine(const QString &dataDirOverride = QString(), QObject *parent = nullptr);

    QVariantList readingBooks() const;
    QVariantList libraryBooks() const;
    QVariantList seriesGroups() const;
    QVariantList loanedBooks() const;
    QVariantList quotes() const;
    QVariantList recommendations() const;
    QStringList availableThemes() const;
    QVariantMap readingDna() const;
    QVariantMap stats() const;
    QVariantList onlineResults() const { return m_onlineResults; }
    bool onlineSearchBusy() const { return m_onlineSearchBusy; }
    QString statusMessage() const { return m_statusMessage; }

    int yearlyGoal() const { return m_yearlyGoal; }
    void setYearlyGoal(int books);
    int dailyPageGoal() const { return m_dailyPageGoal; }
    void setDailyPageGoal(int pages);

    QString libraryStatusFilter() const { return m_libraryStatusFilter; }
    void setLibraryStatusFilter(const QString &status);
    QString librarySearchQuery() const { return m_librarySearchQuery; }
    void setLibrarySearchQuery(const QString &q);
    QString quoteSearchQuery() const { return m_quoteSearchQuery; }
    void setQuoteSearchQuery(const QString &q);

    bool sessionRunning() const { return m_sessionRunning; }
    QString sessionBookId() const { return m_sessionBookId; }
    int sessionElapsedSeconds() const { return m_sessionElapsedSeconds; }
    QString sessionElapsedText() const;

    // Book management
    Q_INVOKABLE QString addBook(const QString &title,
                                const QString &author,
                                const QString &genre,
                                int totalPages,
                                const QString &status = QStringLiteral("want"),
                                const QString &seriesName = QString(),
                                int seriesOrder = 0,
                                int publishYear = 0,
                                const QString &tags = QString(),
                                const QString &shelfName = QString());
    Q_INVOKABLE bool updateBook(const QString &bookId,
                                const QString &title,
                                const QString &author,
                                const QString &genre,
                                int totalPages,
                                int currentPage,
                                const QString &status,
                                const QString &seriesName = QString(),
                                int seriesOrder = 0,
                                int publishYear = 0,
                                const QString &tags = QString(),
                                const QString &shelfName = QString());
    Q_INVOKABLE bool updateProgress(const QString &bookId, int currentPage);
    Q_INVOKABLE bool advancePages(const QString &bookId, int deltaPages);
    Q_INVOKABLE bool setBookStatus(const QString &bookId, const QString &status);
    Q_INVOKABLE bool toggleFavorite(const QString &bookId);
    Q_INVOKABLE bool reviewBook(const QString &bookId,
                                int rating,
                                int pacingScore,
                                int depthScore,
                                int styleScore,
                                const QString &reviewText);
    Q_INVOKABLE bool deleteBook(const QString &bookId);

    // Loan tracking
    Q_INVOKABLE bool lendBook(const QString &bookId, const QString &borrowerName, const QString &note = QString());
    Q_INVOKABLE bool returnBook(const QString &bookId);

    // Reading session stopwatch
    Q_INVOKABLE bool startSession(const QString &bookId);
    Q_INVOKABLE void toggleSessionPause();
    Q_INVOKABLE bool finishSession(int pagesRead);
    Q_INVOKABLE void cancelSession();

    // Quotes
    Q_INVOKABLE QString addQuote(const QString &bookId, int pageNumber, const QString &text, const QString &tags = QString());
    Q_INVOKABLE bool deleteQuote(const QString &quoteId);
    Q_INVOKABLE void copyTextToClipboard(const QString &text);

    // Discovery & Online Search (Open Library)
    Q_INVOKABLE QString addCatalogRecommendation(const QString &catalogId, const QString &status = QStringLiteral("want"));
    Q_INVOKABLE void searchOnlineBooks(const QString &query);
    Q_INVOKABLE QString addOnlineResultToLibrary(int index, const QString &status = QStringLiteral("want"));
    Q_INVOKABLE bool setBookCoverFromFile(const QString &bookId, const QString &filePathOrUrl);
    Q_INVOKABLE void fetchBookCoverOnline(const QString &bookId);
    Q_INVOKABLE bool exportQuotesMarkdown(const QString &filePathOrUrl) const;
    Q_INVOKABLE bool exportQuoteCardPng(const QString &quoteId, const QString &filePathOrUrl) const;

    // Backup
    Q_INVOKABLE bool exportLibraryJson(const QString &filePathOrUrl) const;
    Q_INVOKABLE int importLibraryJson(const QString &filePathOrUrl);

    // Pure helper for unit testing Open Library parser
    static QVariantList parseOpenLibraryResponse(const QByteArray &jsonBytes);

signals:
    void dataChanged();
    void libraryFilterChanged();
    void quotesFilterChanged();
    void onlineSearchChanged();
    void statusChanged();
    void sessionChanged();

private:
    struct Book {
        QString id;
        QString title;
        QString author;
        QString genre;
        int totalPages = 250;
        int currentPage = 0;
        QString status = QStringLiteral("want"); // reading, want, finished, abandoned
        bool favorite = false;
        QString seriesName;
        int seriesOrder = 0;
        int publishYear = 0;
        QString tags;
        QString shelfName;
        int rating = 0;
        int pacingScore = 0;
        int depthScore = 0;
        int styleScore = 0;
        QString reviewText;
        qint64 addedAtMs = 0;
        qint64 finishedAtMs = 0;
        // Loan fields
        bool loaned = false;
        QString loanedTo;
        qint64 loanedAtMs = 0;
        QString loanNote;
        // Cached local cover image path
        QString coverPath;
    };

    struct Quote {
        QString id;
        QString bookId;
        QString bookTitle;
        QString bookAuthor;
        int pageNumber = 0;
        QString text;
        QString tags;
        qint64 createdAtMs = 0;
    };

    struct ReadingLog {
        QString dateIso; // yyyy-MM-dd
        int pagesRead = 0;
        int minutesSpent = 0;
    };

    struct CatalogBook {
        QString id;
        QString title;
        QString author;
        QString genre;
        int totalPages = 300;
        int publishYear = 0;
        QString seriesName;
        int seriesOrder = 0;
        QStringList themes;
        QString pitch;
        QString blurb;
    };

    void seedDiscoveryCatalog();
    void loadState();
    void saveState() const;
    void recordReadingActivity(int pagesDelta, int minutesDelta);
    int computeCurrentStreak() const;
    void downloadCoverById(const QString &bookId, int coverId);
    void downloadCoverFromUrl(const QString &bookId, const QUrl &coverUrl);
    void fetchBookCoverGoogleBooks(const QString &bookId, const QString &query);
    void fetchBookCoverWebFallback(const QString &bookId, const QString &query);
    QString coversDirPath() const;
    void setStatus(const QString &msg);
    QVariantMap bookToVariant(const Book &b) const;

    QString m_dataFilePath;
    QList<Book> m_books;
    QList<Quote> m_quotes;
    QList<ReadingLog> m_logs;
    QList<CatalogBook> m_catalog;

    int m_yearlyGoal = 24;
    int m_dailyPageGoal = 30;
    QString m_libraryStatusFilter = QStringLiteral("Tümü");
    QString m_librarySearchQuery;
    QString m_quoteSearchQuery;
    QString m_statusMessage;

    bool m_sessionRunning = false;
    QString m_sessionBookId;
    int m_sessionElapsedSeconds = 0;
    QTimer m_sessionTimer;

    QNetworkAccessManager m_nam;
    QVariantList m_onlineResults;
    bool m_onlineSearchBusy = false;
};

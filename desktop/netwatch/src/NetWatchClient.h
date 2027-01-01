#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

class NetWatchClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool serviceAvailable READ serviceAvailable NOTIFY snapshotChanged)
    Q_PROPERTY(QString activeProfile READ activeProfile NOTIFY snapshotChanged)
    Q_PROPERTY(QString recommendedProfile READ recommendedProfile NOTIFY snapshotChanged)
    Q_PROPERTY(QString networkTrust READ networkTrust NOTIFY snapshotChanged)
    Q_PROPERTY(QString activeConnectionName READ activeConnectionName NOTIFY snapshotChanged)
    Q_PROPERTY(QString connectionType READ connectionType NOTIFY snapshotChanged)
    Q_PROPERTY(bool autoStrictRecommended READ autoStrictRecommended NOTIFY snapshotChanged)
    Q_PROPERTY(QString policySummary READ policySummary NOTIFY snapshotChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusMessageChanged)
    Q_PROPERTY(QString totalRxFormatted READ totalRxFormatted NOTIFY snapshotChanged)
    Q_PROPERTY(QString totalTxFormatted READ totalTxFormatted NOTIFY snapshotChanged)
    Q_PROPERTY(int totalConnectionCount READ totalConnectionCount NOTIFY snapshotChanged)
    Q_PROPERTY(int unknownConnectionCount READ unknownConnectionCount NOTIFY snapshotChanged)
    Q_PROPERTY(QVariantList connections READ connections NOTIFY filterChanged)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY filterChanged)
    Q_PROPERTY(bool onlyUnknown READ onlyUnknown WRITE setOnlyUnknown NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(bool autoRefresh READ autoRefresh WRITE setAutoRefresh NOTIFY autoRefreshChanged)

public:
    explicit NetWatchClient(QObject *parent = nullptr);

    bool serviceAvailable() const { return m_serviceAvailable; }
    QString activeProfile() const { return m_activeProfile; }
    QString recommendedProfile() const { return m_recommendedProfile; }
    QString networkTrust() const { return m_networkTrust; }
    QString activeConnectionName() const { return m_activeConnectionName; }
    QString connectionType() const { return m_connectionType; }
    bool autoStrictRecommended() const { return m_autoStrictRecommended; }
    QString policySummary() const { return m_policySummary; }
    QString statusMessage() const { return m_statusMessage; }
    QString totalRxFormatted() const { return formatBytes(m_totalRxBytes); }
    QString totalTxFormatted() const { return formatBytes(m_totalTxBytes); }
    int totalConnectionCount() const { return m_totalConnectionCount; }
    int unknownConnectionCount() const { return m_unknownConnectionCount; }
    QVariantList connections() const;
    QVariantList apps() const;
    bool onlyUnknown() const { return m_onlyUnknown; }
    QString searchQuery() const { return m_searchQuery; }
    bool autoRefresh() const { return m_autoRefresh; }

    void setOnlyUnknown(bool value);
    void setSearchQuery(const QString &query);
    void setAutoRefresh(bool enabled);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setNetworkProfile(const QString &profileName);
    Q_INVOKABLE void setAppNetworkRule(const QString &processName,
                                       const QString &action,
                                       const QString &cgroupPath);
    Q_INVOKABLE bool exportConnectionsCsv(const QString &filePathOrUrl);

    bool applySnapshotJson(const QString &jsonText);
    static QString formatBytes(quint64 bytes);

signals:
    void snapshotChanged();
    void filterChanged();
    void statusMessageChanged();
    void autoRefreshChanged();

private:
    bool m_serviceAvailable = false;
    QString m_activeProfile = QStringLiteral("standard");
    QString m_recommendedProfile = QStringLiteral("standard");
    QString m_networkTrust = QStringLiteral("unknown");
    QString m_activeConnectionName;
    QString m_connectionType;
    bool m_autoStrictRecommended = false;
    QString m_policySummary = QStringLiteral("zethropol-security servisine bağlanılıyor...");
    QString m_statusMessage;
    quint64 m_totalRxBytes = 0;
    quint64 m_totalTxBytes = 0;
    int m_totalConnectionCount = 0;
    int m_unknownConnectionCount = 0;
    QVariantList m_allConnections;
    QVariantList m_allApps;
    bool m_onlyUnknown = false;
    QString m_searchQuery;
    bool m_autoRefresh = true;
    QTimer m_refreshTimer;
};

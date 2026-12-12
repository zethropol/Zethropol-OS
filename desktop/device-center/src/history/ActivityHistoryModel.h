#pragma once

#include "history/ActivityHistoryService.h"

#include <QAbstractListModel>

namespace zethropol::devicecenter {

class ActivityHistoryModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString deviceFilter READ deviceFilter WRITE setDeviceFilter NOTIFY filterChanged)
    Q_PROPERTY(QString moduleFilter READ moduleFilter WRITE setModuleFilter NOTIFY filterChanged)
    Q_PROPERTY(int outcomeFilter READ outcomeFilter WRITE setOutcomeFilter NOTIFY filterChanged)
    Q_PROPERTY(int daysRangeFilter READ daysRangeFilter WRITE setDaysRangeFilter NOTIFY filterChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        EventIdRole = Qt::UserRole + 1,
        TimestampRole,
        DateGroupRole,
        TimeLabelRole,
        DeviceIdRole,
        ModuleRole,
        ActionTypeRole,
        OutcomeRole,
        OutcomeLabelRole,
        SummaryRole,
        PrivacyClassRole,
        PrivacyLabelRole,
    };

    explicit ActivityHistoryModel(ActivityHistoryService *service, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QString deviceFilter() const { return m_deviceFilter; }
    void setDeviceFilter(const QString &deviceId);

    [[nodiscard]] QString moduleFilter() const { return m_moduleFilter; }
    void setModuleFilter(const QString &module);

    [[nodiscard]] int outcomeFilter() const noexcept { return m_outcomeFilter; }
    void setOutcomeFilter(int outcome); // -1 = all

    [[nodiscard]] int daysRangeFilter() const noexcept { return m_daysRangeFilter; }
    void setDaysRangeFilter(int days); // 0 = all

    Q_INVOKABLE void clearFilters();
    [[nodiscard]] ActivityQueryFilter currentFilter() const;
    [[nodiscard]] bool hasActiveFilters() const;

public slots:
    void rebuild();

signals:
    void filterChanged();
    void countChanged();

private:
    ActivityHistoryService *m_service = nullptr;
    QString m_deviceFilter;
    QString m_moduleFilter;
    int m_outcomeFilter = -1;
    int m_daysRangeFilter = 0;
    QList<ActivityRecord> m_rows;
};

} // namespace zethropol::devicecenter

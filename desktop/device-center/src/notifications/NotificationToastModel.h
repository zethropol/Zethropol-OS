#pragma once

#include "notifications/NotificationService.h"

#include <QAbstractListModel>
#include <QTimer>

namespace zethropol::devicecenter {

struct NotificationToastItem {
    QString eventId;
    QString deviceId;
    QString groupingKey;
    NotificationCategory category = NotificationCategory::System;
    NotificationSeverity severity = NotificationSeverity::Information;
    QString title;
    QString body;
    NotificationAction relatedAction = NotificationAction::None;
    QString actionTarget;
    int groupCount = 1;
    int totalDurationMs = 5000;
    int remainingMs = 5000;
    bool hovered = false;
    bool persistent = false;
};

class NotificationToastModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int queuedCount READ queuedCount NOTIFY countChanged)

public:
    static constexpr int kMaxVisibleToasts = 3;
    static constexpr int kInfoDurationMs = 5000;
    static constexpr int kWarningDurationMs = 15000;
    static constexpr int kTickIntervalMs = 250;

    enum Roles {
        EventIdRole = Qt::UserRole + 1,
        DeviceIdRole,
        CategoryRole,
        SeverityRole,
        TitleRole,
        BodyRole,
        RelatedActionRole,
        ActionTargetRole,
        GroupCountRole,
        RemainingMsRole,
        TotalDurationMsRole,
        HoveredRole,
        PersistentRole,
    };

    explicit NotificationToastModel(NotificationService *service, QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int queuedCount() const noexcept { return m_queue.size(); }

    Q_INVOKABLE void dismissToast(const QString &eventId);
    Q_INVOKABLE void setToastHovered(const QString &eventId, bool hovered);

    // Deterministic tick helper for unit tests and internal QTimer
    void advanceTimeMs(int elapsedMs);

signals:
    void countChanged();

private:
    void onEventPublished(const NotificationEvent &event,
                          const NotificationDecision &decision,
                          const GroupingOutcome &grouping);
    void onEventRemoved(const QString &eventId);
    void onPolicyChanged();
    void enqueueItem(const NotificationToastItem &item);
    void promoteFromQueue();
    void updateTimerState();
    [[nodiscard]] static int durationForSeverity(NotificationSeverity severity) noexcept;

    NotificationService *m_service = nullptr;
    QList<NotificationToastItem> m_visible;
    QList<NotificationToastItem> m_queue;
    QTimer m_tickTimer;
};

} // namespace zethropol::devicecenter

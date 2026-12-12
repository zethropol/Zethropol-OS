#pragma once

#include "workspace/WorkspaceLayoutEngine.h"
#include "workspace/WorkspaceLayoutStore.h"

#include <QAbstractListModel>
#include <optional>

namespace zethropol::devicecenter {

class WorkspaceLayoutModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString viewMode READ viewModeString NOTIFY viewModeChanged)
    Q_PROPERTY(int gridColumns READ gridColumns CONSTANT)

public:
    enum Roles {
        WidgetIdRole = Qt::UserRole + 1,
        ColRole,
        RowRole,
        ColSpanRole,
        RowSpanRole,
        VisibleRole,
        OrderRole,
        ZOrderRole,
        MinColSpanRole,
        MaxColSpanRole,
        MinRowSpanRole,
        MaxRowSpanRole
    };

    explicit WorkspaceLayoutModel(const QString &baseDirOverride = QString(),
                                  QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    const WorkspaceLayoutStore &store() const { return m_store; }
    const WorkspaceLayoutState &state() const { return m_state; }
    WorkspaceViewMode viewMode() const { return m_state.viewMode; }
    QString viewModeString() const { return workspaceViewModeToString(m_state.viewMode); }
    int gridColumns() const { return WorkspaceLayoutState::kGridColumns; }
    bool isLoadedFromCorruptOrUnsupportedFile() const { return m_corruptOrUnsupportedFile; }

    DeviceError reload();
    DeviceError setViewMode(WorkspaceViewMode mode);
    DeviceError moveOrResizeWidget(const QString &widgetId, int col, int row, int colSpan, int rowSpan);
    DeviceError setWidgetVisible(const QString &widgetId, bool visible);
    DeviceError moveWidgetOrder(const QString &widgetId, int delta);
    DeviceError bringWidgetToFront(const QString &widgetId);
    DeviceError resetToDefault();

    Q_INVOKABLE bool setViewModeFromQml(const QString &modeStr);
    Q_INVOKABLE bool moveOrResizeWidgetFromQml(const QString &widgetId, int col, int row, int colSpan, int rowSpan);
    Q_INVOKABLE bool setWidgetVisibleFromQml(const QString &widgetId, bool visible);
    Q_INVOKABLE bool moveWidgetOrderFromQml(const QString &widgetId, int delta);
    Q_INVOKABLE bool bringWidgetToFrontFromQml(const QString &widgetId);
    Q_INVOKABLE bool resetToDefaultFromQml();

    std::optional<WidgetLayoutItem> findWidget(const QString &widgetId) const;

signals:
    void viewModeChanged();
    void layoutChangedEvent();
    void workspaceError(const QString &message);

private:
    int indexOfWidget(const QString &widgetId) const;
    DeviceError commitState(const WorkspaceLayoutState &candidate);

    WorkspaceLayoutStore m_store;
    WorkspaceLayoutState m_state;
    bool m_corruptOrUnsupportedFile = false;
};

} // namespace zethropol::devicecenter

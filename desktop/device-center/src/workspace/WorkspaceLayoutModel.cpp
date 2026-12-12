#include "workspace/WorkspaceLayoutModel.h"

namespace zethropol::devicecenter {

WorkspaceLayoutModel::WorkspaceLayoutModel(const QString &baseDirOverride, QObject *parent)
    : QAbstractListModel(parent)
    , m_store(baseDirOverride)
    , m_state(WorkspaceLayoutState::createDefault())
{
}

int WorkspaceLayoutModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_state.widgets.size();
}

QHash<int, QByteArray> WorkspaceLayoutModel::roleNames() const
{
    return {
        {WidgetIdRole, "widgetId"},
        {ColRole, "col"},
        {RowRole, "row"},
        {ColSpanRole, "colSpan"},
        {RowSpanRole, "rowSpan"},
        {VisibleRole, "widgetVisible"},
        {OrderRole, "order"},
        {ZOrderRole, "zOrder"},
        {MinColSpanRole, "minColSpan"},
        {MaxColSpanRole, "maxColSpan"},
        {MinRowSpanRole, "minRowSpan"},
        {MaxRowSpanRole, "maxRowSpan"}
    };
}

QVariant WorkspaceLayoutModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_state.widgets.size()) {
        return {};
    }
    const WidgetLayoutItem &w = m_state.widgets.at(index.row());
    switch (role) {
    case WidgetIdRole: return w.id;
    case ColRole: return w.col;
    case RowRole: return w.row;
    case ColSpanRole: return w.colSpan;
    case RowSpanRole: return w.rowSpan;
    case VisibleRole: return w.visible;
    case OrderRole: return w.order;
    case ZOrderRole: return w.zOrder;
    case MinColSpanRole: return w.constraints.minColSpan;
    case MaxColSpanRole: return w.constraints.maxColSpan;
    case MinRowSpanRole: return w.constraints.minRowSpan;
    case MaxRowSpanRole: return w.constraints.maxRowSpan;
    default: return {};
    }
}

int WorkspaceLayoutModel::indexOfWidget(const QString &widgetId) const
{
    const QString target = widgetId.trimmed();
    for (int i = 0; i < m_state.widgets.size(); ++i) {
        if (m_state.widgets.at(i).id == target) {
            return i;
        }
    }
    return -1;
}

std::optional<WidgetLayoutItem> WorkspaceLayoutModel::findWidget(const QString &widgetId) const
{
    const int idx = indexOfWidget(widgetId);
    if (idx < 0) {
        return std::nullopt;
    }
    return m_state.widgets.at(idx);
}

DeviceError WorkspaceLayoutModel::reload()
{
    DeviceError loadErr;
    bool exists = false;
    const WorkspaceLayoutState loaded = m_store.load(&loadErr, &exists);
    if (!loadErr.isOk()) {
        // Fallback to default in memory WITHOUT overwriting the corrupt/unsupported file on disk!
        m_corruptOrUnsupportedFile = true;
        beginResetModel();
        m_state = WorkspaceLayoutState::createDefault();
        endResetModel();
        emit viewModeChanged();
        emit layoutChangedEvent();
        return loadErr;
    }

    m_corruptOrUnsupportedFile = false;
    const WorkspaceLayoutState merged = exists
        ? WorkspaceLayoutEngine::mergeWithDefaults(loaded, WorkspaceLayoutState::createDefault())
        : WorkspaceLayoutState::createDefault();

    beginResetModel();
    m_state = merged;
    endResetModel();
    emit viewModeChanged();
    emit layoutChangedEvent();
    return DeviceError::ok();
}

DeviceError WorkspaceLayoutModel::commitState(const WorkspaceLayoutState &candidate)
{
    const DeviceError saveErr = m_store.save(candidate);
    if (!saveErr.isOk()) {
        return saveErr;
    }
    const bool modeChanged = (m_state.viewMode != candidate.viewMode);
    beginResetModel();
    m_state = candidate;
    m_corruptOrUnsupportedFile = false;
    endResetModel();
    if (modeChanged) {
        emit viewModeChanged();
    }
    emit layoutChangedEvent();
    return DeviceError::ok();
}

DeviceError WorkspaceLayoutModel::setViewMode(WorkspaceViewMode mode)
{
    WorkspaceLayoutState candidate = m_state;
    candidate.viewMode = mode;
    return commitState(candidate);
}

DeviceError WorkspaceLayoutModel::moveOrResizeWidget(const QString &widgetId,
                                                     int col,
                                                     int row,
                                                     int colSpan,
                                                     int rowSpan)
{
    const int idx = indexOfWidget(widgetId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Widget bulunamadı: %1").arg(widgetId));
    }

    WorkspaceLayoutState candidate = m_state;
    candidate.widgets[idx].col = col;
    candidate.widgets[idx].row = row;
    candidate.widgets[idx].colSpan = colSpan;
    candidate.widgets[idx].rowSpan = rowSpan;

    const DeviceError resErr = WorkspaceLayoutEngine::resolveCollisions(
        candidate.widgets, candidate.widgets[idx].id);
    if (!resErr.isOk()) {
        return resErr;
    }
    return commitState(candidate);
}

DeviceError WorkspaceLayoutModel::setWidgetVisible(const QString &widgetId, bool visible)
{
    const int idx = indexOfWidget(widgetId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Widget bulunamadı: %1").arg(widgetId));
    }

    WorkspaceLayoutState candidate = m_state;
    candidate.widgets[idx].visible = visible;
    if (visible) {
        const DeviceError resErr = WorkspaceLayoutEngine::resolveCollisions(
            candidate.widgets, candidate.widgets[idx].id);
        if (!resErr.isOk()) {
            return resErr;
        }
    }
    return commitState(candidate);
}

DeviceError WorkspaceLayoutModel::moveWidgetOrder(const QString &widgetId, int delta)
{
    const int idx = indexOfWidget(widgetId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Widget bulunamadı: %1").arg(widgetId));
    }
    const int targetIdx = qBound(0, idx + delta, m_state.widgets.size() - 1);
    if (targetIdx == idx) {
        return DeviceError::ok();
    }
    WorkspaceLayoutState candidate = m_state;
    candidate.widgets.move(idx, targetIdx);
    for (int i = 0; i < candidate.widgets.size(); ++i) {
        candidate.widgets[i].order = i;
    }
    return commitState(candidate);
}

DeviceError WorkspaceLayoutModel::bringWidgetToFront(const QString &widgetId)
{
    const int idx = indexOfWidget(widgetId);
    if (idx < 0) {
        return DeviceError::make(DeviceErrorCode::NotFound, QStringLiteral("Widget bulunamadı: %1").arg(widgetId));
    }
    int maxZ = 0;
    for (const WidgetLayoutItem &w : m_state.widgets) {
        maxZ = qMax(maxZ, w.zOrder);
    }
    WorkspaceLayoutState candidate = m_state;
    candidate.widgets[idx].zOrder = maxZ + 1;
    return commitState(candidate);
}

DeviceError WorkspaceLayoutModel::resetToDefault()
{
    return commitState(WorkspaceLayoutState::createDefault());
}

bool WorkspaceLayoutModel::setViewModeFromQml(const QString &modeStr)
{
    bool ok = false;
    const WorkspaceViewMode mode = workspaceViewModeFromString(modeStr, &ok);
    if (!ok) {
        emit workspaceError(QStringLiteral("Geçersiz görünüm modu: %1").arg(modeStr));
        return false;
    }
    const DeviceError err = setViewMode(mode);
    if (!err.isOk()) {
        emit workspaceError(err.message);
        return false;
    }
    return true;
}

bool WorkspaceLayoutModel::moveOrResizeWidgetFromQml(const QString &widgetId, int col, int row, int colSpan, int rowSpan)
{
    const DeviceError err = moveOrResizeWidget(widgetId, col, row, colSpan, rowSpan);
    if (!err.isOk()) {
        emit workspaceError(err.message);
        return false;
    }
    return true;
}

bool WorkspaceLayoutModel::setWidgetVisibleFromQml(const QString &widgetId, bool visible)
{
    const DeviceError err = setWidgetVisible(widgetId, visible);
    if (!err.isOk()) {
        emit workspaceError(err.message);
        return false;
    }
    return true;
}

bool WorkspaceLayoutModel::moveWidgetOrderFromQml(const QString &widgetId, int delta)
{
    const DeviceError err = moveWidgetOrder(widgetId, delta);
    if (!err.isOk()) {
        emit workspaceError(err.message);
        return false;
    }
    return true;
}

bool WorkspaceLayoutModel::bringWidgetToFrontFromQml(const QString &widgetId)
{
    const DeviceError err = bringWidgetToFront(widgetId);
    if (!err.isOk()) {
        emit workspaceError(err.message);
        return false;
    }
    return true;
}

bool WorkspaceLayoutModel::resetToDefaultFromQml()
{
    const DeviceError err = resetToDefault();
    if (!err.isOk()) {
        emit workspaceError(err.message);
        return false;
    }
    return true;
}

} // namespace zethropol::devicecenter

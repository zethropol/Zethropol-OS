#pragma once

#include "workspace/WorkspaceLayoutTypes.h"

namespace zethropol::devicecenter {

class WorkspaceLayoutEngine {
public:
    static bool rectsOverlap(const WidgetLayoutItem &a, const WidgetLayoutItem &b) noexcept;

    static DeviceError validateItem(const WidgetLayoutItem &item,
                                    int gridColumns = WorkspaceLayoutState::kGridColumns);

    /// Deterministic collision resolution:
    /// - priorityWidgetId stays at its requested position/size.
    /// - Hidden widgets (!visible) are excluded from collision checks.
    /// - Colliding visible widgets are pushed downward deterministically without altering their size.
    /// - Bounded iteration prevents infinite loops; on error, widgets is left unmodified.
    static DeviceError resolveCollisions(QList<WidgetLayoutItem> &widgets,
                                         const QString &priorityWidgetId,
                                         int gridColumns = WorkspaceLayoutState::kGridColumns);

    /// Merge loaded user layout with default widgets:
    /// preserves existing user positions/sizes/visibility, adds newly introduced default widgets
    /// without overlapping, and preserves unknown widget records.
    static WorkspaceLayoutState mergeWithDefaults(const WorkspaceLayoutState &loaded,
                                                  const WorkspaceLayoutState &defaults);
};

} // namespace zethropol::devicecenter

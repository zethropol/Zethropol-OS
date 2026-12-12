#include "workspace/WorkspaceLayoutEngine.h"

#include <QSet>
#include <algorithm>

namespace zethropol::devicecenter {

bool WorkspaceLayoutEngine::rectsOverlap(const WidgetLayoutItem &a, const WidgetLayoutItem &b) noexcept
{
    if (!a.visible || !b.visible) {
        return false;
    }
    const bool xOverlap = (a.col < b.col + b.colSpan) && (b.col < a.col + a.colSpan);
    const bool yOverlap = (a.row < b.row + b.rowSpan) && (b.row < a.row + a.rowSpan);
    return xOverlap && yOverlap;
}

DeviceError WorkspaceLayoutEngine::validateItem(const WidgetLayoutItem &item, int gridColumns)
{
    if (item.id.trimmed().isEmpty()) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Widget kimliği boş olamaz."));
    }
    if (item.col < 0 || item.row < 0) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Widget koordinatları negatif olamaz."));
    }
    if (item.col >= gridColumns) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Widget sütun başlangıcı 12 sütun sınırını aşıyor."));
    }
    if (item.colSpan < item.constraints.minColSpan || item.colSpan > item.constraints.maxColSpan) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Widget genişliği (colSpan) izin verilen aralık dışında."));
    }
    if (item.rowSpan < item.constraints.minRowSpan || item.rowSpan > item.constraints.maxRowSpan) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("Widget yüksekliği (rowSpan) izin verilen aralık dışında."));
    }
    if (item.col + item.colSpan > gridColumns) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument, QStringLiteral("col + colSpan 12 sütun sınırını aşamaz."));
    }
    return DeviceError::ok();
}

DeviceError WorkspaceLayoutEngine::resolveCollisions(QList<WidgetLayoutItem> &widgets,
                                                     const QString &priorityWidgetId,
                                                     int gridColumns)
{
    QSet<QString> seenIds;
    for (const WidgetLayoutItem &w : widgets) {
        if (seenIds.contains(w.id)) {
            return DeviceError::make(DeviceErrorCode::DuplicateDevice, QStringLiteral("Yinelenen widget kimliği: %1").arg(w.id));
        }
        seenIds.insert(w.id);
        const DeviceError err = validateItem(w, gridColumns);
        if (!err.isOk()) {
            return err;
        }
    }

    QList<WidgetLayoutItem> working = widgets;

    // Deterministic index order: priority widget first, then by (row, col, order, id)
    QList<int> orderIdx;
    orderIdx.reserve(working.size());
    for (int i = 0; i < working.size(); ++i) {
        orderIdx.append(i);
    }
    std::sort(orderIdx.begin(), orderIdx.end(), [&](int a, int b) {
        const auto &wa = working.at(a);
        const auto &wb = working.at(b);
        const bool aPrio = (!priorityWidgetId.isEmpty() && wa.id == priorityWidgetId);
        const bool bPrio = (!priorityWidgetId.isEmpty() && wb.id == priorityWidgetId);
        if (aPrio != bPrio) return aPrio;
        if (wa.row != wb.row) return wa.row < wb.row;
        if (wa.col != wb.col) return wa.col < wb.col;
        if (wa.order != wb.order) return wa.order < wb.order;
        return wa.id < wb.id;
    });

    const int maxPasses = working.size() * working.size() + 16;
    bool changed = true;
    int pass = 0;
    while (changed && pass < maxPasses) {
        changed = false;
        ++pass;
        for (int idxPos = 0; idxPos < orderIdx.size(); ++idxPos) {
            const int i = orderIdx.at(idxPos);
            if (!working[i].visible) {
                continue;
            }
            for (int jPos = idxPos + 1; jPos < orderIdx.size(); ++jPos) {
                const int j = orderIdx.at(jPos);
                if (!working[j].visible) {
                    continue;
                }
                if (rectsOverlap(working[i], working[j])) {
                    // Push the lower-priority widget deterministically below working[i]
                    const int newRow = working[i].row + working[i].rowSpan;
                    if (newRow > working[j].row) {
                        working[j].row = newRow;
                        changed = true;
                    }
                }
            }
        }
    }

    if (changed) {
        return DeviceError::make(DeviceErrorCode::InvalidArgument,
                                 QStringLiteral("Widget çakışmaları güvenli iterasyon sınırında çözülemedi."));
    }

    widgets = working;
    return DeviceError::ok();
}

WorkspaceLayoutState WorkspaceLayoutEngine::mergeWithDefaults(const WorkspaceLayoutState &loaded,
                                                              const WorkspaceLayoutState &defaults)
{
    WorkspaceLayoutState merged = loaded;
    QSet<QString> existingIds;
    int maxBottomRow = 0;
    int maxOrder = -1;
    for (const WidgetLayoutItem &w : merged.widgets) {
        existingIds.insert(w.id);
        if (w.visible) {
            maxBottomRow = qMax(maxBottomRow, w.row + w.rowSpan);
        }
        maxOrder = qMax(maxOrder, w.order);
    }

    for (WidgetLayoutItem def : defaults.widgets) {
        if (existingIds.contains(def.id)) {
            continue;
        }
        def.order = ++maxOrder;
        // Place new widget at its default spot if free, otherwise below existing layout
        bool collides = false;
        for (const WidgetLayoutItem &ex : merged.widgets) {
            if (rectsOverlap(ex, def)) {
                collides = true;
                break;
            }
        }
        if (collides) {
            def.row = maxBottomRow;
            maxBottomRow = def.row + def.rowSpan;
        }
        merged.widgets.append(def);
    }

    resolveCollisions(merged.widgets, QString());
    return merged;
}

} // namespace zethropol::devicecenter

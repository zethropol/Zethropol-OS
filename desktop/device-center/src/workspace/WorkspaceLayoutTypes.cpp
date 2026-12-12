#include "workspace/WorkspaceLayoutTypes.h"

#include <QJsonArray>
#include <QSet>

namespace zethropol::devicecenter {

QString workspaceViewModeToString(WorkspaceViewMode mode)
{
    switch (mode) {
    case WorkspaceViewMode::Auto:
        return QStringLiteral("auto");
    case WorkspaceViewMode::Detailed:
        return QStringLiteral("detailed");
    case WorkspaceViewMode::Compact:
        return QStringLiteral("compact");
    }
    return QStringLiteral("auto");
}

WorkspaceViewMode workspaceViewModeFromString(const QString &value, bool *ok)
{
    const QString v = value.trimmed().toLower();
    if (ok) *ok = true;
    if (v == QStringLiteral("auto")) return WorkspaceViewMode::Auto;
    if (v == QStringLiteral("detailed")) return WorkspaceViewMode::Detailed;
    if (v == QStringLiteral("compact")) return WorkspaceViewMode::Compact;
    if (ok) *ok = false;
    return WorkspaceViewMode::Auto;
}

QJsonObject WidgetLayoutItem::toJson() const
{
    return QJsonObject{
        {QStringLiteral("id"), id.trimmed()},
        {QStringLiteral("col"), col},
        {QStringLiteral("row"), row},
        {QStringLiteral("colSpan"), colSpan},
        {QStringLiteral("rowSpan"), rowSpan},
        {QStringLiteral("visible"), visible},
        {QStringLiteral("order"), order},
        {QStringLiteral("zOrder"), zOrder}
    };
}

WidgetLayoutItem WidgetLayoutItem::fromJson(const QJsonObject &obj, bool *ok)
{
    WidgetLayoutItem item;
    item.id = obj.value(QStringLiteral("id")).toString().trimmed();
    item.constraints = WorkspaceLayoutState::defaultConstraintsForWidget(item.id);
    item.col = obj.value(QStringLiteral("col")).toInt(0);
    item.row = obj.value(QStringLiteral("row")).toInt(0);
    item.colSpan = obj.value(QStringLiteral("colSpan")).toInt(item.constraints.minColSpan);
    item.rowSpan = obj.value(QStringLiteral("rowSpan")).toInt(item.constraints.minRowSpan);
    item.visible = obj.value(QStringLiteral("visible")).toBool(true);
    item.order = obj.value(QStringLiteral("order")).toInt(0);
    item.zOrder = obj.value(QStringLiteral("zOrder")).toInt(0);

    if (ok) {
        *ok = !item.id.isEmpty();
    }
    return item;
}

QStringList WorkspaceLayoutState::knownWidgetIds()
{
    return {
        QStringLiteral("device_stage"),
        QStringLiteral("connection_status"),
        QStringLiteral("quick_actions")
    };
}

WidgetConstraints WorkspaceLayoutState::defaultConstraintsForWidget(const QString &widgetId)
{
    if (widgetId == QStringLiteral("device_stage")) {
        return {4, 12, 3, 12};
    }
    if (widgetId == QStringLiteral("connection_status")) {
        return {3, 12, 2, 8};
    }
    if (widgetId == QStringLiteral("quick_actions")) {
        return {3, 12, 2, 6};
    }
    return {2, 12, 2, 12};
}

WorkspaceLayoutState WorkspaceLayoutState::createDefault()
{
    WorkspaceLayoutState st;
    st.schemaVersion = kCurrentSchemaVersion;
    st.viewMode = WorkspaceViewMode::Auto;
    st.gridColumns = kGridColumns;
    st.widgets = {
        {QStringLiteral("device_stage"), 0, 0, 8, 6, true, 0, 0, defaultConstraintsForWidget(QStringLiteral("device_stage"))},
        {QStringLiteral("connection_status"), 8, 0, 4, 3, true, 1, 0, defaultConstraintsForWidget(QStringLiteral("connection_status"))},
        {QStringLiteral("quick_actions"), 8, 3, 4, 3, true, 2, 0, defaultConstraintsForWidget(QStringLiteral("quick_actions"))}
    };
    return st;
}

QJsonObject WorkspaceLayoutState::toJson() const
{
    QJsonArray arr;
    for (const WidgetLayoutItem &w : widgets) {
        arr.append(w.toJson());
    }
    for (const QJsonObject &unknownObj : preservedUnknownWidgets) {
        arr.append(unknownObj);
    }
    return QJsonObject{
        {QStringLiteral("schemaVersion"), schemaVersion},
        {QStringLiteral("viewMode"), workspaceViewModeToString(viewMode)},
        {QStringLiteral("gridColumns"), kGridColumns},
        {QStringLiteral("widgets"), arr}
    };
}

WorkspaceLayoutState WorkspaceLayoutState::fromJson(const QJsonObject &obj, DeviceError *errorOut)
{
    WorkspaceLayoutState st;
    const int ver = obj.value(QStringLiteral("schemaVersion")).toInt(-1);
    if (ver < 1 || ver > kCurrentSchemaVersion) {
        if (errorOut) {
            *errorOut = DeviceError::make(
                DeviceErrorCode::UnsupportedSchemaVersion,
                QStringLiteral("Desteklenmeyen çalışma alanı şema sürümü: %1").arg(ver));
        }
        return st;
    }

    st.schemaVersion = ver;
    bool modeOk = false;
    const WorkspaceViewMode parsedMode = workspaceViewModeFromString(
        obj.value(QStringLiteral("viewMode")).toString(QStringLiteral("auto")), &modeOk);
    st.viewMode = modeOk ? parsedMode : WorkspaceViewMode::Auto;
    st.gridColumns = kGridColumns;

    const QStringList known = knownWidgetIds();
    QSet<QString> seenIds;
    const QJsonArray arr = obj.value(QStringLiteral("widgets")).toArray();
    for (const QJsonValue &v : arr) {
        if (!v.isObject()) {
            continue;
        }
        const QJsonObject wObj = v.toObject();
        bool ok = false;
        const WidgetLayoutItem item = WidgetLayoutItem::fromJson(wObj, &ok);
        if (!ok || seenIds.contains(item.id)) {
            continue;
        }
        seenIds.insert(item.id);
        if (known.contains(item.id)) {
            st.widgets.append(item);
        } else {
            // Preserve unknown widget records verbatim to avoid data loss across versions
            st.preservedUnknownWidgets.append(wObj);
        }
    }

    if (errorOut) {
        *errorOut = DeviceError::ok();
    }
    return st;
}

} // namespace zethropol::devicecenter

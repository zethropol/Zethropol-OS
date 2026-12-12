#pragma once

#include "core/DeviceTypes.h"

#include <QJsonObject>
#include <QList>
#include <QString>

namespace zethropol::devicecenter {

enum class WorkspaceViewMode {
    Auto,
    Detailed,
    Compact
};

QString workspaceViewModeToString(WorkspaceViewMode mode);
WorkspaceViewMode workspaceViewModeFromString(const QString &value, bool *ok = nullptr);

struct WidgetConstraints {
    int minColSpan = 2;
    int maxColSpan = 12;
    int minRowSpan = 2;
    int maxRowSpan = 12;
};

struct WidgetLayoutItem {
    QString id;
    int col = 0;
    int row = 0;
    int colSpan = 4;
    int rowSpan = 3;
    bool visible = true;
    int order = 0;
    int zOrder = 0;
    WidgetConstraints constraints;

    QJsonObject toJson() const;
    static WidgetLayoutItem fromJson(const QJsonObject &obj, bool *ok = nullptr);
};

struct WorkspaceLayoutState {
    static constexpr int kCurrentSchemaVersion = 1;
    static constexpr int kGridColumns = 12;

    int schemaVersion = kCurrentSchemaVersion;
    WorkspaceViewMode viewMode = WorkspaceViewMode::Auto;
    int gridColumns = kGridColumns;
    QList<WidgetLayoutItem> widgets;
    QList<QJsonObject> preservedUnknownWidgets;

    static WorkspaceLayoutState createDefault();
    static WidgetConstraints defaultConstraintsForWidget(const QString &widgetId);
    static QStringList knownWidgetIds();

    QJsonObject toJson() const;
    static WorkspaceLayoutState fromJson(const QJsonObject &obj, DeviceError *errorOut = nullptr);
};

} // namespace zethropol::devicecenter

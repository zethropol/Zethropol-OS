#include "workspace/WorkspaceLayoutEngine.h"
#include "workspace/WorkspaceLayoutModel.h"
#include "workspace/WorkspaceLayoutStore.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

using namespace zethropol::devicecenter;

class DeviceCenterWorkspaceTest : public QObject {
    Q_OBJECT

private slots:
    void defaultLayoutBoundsMinMaxAndInvalidCoordinates()
    {
        // 1. Default layout
        const WorkspaceLayoutState def = WorkspaceLayoutState::createDefault();
        QCOMPARE(def.schemaVersion, 1);
        QCOMPARE(def.gridColumns, 12);
        QCOMPARE(def.viewMode, WorkspaceViewMode::Auto);
        QCOMPARE(def.widgets.size(), 3);
        for (const WidgetLayoutItem &w : def.widgets) {
            QVERIFY(WorkspaceLayoutEngine::validateItem(w).isOk());
        }

        // 2. 12-column boundary check (col + colSpan > 12 rejected)
        WidgetLayoutItem badCol = def.widgets.first();
        badCol.col = 9;
        badCol.colSpan = 4;
        QCOMPARE(WorkspaceLayoutEngine::validateItem(badCol).code, DeviceErrorCode::InvalidArgument);

        // 3. Minimum & maximum widget sizes
        WidgetLayoutItem tooSmall = def.widgets.first(); // device_stage minColSpan=4, minRowSpan=3
        tooSmall.colSpan = 2;
        QCOMPARE(WorkspaceLayoutEngine::validateItem(tooSmall).code, DeviceErrorCode::InvalidArgument);

        WidgetLayoutItem tooTall = def.widgets.at(2); // quick_actions maxRowSpan=6
        tooTall.rowSpan = 9;
        QCOMPARE(WorkspaceLayoutEngine::validateItem(tooTall).code, DeviceErrorCode::InvalidArgument);

        // 4. Negative & empty ID coordinates
        WidgetLayoutItem neg = def.widgets.first();
        neg.col = -1;
        QCOMPARE(WorkspaceLayoutEngine::validateItem(neg).code, DeviceErrorCode::InvalidArgument);
        neg.col = 0;
        neg.row = -2;
        QCOMPARE(WorkspaceLayoutEngine::validateItem(neg).code, DeviceErrorCode::InvalidArgument);
        neg.row = 0;
        neg.id.clear();
        QCOMPARE(WorkspaceLayoutEngine::validateItem(neg).code, DeviceErrorCode::InvalidArgument);
    }

    void collisionResolutionDeterministicHiddenAndUnresolvablePreservation()
    {
        // 5 & 6. Two-widget and multi-widget deterministic collision resolution
        QList<WidgetLayoutItem> widgets = WorkspaceLayoutState::createDefault().widgets;
        // Move device_stage to cover all 12 columns at row 0..5 -> pushes connection_status & quick_actions down
        widgets[0].col = 0;
        widgets[0].row = 0;
        widgets[0].colSpan = 12;
        widgets[0].rowSpan = 6;

        QList<WidgetLayoutItem> copyForDeterminism = widgets;
        QVERIFY(WorkspaceLayoutEngine::resolveCollisions(widgets, QStringLiteral("device_stage")).isOk());
        QVERIFY(WorkspaceLayoutEngine::resolveCollisions(copyForDeterminism, QStringLiteral("device_stage")).isOk());

        // Priority widget stays at (0, 0, 12, 6); no visible overlaps remain
        QCOMPARE(widgets[0].row, 0);
        for (int i = 0; i < widgets.size(); ++i) {
            QCOMPARE(widgets[i].row, copyForDeterminism[i].row);
            QCOMPARE(widgets[i].col, copyForDeterminism[i].col);
            for (int j = i + 1; j < widgets.size(); ++j) {
                QVERIFY(!WorkspaceLayoutEngine::rectsOverlap(widgets[i], widgets[j]));
            }
        }
        QVERIFY(widgets[1].row >= 6);
        QVERIFY(widgets[2].row >= widgets[1].row + widgets[1].rowSpan);

        // 7. Hidden widget is excluded from collision checks
        QList<WidgetLayoutItem> withHidden = WorkspaceLayoutState::createDefault().widgets;
        withHidden[1].visible = false; // connection_status hidden at (8,0,4,3)
        withHidden[0].col = 0;
        withHidden[0].row = 0;
        withHidden[0].colSpan = 12;
        withHidden[0].rowSpan = 3;
        QVERIFY(WorkspaceLayoutEngine::resolveCollisions(withHidden, QStringLiteral("device_stage")).isOk());
        // Hidden widget was NOT pushed down
        QCOMPARE(withHidden[1].row, 0);

        // 9. Unresolvable/invalid change leaves existing layout intact
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WorkspaceLayoutModel model(dir.path());
        QVERIFY(model.reload().isOk());
        const auto before = model.findWidget(QStringLiteral("device_stage"));
        QCOMPARE(model.moveOrResizeWidget(QStringLiteral("device_stage"), 10, 0, 5, 4).code,
                 DeviceErrorCode::InvalidArgument);
        QCOMPARE(model.findWidget(QStringLiteral("device_stage"))->col, before->col);
        QCOMPARE(model.findWidget(QStringLiteral("device_stage"))->colSpan, before->colSpan);
    }

    void persistenceCorruptUnsupportedSchemaUnknownWidgetsRollbackAndUpgrade()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        // 10. Save and reload workspace.json
        {
            WorkspaceLayoutModel model(dir.path());
            QVERIFY(model.reload().isOk());
            QVERIFY(model.setViewMode(WorkspaceViewMode::Compact).isOk());
            QVERIFY(model.moveOrResizeWidget(QStringLiteral("device_stage"), 0, 0, 12, 5).isOk());
            QVERIFY(model.setWidgetVisible(QStringLiteral("quick_actions"), false).isOk());
        }
        {
            WorkspaceLayoutModel reloaded(dir.path());
            QVERIFY(reloaded.reload().isOk());
            QCOMPARE(reloaded.viewMode(), WorkspaceViewMode::Compact);
            QCOMPARE(reloaded.findWidget(QStringLiteral("device_stage"))->colSpan, 12);
            QCOMPARE(reloaded.findWidget(QStringLiteral("quick_actions"))->visible, false);
        }

        // 11. Corrupt JSON MUST NOT be overwritten on reload
        const QString wsPath = WorkspaceLayoutStore(dir.path()).workspaceFilePath();
        const QByteArray corruptBytes = QByteArrayLiteral("{corrupt_workspace_json");
        {
            QFile f(wsPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QCOMPARE(f.write(corruptBytes), corruptBytes.size());
        }
        {
            WorkspaceLayoutModel corruptModel(dir.path());
            QCOMPARE(corruptModel.reload().code, DeviceErrorCode::CorruptedData);
            QVERIFY(corruptModel.isLoadedFromCorruptOrUnsupportedFile());
            QCOMPARE(corruptModel.rowCount(), 3); // fell back to default in memory
            QFile f(wsPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), corruptBytes); // untouched on disk!
        }

        // 12. Unsupported newer schemaVersion MUST NOT be overwritten on reload
        const QByteArray futureBytes = QByteArrayLiteral(R"({"schemaVersion":99,"viewMode":"auto","gridColumns":12,"widgets":[]})");
        {
            QFile f(wsPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QCOMPARE(f.write(futureBytes), futureBytes.size());
        }
        {
            WorkspaceLayoutModel futureModel(dir.path());
            QCOMPARE(futureModel.reload().code, DeviceErrorCode::UnsupportedSchemaVersion);
            QFile f(wsPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), futureBytes); // untouched on disk!
        }

        // 13 & 15. Missing fields, unknown widget IDs preserved, and newly added default widgets merged
        const QByteArray partialWithUnknown = QByteArrayLiteral(R"({
            "schemaVersion": 1,
            "widgets": [
                {"id": "device_stage", "col": 0, "row": 0, "colSpan": 6, "rowSpan": 4},
                {"id": "future_plugin_widget", "col": 6, "row": 0, "colSpan": 6, "rowSpan": 4, "visible": true}
            ]
        })");
        {
            QFile f(wsPath);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QCOMPARE(f.write(partialWithUnknown), partialWithUnknown.size());
        }
        {
            WorkspaceLayoutModel mergedModel(dir.path());
            QVERIFY(mergedModel.reload().isOk());
            // Existing user preference preserved
            QCOMPARE(mergedModel.findWidget(QStringLiteral("device_stage"))->colSpan, 6);
            // Newly added default widgets (connection_status, quick_actions) merged in
            QVERIFY(mergedModel.findWidget(QStringLiteral("connection_status")).has_value());
            QVERIFY(mergedModel.findWidget(QStringLiteral("quick_actions")).has_value());
            // Unknown widget preserved verbatim
            QCOMPARE(mergedModel.state().preservedUnknownWidgets.size(), 1);
            QCOMPARE(mergedModel.state().preservedUnknownWidgets.first().value(QStringLiteral("id")).toString(),
                     QStringLiteral("future_plugin_widget"));
        }

        // 14. Atomic write error -> in-memory state stays consistent (rolled back)
        WorkspaceLayoutModel rwModel(dir.path());
        QVERIFY(rwModel.reload().isOk());
        const WorkspaceViewMode prevMode = rwModel.viewMode();
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner);
        const DeviceError writeErr = rwModel.setViewMode(WorkspaceViewMode::Detailed);
        QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!writeErr.isOk());
        QCOMPARE(rwModel.viewMode(), prevMode);
    }

    void stage33DragResizeEdgesCornersOrderZOrderViewModeAndReset()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WorkspaceLayoutModel model(dir.path());
        QVERIFY(model.reload().isOk());

        // Drag widget to new column/row
        QVERIFY(model.moveOrResizeWidgetFromQml(QStringLiteral("quick_actions"), 0, 6, 4, 3));
        QCOMPARE(model.findWidget(QStringLiteral("quick_actions"))->col, 0);
        QCOMPARE(model.findWidget(QStringLiteral("quick_actions"))->row, 6);

        // Resize via edges & corners (right, bottom, left, top)
        QVERIFY(model.moveOrResizeWidgetFromQml(QStringLiteral("quick_actions"), 0, 6, 6, 4));
        QCOMPARE(model.findWidget(QStringLiteral("quick_actions"))->colSpan, 6);
        QCOMPARE(model.findWidget(QStringLiteral("quick_actions"))->rowSpan, 4);

        // Reorder & bring to front (zOrder)
        QVERIFY(model.moveWidgetOrderFromQml(QStringLiteral("quick_actions"), -1));
        QVERIFY(model.bringWidgetToFrontFromQml(QStringLiteral("connection_status")));
        QVERIFY(model.findWidget(QStringLiteral("connection_status"))->zOrder > 0);

        // View mode switching & persistence (manual mode does not auto-revert)
        QVERIFY(model.setViewModeFromQml(QStringLiteral("detailed")));
        QCOMPARE(model.viewModeString(), QStringLiteral("detailed"));
        {
            WorkspaceLayoutModel reloaded(dir.path());
            QVERIFY(reloaded.reload().isOk());
            QCOMPARE(reloaded.viewModeString(), QStringLiteral("detailed"));
            QCOMPARE(reloaded.findWidget(QStringLiteral("quick_actions"))->colSpan, 6);
        }

        // Reset to default restores defaults cleanly
        QVERIFY(model.resetToDefaultFromQml());
        QCOMPARE(model.viewModeString(), QStringLiteral("auto"));
        QCOMPARE(model.findWidget(QStringLiteral("device_stage"))->colSpan, 8);
    }
};

QTEST_MAIN(DeviceCenterWorkspaceTest)
#include "DeviceCenterWorkspaceTest.moc"

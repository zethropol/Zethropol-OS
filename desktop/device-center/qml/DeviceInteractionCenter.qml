import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: centerRoot
    objectName: "deviceInteractionCenter"

    property var controller: null
    property var deviceModel: null
    property bool workspaceActive: false

    signal openTransfersRequested()

    readonly property bool isWideLayout: width >= 1120
    readonly property bool isMediumLayout: width >= 740 && width < 1120
    readonly property int panelColumns: isWideLayout ? 3 : (isMediumLayout ? 2 : 1)

    Flickable {
        id: interactionFlick
        objectName: "interactionScrollArea"
        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height, interactionContent.implicitHeight)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: interactionFlick.contentHeight > interactionFlick.height + 2 ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }

        ColumnLayout {
            id: interactionContent
            width: interactionFlick.width
            height: Math.max(interactionFlick.height, implicitHeight)
            spacing: 12

            // Upper section: 3D Device Workspace (single active View3D rule enforced)
            InteractionDeviceWorkspace {
                id: deviceWorkspace
                Layout.fillWidth: true
                controller: centerRoot.controller
                deviceModel: centerRoot.deviceModel
                workspaceActive: centerRoot.workspaceActive
            }

            // Lower section: Adaptive interaction panels (3-col wide, 2+1 medium, 1-col narrow)
            GridLayout {
                id: panelsGrid
                objectName: "interactionPanelsGrid"
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: centerRoot.panelColumns
                columnSpacing: 12
                rowSpacing: 12

                // 1. File Sharing panel
                FileSharingPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: centerRoot.isWideLayout ? Math.floor(centerRoot.width * 0.28) : -1
                    Layout.minimumHeight: centerRoot.isWideLayout ? 240 : 230
                    controller: centerRoot.controller
                    onOpenTransfersRequested: centerRoot.openTransfersRequested()
                }

                // 2. Clipboard Sync panel (paired with File Sharing on medium 2-col layout)
                ClipboardSyncPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: centerRoot.isWideLayout ? Math.floor(centerRoot.width * 0.28) : -1
                    Layout.minimumHeight: centerRoot.isWideLayout ? 240 : 230
                    controller: centerRoot.controller
                }

                // 3. Unified Notifications panel (wider in 3-col, full-span in 2-col so filters never clip)
                UnifiedNotificationsPanel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.columnSpan: centerRoot.isMediumLayout ? 2 : 1
                    Layout.preferredWidth: centerRoot.isWideLayout ? Math.floor(centerRoot.width * 0.42) : -1
                    Layout.minimumHeight: centerRoot.isWideLayout ? 240 : 250
                    controller: centerRoot.controller
                    deviceModel: centerRoot.deviceModel
                }
            }
        }
    }
}

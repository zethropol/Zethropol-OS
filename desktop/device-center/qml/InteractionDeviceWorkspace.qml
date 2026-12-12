import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: workspace
    objectName: "interactionDeviceWorkspace"

    property var controller: null
    property var deviceModel: null
    property bool workspaceActive: false
    readonly property bool quick3dAvailable: controller ? controller.quick3dAvailable : false
    readonly property int deviceCount: deviceModel ? deviceModel.count : 0
    readonly property int selectedCount: deviceModel ? deviceModel.selectedCount : 0

    // Deterministic single primary device ID:
    // Uses controller.focusedDeviceId if non-empty, otherwise falls back to first device when non-empty.
    property string primaryDeviceId: ""

    function resolvePrimaryDeviceId() {
        if (!deviceModel || deviceModel.count === 0) {
            primaryDeviceId = ""
            return
        }
        if (controller && controller.focusedDeviceId && controller.focusedDeviceId.length > 0) {
            primaryDeviceId = controller.focusedDeviceId
            return
        }
        var firstIdx = deviceModel.index(0, 0)
        // Qt.UserRole + 1 == DeviceIdRole
        var firstId = deviceModel.data(firstIdx, Qt.UserRole + 1)
        primaryDeviceId = firstId ? String(firstId) : ""
    }

    Component.onCompleted: resolvePrimaryDeviceId()
    onDeviceCountChanged: resolvePrimaryDeviceId()
    onControllerChanged: resolvePrimaryDeviceId()

    Connections {
        target: workspace.controller
        function onStateChanged() {
            workspace.resolvePrimaryDeviceId()
        }
    }

    radius: 14
    color: "#091029"
    border.width: 1
    border.color: "#1E336B"
    implicitHeight: workspaceCol.implicitHeight + 24

    ColumnLayout {
        id: workspaceCol
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label {
                text: "3D Cihaz Çalışma Alanı"
                color: "#EAF2FF"
                font.pixelSize: 14
                font.bold: true
            }

            Rectangle {
                visible: workspace.selectedCount > 0
                color: "#163366"
                border.color: "#00E5FF"
                border.width: 1
                radius: 8
                implicitWidth: selLbl.implicitWidth + 14
                implicitHeight: 22
                Label {
                    id: selLbl
                    anchors.centerIn: parent
                    text: workspace.selectedCount + " cihaz seçili"
                    color: "#00E5FF"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            Item { Layout.fillWidth: true }

            ZethropolButton {
                visible: workspace.selectedCount > 0
                text: "Seçimi Temizle"
                tone: "secondary"
                implicitHeight: 28
                onClicked: {
                    if (workspace.deviceModel) {
                        workspace.deviceModel.clearSelection()
                    }
                }
            }
        }

        // Empty state (no 3D components instantiated)
        Rectangle {
            objectName: "interactionEmptyState"
            visible: workspace.deviceCount === 0
            Layout.fillWidth: true
            implicitHeight: 120
            radius: 10
            color: "#060B1E"
            border.color: "#1E293B"

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 4
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Kayıtlı cihaz bulunmuyor"
                    color: "#CBD5E1"
                    font.pixelSize: 13
                    font.bold: true
                }
                Label {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Etkileşim çalışma alanını kullanmak için Cihazlar sekmesinden bir cihaz eşleştirin."
                    color: "#64748B"
                    font.pixelSize: 11
                }
            }
        }

        // Horizontal device strip with balanced card widths & single-active-View3D guarantee
        Flickable {
            id: deviceStripFlick
            visible: workspace.deviceCount > 0
            Layout.fillWidth: true
            implicitHeight: 260
            contentWidth: Math.max(width, cardRow.implicitWidth)
            contentHeight: height
            clip: true
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds

            readonly property int cardSpacing: 12
            readonly property int balancedCardWidth: {
                if (workspace.deviceCount <= 0) return 240
                if (workspace.deviceCount <= 3) {
                    var avail = width - cardSpacing * (workspace.deviceCount - 1)
                    return Math.max(220, Math.min(360, Math.floor(avail / workspace.deviceCount)))
                }
                return 240
            }

            Row {
                id: cardRow
                spacing: deviceStripFlick.cardSpacing
                anchors.horizontalCenter: cardRow.implicitWidth < deviceStripFlick.width ? parent.horizontalCenter : undefined

                Repeater {
                    id: deviceRepeater
                    objectName: "interactionDeviceRepeater"
                    model: workspace.deviceModel

                    delegate: Item {
                        required property string deviceId
                        required property string displayName
                        required property string deviceType
                        required property bool isOnline
                        required property bool isSelected

                        width: deviceStripFlick.balancedCardWidth
                        height: cardItem.implicitHeight

                        InteractionDeviceCard {
                            id: cardItem
                            anchors.fill: parent
                            deviceId: parent.deviceId
                            displayName: parent.displayName
                            deviceType: parent.deviceType
                            isOnline: parent.isOnline
                            isSelected: parent.isSelected
                            isPrimary: workspace.primaryDeviceId === parent.deviceId
                            workspaceActive: workspace.workspaceActive
                            quick3dAvailable: workspace.quick3dAvailable

                            onToggleSelectRequested: function(id) {
                                if (workspace.deviceModel) {
                                    workspace.deviceModel.toggleSelection(id)
                                }
                            }
                            onFocusPrimaryRequested: function(id) {
                                workspace.primaryDeviceId = id
                                if (workspace.controller) {
                                    workspace.controller.setFocusedDeviceId(id)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

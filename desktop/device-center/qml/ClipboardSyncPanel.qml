import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "clipboardSyncPanel"

    property var controller: null
    property var targetStatuses: []

    function refreshTargets() {
        if (!controller) {
            targetStatuses = []
            return
        }
        targetStatuses = controller.clipboardTargetStatuses()
    }

    Component.onCompleted: refreshTargets()
    onControllerChanged: refreshTargets()

    Connections {
        target: panel.controller
        function onClipboardStateChanged() { panel.refreshTargets() }
        function onStateChanged() { panel.refreshTargets() }
    }

    radius: 12
    color: "#0B132B"
    border.color: (panel.controller && panel.controller.clipboardHasConflict) ? "#F59E0B" : "#2A448A"
    border.width: (panel.controller && panel.controller.clipboardHasConflict) ? 2 : 1
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: "Pano Eşitleme"
                color: "#EAF2FF"
                font.pixelSize: 14
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            Switch {
                id: enableSwitch
                objectName: "clipboardEnableSwitch"
                checked: panel.controller ? panel.controller.clipboardSyncEnabled : false
                onToggled: {
                    if (panel.controller) {
                        panel.controller.clipboardSyncEnabled = checked
                    }
                }
            }
        }

        // Status & privacy note (NEVER previews clipboard text)
        Label {
            Layout.fillWidth: true
            text: panel.controller ? panel.controller.clipboardStatusMessage : "Pano eşitleme kapalı."
            color: (panel.controller && panel.controller.clipboardSyncEnabled) ? "#38BDF8" : "#94A3B8"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            visible: panel.controller !== null && (panel.controller.clipboardLastSyncTime.length > 0 || panel.controller.clipboardSuppressedLoops > 0)

            Label {
                visible: panel.controller && panel.controller.clipboardLastSyncTime.length > 0
                text: "Son eşitleme: " + (panel.controller ? panel.controller.clipboardLastSyncTime : "")
                color: "#64748B"
                font.pixelSize: 10
            }

            Label {
                visible: panel.controller && panel.controller.clipboardSuppressedLoops > 0
                text: "Engellenen döngü: " + (panel.controller ? panel.controller.clipboardSuppressedLoops : 0)
                color: "#64748B"
                font.pixelSize: 10
            }
        }

        // Conflict resolution banner (no plaintext preview!)
        Rectangle {
            objectName: "clipboardConflictBanner"
            visible: panel.controller !== null && panel.controller.clipboardHasConflict
            Layout.fillWidth: true
            radius: 8
            color: "#2B1E0A"
            border.color: "#F59E0B"
            border.width: 1
            implicitHeight: conflictCol.implicitHeight + 14

            ColumnLayout {
                id: conflictCol
                anchors.fill: parent
                anchors.margins: 7
                spacing: 6

                Label {
                    Layout.fillWidth: true
                    text: "İki tarafta da yeni pano içeriği algılandı. Hangi tarafın korunacağını seçin:"
                    color: "#FDE68A"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 24
                        text: "Yerel Panoyu Koru"
                        onClicked: if (panel.controller) panel.controller.resolveClipboardConflictKeepLocal()
                    }
                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 24
                        text: "Uzak Değişikliği Uygula"
                        onClicked: if (panel.controller) panel.controller.resolveClipboardConflictApplyRemote()
                    }
                }
            }
        }

        // Per-device eligibility & selection
        ListView {
            id: targetsList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 80
            clip: true
            spacing: 4
            model: panel.targetStatuses

            delegate: Rectangle {
                required property var modelData
                width: targetsList.width
                implicitHeight: 34
                radius: 6
                color: modelData.eligible ? "#0E1A3D" : "#0A1024"
                border.color: modelData.eligible ? "#243B7A" : "#1E293B"
                opacity: modelData.eligible ? 1.0 : 0.72

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 8

                    CheckBox {
                        enabled: modelData.eligible
                        checked: modelData.selected
                        onToggled: {
                            if (panel.controller) {
                                panel.controller.setClipboardTargetEnabled(modelData.deviceId, checked)
                            }
                        }
                    }

                    Label {
                        text: modelData.displayName
                        color: "#EAF2FF"
                        font.pixelSize: 12
                        font.bold: modelData.eligible
                    }

                    Label {
                        Layout.fillWidth: true
                        text: modelData.statusMessage
                        color: modelData.eligible ? "#4ADE80" : "#94A3B8"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // Stop button + privacy summary
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                Layout.fillWidth: true
                text: "Yalnızca metin (≤ 256 KiB) • Disk geçmişi tutulmaz"
                color: "#64748B"
                font.pixelSize: 10
                elide: Text.ElideRight
            }

            Button {
                visible: panel.controller !== null && panel.controller.clipboardSyncEnabled
                implicitHeight: 24
                text: "Durdur"
                onClicked: if (panel.controller) panel.controller.stopClipboardSync()
            }
        }
    }
}

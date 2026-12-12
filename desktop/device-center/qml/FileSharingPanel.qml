import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "fileSharingPanel"

    property var controller: null
    property string selectedFilePath: ""
    property var targetList: []
    property var selectedTargetIds: []
    property var lastResults: []
    property var fileMeta: ({ valid: false, fileName: "", sizeBytes: -1 })

    signal openTransfersRequested()

    function refreshTargets() {
        if (!controller) {
            targetList = []
            return
        }
        targetList = controller.fileSharingTargets()
    }

    function updateFileMeta() {
        if (!controller || selectedFilePath.trim().length === 0) {
            fileMeta = ({ valid: false, fileName: "", sizeBytes: -1 })
            return
        }
        fileMeta = controller.inspectLocalFile(selectedFilePath.trim())
    }

    function isTargetChecked(deviceId) {
        return selectedTargetIds.indexOf(deviceId) >= 0
    }

    function toggleTarget(deviceId) {
        var next = selectedTargetIds.slice()
        var idx = next.indexOf(deviceId)
        if (idx >= 0) {
            next.splice(idx, 1)
        } else {
            next.push(deviceId)
        }
        selectedTargetIds = next
    }

    function formatSize(bytes) {
        if (bytes < 0) return ""
        if (bytes < 1024) return bytes + " B"
        if (bytes < 1024 * 1024) return (bytes / 1024).toFixed(1) + " KB"
        return (bytes / (1024 * 1024)).toFixed(2) + " MB"
    }

    Component.onCompleted: refreshTargets()
    onControllerChanged: refreshTargets()
    onSelectedFilePathChanged: updateFileMeta()

    Connections {
        target: panel.controller
        function onStateChanged() { panel.refreshTargets() }
        function onTransfersChanged() { panel.refreshTargets() }
    }

    radius: 12
    color: "#0B132B"
    border.color: dropArea.containsDrag ? "#00E5FF" : "#2A448A"
    border.width: dropArea.containsDrag ? 2 : 1
    clip: true

    DropArea {
        id: dropArea
        anchors.fill: parent
        onDropped: function(drop) {
            if (drop.hasUrls && drop.urls.length > 0) {
                var urlStr = drop.urls[0].toString()
                if (urlStr.indexOf("file://") === 0) {
                    panel.selectedFilePath = decodeURIComponent(urlStr.slice(7))
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: "Dosya Paylaşımı"
                color: "#EAF2FF"
                font.pixelSize: 14
                font.bold: true
            }

            Item { Layout.fillWidth: true }

            ZethropolButton {
                text: "Aktarım Penceresi"
                tone: "secondary"
                implicitHeight: 28
                onClicked: panel.openTransfersRequested()
            }
        }

        // Source file input & safe metadata display
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            TextField {
                id: filePathField
                Layout.fillWidth: true
                placeholderText: "Dosya yolu girin veya sürükleyip bırakın..."
                text: panel.selectedFilePath
                onTextChanged: panel.selectedFilePath = text
            }
        }

        Label {
            visible: panel.selectedFilePath.trim().length > 0
            Layout.fillWidth: true
            text: panel.fileMeta.valid
                  ? ("Seçili dosya: " + panel.fileMeta.fileName + " (" + panel.formatSize(panel.fileMeta.sizeBytes) + ")")
                  : "Geçerli ve güvenli bir dosya seçin (symlink veya geçersiz yol kabul edilmez)."
            color: panel.fileMeta.valid ? "#4ADE80" : "#F59E0B"
            font.pixelSize: 11
            elide: Text.ElideMiddle
        }

        // Independent target device list
        Label {
            text: "Hedef Cihazlar"
            color: "#94A3B8"
            font.pixelSize: 11
            font.bold: true
        }

        ListView {
            id: targetsView
            Layout.fillWidth: true
            Layout.preferredHeight: 96
            clip: true
            spacing: 4
            model: panel.targetList

            delegate: Rectangle {
                required property var modelData
                width: targetsView.width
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
                        checked: panel.isTargetChecked(modelData.deviceId)
                        onToggled: panel.toggleTarget(modelData.deviceId)
                    }

                    Label {
                        text: modelData.displayName
                        color: "#EAF2FF"
                        font.pixelSize: 12
                        font.bold: modelData.eligible
                    }

                    Label {
                        Layout.fillWidth: true
                        text: modelData.eligible ? "Hazır" : modelData.ineligibleReason
                        color: modelData.eligible ? "#4ADE80" : "#94A3B8"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }
            }
        }

        Button {
            Layout.fillWidth: true
            text: "Seçili Hedeflere Gönder (" + panel.selectedTargetIds.length + ")"
            enabled: panel.controller !== null
                     && panel.fileMeta.valid
                     && panel.selectedTargetIds.length > 0
            onClicked: {
                panel.lastResults = panel.controller.enqueueMultiTargetFileTransfer(
                            panel.selectedTargetIds, panel.selectedFilePath.trim())
            }
        }

        // Independent per-target results
        Repeater {
            model: panel.lastResults
            delegate: Rectangle {
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 26
                radius: 6
                color: modelData.status === "queued"
                       ? "#0F3D2E"
                       : (modelData.status === "unsupported" ? "#2D1E47" : "#3B1219")

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6

                    Label {
                        text: modelData.displayName
                        color: "#F8FAFC"
                        font.pixelSize: 11
                        font.bold: true
                    }

                    Label {
                        Layout.fillWidth: true
                        text: modelData.status === "queued"
                              ? "Kuyruğa eklendi"
                              : (modelData.error || modelData.status)
                        color: "#CBD5E1"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}

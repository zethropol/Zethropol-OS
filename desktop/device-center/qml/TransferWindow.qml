import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Window {
    id: transferWin
    objectName: "transferWindow"
    title: "Zethropol Transfer Merkezi"
    width: 560
    height: 400
    minimumWidth: 440
    minimumHeight: 320
    flags: Qt.Window | Qt.WindowStaysOnTopHint
    color: "#050818"

    required property var controller
    readonly property bool hasActive: controller ? controller.hasActiveTransfers : false

    // High-priority transfer window cannot be closed, minimized, or hidden while an active
    // transfer is running without explicit user cancellation confirmation.
    onClosing: (close) => {
        if (transferWin.hasActive) {
            close.accepted = false
            cancelAllConfirmDialog.open()
        }
    }
    onVisibilityChanged: {
        if (transferWin.hasActive
            && (visibility === Window.Minimized || visibility === Window.Hidden)) {
            visibility = Window.Windowed
            requestActivate()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Dosya Gezgini ve Aktarım Merkezi"
                textFormat: Text.PlainText
                color: "#00E5FF"
                font.pixelSize: 16
                font.bold: true
                Layout.fillWidth: true
            }
            Text {
                text: transferWin.hasActive ? "Aktif Aktarım Sürüyor" : "Hazır"
                textFormat: Text.PlainText
                color: transferWin.hasActive ? "#00E5FF" : "#C6D8F0"
                font.pixelSize: 12
                font.bold: true
            }
        }

        // Drop zone for drag-and-drop file enqueueing (local -> focused target device)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 42
            radius: 8
            color: dropArea.containsDrag ? "#17275E" : "#080E29"
            border.width: 1
            border.color: dropArea.containsDrag ? "#00E5FF" : "#2A448A"

            Text {
                anchors.centerIn: parent
                text: "Dosyaları buraya sürükleyip bırakın (Uzak klasör listeleme mevcut CLI protokollerinde desteklenmiyor)"
                textFormat: Text.PlainText
                color: "#C6D8F0"
                font.pixelSize: 11
            }

            DropArea {
                id: dropArea
                anchors.fill: parent
                onDropped: (drop) => {
                    if (!transferWin.controller || !drop.hasUrls) return
                    const targetId = transferWin.controller.focusedDeviceId
                    if (!targetId || targetId.length === 0) return
                    for (let i = 0; i < drop.urls.length; ++i) {
                        const localPath = drop.urls[i].toString().replace("file://", "")
                        transferWin.controller.enqueueFileTransfer(targetId, localPath)
                    }
                }
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: transferWin.controller ? transferWin.controller.transfers : []
            delegate: Rectangle {
                width: ListView.view.width
                height: 76
                radius: 10
                color: "#0E173D"
                border.width: 1
                border.color: modelData.active ? "#00E5FF" : "#2A448A"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: modelData.fileName + " (" + modelData.transport + ")"
                            textFormat: Text.PlainText
                            color: "#EAF2FF"
                            font.pixelSize: 12
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Text {
                            text: modelData.stateLabel
                            textFormat: Text.PlainText
                            color: modelData.active ? "#00E5FF" : "#C6D8F0"
                            font.pixelSize: 11
                            font.bold: true
                        }
                        ZethropolButton {
                            visible: modelData.active
                            text: "İptal"
                            tone: "danger"
                            implicitHeight: 24
                            onClicked: if (transferWin.controller) transferWin.controller.cancelTransfer(modelData.transferId)
                        }
                    }

                    Text {
                        text: "Kaynak: " + modelData.sourceDeviceId + " → Hedef: " + modelData.targetDeviceId.slice(0, 8) + "…"
                              + " • Boyut: " + modelData.totalBytes + " B"
                        textFormat: Text.PlainText
                        color: "#C6D8F0"
                        font.pixelSize: 10
                    }

                    Text {
                        visible: modelData.errorMessage.length > 0
                        text: modelData.errorMessage
                        textFormat: Text.PlainText
                        color: "#FFB74D"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            ZethropolButton {
                text: "Kapat"
                enabled: !transferWin.hasActive
                onClicked: transferWin.close()
            }
        }
    }

    Dialog {
        id: cancelAllConfirmDialog
        objectName: "cancelTransferConfirmDialog"
        title: "Aktarımı İptal Et"
        modal: true
        width: 400
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: cancelAllConfirmDialog.availableWidth
            text: "Devam eden dosya aktarımı var. İptal edip pencereyi kapatmak istiyor musunuz?"
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (transferWin.controller) {
                transferWin.controller.cancelAllTransfers()
            }
            if (!transferWin.hasActive) {
                transferWin.close()
            }
        }
    }
}

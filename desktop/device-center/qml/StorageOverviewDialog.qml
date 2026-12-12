import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: storageDialog
    objectName: "storageOverviewDialog"
    title: "Depolama Yönetimi ve Analizi"
    modal: true
    width: Math.min(720, parent ? parent.width - 40 : 720)
    height: Math.min(540, parent ? parent.height - 40 : 540)
    anchors.centerIn: Overlay.overlay
    padding: 16

    required property var controller
    property string targetDeviceId: ""
    property var summary: ({})
    property var files: []
    property var suggestions: []
    property string pendingDeletePath: ""

    function reloadView() {
        if (controller && targetDeviceId.length > 0) {
            summary = controller.deviceStorageSummary(targetDeviceId)
            files = controller.deviceStorageFiles(targetDeviceId)
            suggestions = controller.deviceCleanupSuggestions(targetDeviceId)
        } else {
            summary = ({})
            files = []
            suggestions = []
        }
    }

    function formatGb(bytes) {
        if (bytes === undefined || bytes < 0) return "Bilinmiyor"
        return (bytes / (1024 * 1024 * 1024)).toFixed(2) + " GB"
    }

    onOpened: reloadView()

    Connections {
        target: storageDialog.controller
        function onStorageChanged(devId) {
            if (devId === storageDialog.targetDeviceId) {
                storageDialog.reloadView()
            }
        }
    }

    background: Rectangle {
        radius: 14
        color: "#080E29"
        border.width: 1
        border.color: "#2A448A"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Header + Refresh
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Genel Bakış (" + (storageDialog.summary.platformName || "Bilinmeyen Platform") + ")"
                      + (storageDialog.summary.isStale ? " [Çevrimdışı / Son Bilinen]" : "")
                textFormat: Text.PlainText
                color: "#00E5FF"
                font.pixelSize: 14
                font.bold: true
                Layout.fillWidth: true
            }
            ZethropolButton {
                text: "Analizi Yenile"
                tone: "primary"
                implicitHeight: 28
                onClicked: if (storageDialog.controller && storageDialog.targetDeviceId.length > 0) storageDialog.controller.refreshDeviceStorage(storageDialog.targetDeviceId)
            }
        }

        // Orbit Chrome 3D-depth Capacity Bar (driven ONLY by real data!)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 92
            radius: 12
            color: "#050818"
            border.width: 1
            border.color: "#2A448A"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                Text {
                    text: storageDialog.summary.hasCapacity
                          ? ("Kullanılan: " + storageDialog.formatGb(storageDialog.summary.usedBytes)
                             + " / " + storageDialog.formatGb(storageDialog.summary.totalBytes)
                             + " • Boş: " + storageDialog.formatGb(storageDialog.summary.freeBytes)
                             + " (%" + Math.round(storageDialog.summary.usagePercent) + ")")
                          : "Kapasite bilgisi alınamadı (Bilinmiyor)"
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 12
                    font.bold: true
                }

                // Layered 3D-depth chrome bar (empty when no real capacity data)
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 18
                    radius: 9
                    color: "#0E173D"
                    border.width: 1
                    border.color: "#2A448A"
                    clip: true

                    Rectangle {
                        visible: Boolean(storageDialog.summary.hasCapacity)
                        width: parent.width * Math.max(0, Math.min(1, (storageDialog.summary.usagePercent || 0) / 100.0))
                        height: parent.height
                        radius: 9
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: "#2979FF" }
                            GradientStop { position: 0.65; color: "#00E5FF" }
                            GradientStop { position: 1.0; color: "#8055D9" }
                        }
                    }
                }

                Text {
                    text: storageDialog.summary.platformName === "iOS"
                          ? "iOS: Kapasite ideviceinfo üzerinden okunur; Apple sandbox nedeniyle dosya listeleme/silme desteklenmiyor."
                          : "Android: Kapasite /data üzerinden, kullanıcı dosyaları yalnızca erişilebilir /sdcard/ kapsamından okunur."
                    textFormat: Text.PlainText
                    color: "#9BB8DE"
                    font.pixelSize: 10
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }

        // Detailed Analysis: Accessible Files & Cleanup Suggestions
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "#050818"
            border.width: 1
            border.color: "#2A448A"
            clip: true

            Text {
                anchors.centerIn: parent
                visible: !storageDialog.summary.canListFiles || storageDialog.files.length === 0
                text: !storageDialog.summary.canListFiles
                      ? "Bu platformda dosya listeleme ve analiz desteklenmiyor."
                      : "Erişilebilir kullanıcı dosyası bulunamadı."
                textFormat: Text.PlainText
                color: "#9BB8DE"
                font.pixelSize: 12
            }

            ListView {
                anchors.fill: parent
                anchors.margins: 8
                visible: Boolean(storageDialog.summary.canListFiles) && storageDialog.files.length > 0
                spacing: 6
                model: storageDialog.files
                delegate: Rectangle {
                    width: ListView.view.width
                    height: 44
                    radius: 8
                    color: "#0E173D"
                    border.width: 1
                    border.color: "#2A448A"

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 8
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 1
                            Text {
                                text: modelData.name + " [" + modelData.category + "]"
                                textFormat: Text.PlainText
                                color: "#EAF2FF"; font.pixelSize: 12; font.bold: true
                                elide: Text.ElideRight; Layout.fillWidth: true
                            }
                            Text {
                                text: modelData.path + " • " + modelData.sizeBytes + " B"
                                textFormat: Text.PlainText
                                color: "#9BB8DE"; font.pixelSize: 10
                                elide: Text.ElideRight; Layout.fillWidth: true
                            }
                        }
                        ZethropolButton {
                            text: "Sil"
                            tone: "danger"
                            implicitHeight: 26
                            enabled: Boolean(storageDialog.summary.canDeleteUserFiles) && !modelData.isSystemProtected && !modelData.isDir
                            onClicked: {
                                storageDialog.pendingDeletePath = modelData.path
                                deleteFileConfirmDialog.open()
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "Temizlik Önerisi: " + storageDialog.suggestions.length + " öğe (otomatik silme yapılmaz)"
                textFormat: Text.PlainText
                color: "#C6D8F0"
                font.pixelSize: 11
                Layout.fillWidth: true
            }
            ZethropolButton {
                text: "Kapat"
                onClicked: storageDialog.close()
            }
        }
    }

    Dialog {
        id: deleteFileConfirmDialog
        objectName: "deleteStorageFileConfirmDialog"
        title: "Dosya Silme Onayı"
        modal: true
        width: 440
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.Cancel
        contentItem: Text {
            width: deleteFileConfirmDialog.availableWidth
            text: "Aşağıdaki dosya kalıcı olarak silinecek ve bu işlem geri alınamayabilir:\n" + storageDialog.pendingDeletePath
            textFormat: Text.PlainText
            color: "#EAF2FF"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (storageDialog.controller && storageDialog.pendingDeletePath.length > 0) {
                storageDialog.controller.deleteDeviceStorageFile(
                    storageDialog.targetDeviceId, storageDialog.pendingDeletePath, true)
            }
        }
    }
}

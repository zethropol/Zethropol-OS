import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Rectangle {
    id: histView

    property var controller: null
    property int selectedDaysBack: 0 // 0 = Tümü, 7, 30
    property bool confirmClear: false
    property string exportStatusText: ""
    signal closeRequested()

    readonly property var summary: (controller && controller.historySummary) ? controller.historySummary : ({})
    readonly property int completedCount: summary.completedCount ? Number(summary.completedCount) : 0

    color: "#050A18"

    FileDialog {
        id: csvExportDialog
        title: "Geçmişi CSV Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CSV dosyaları (*.csv)"]
        onAccepted: {
            if (histView.controller) {
                var ok = histView.controller.exportHistoryCsv(selectedFile.toString())
                histView.exportStatusText = ok ? "CSV dışa aktarıldı." : "CSV dışa aktarma hatası."
            }
        }
    }

    FileDialog {
        id: jsonExportDialog
        title: "Geçmişi JSON Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        nameFilters: ["JSON dosyaları (*.json)"]
        onAccepted: {
            if (histView.controller) {
                var ok = histView.controller.exportHistoryJson(selectedFile.toString())
                histView.exportStatusText = ok ? "JSON dışa aktarıldı." : "JSON dışa aktarma hatası."
            }
        }
    }

    ColumnLayout {
        anchors { fill: parent; margins: 18 }
        spacing: 10

        // 1. Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Controls.Label {
                text: "TEST GEÇMİŞİ VE ANALİZ"
                color: "#00E5FF"
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 1.2
            }

            Item { Layout.fillWidth: true }

            Controls.Button {
                text: "CSV"
                onClicked: csvExportDialog.open()
                contentItem: Controls.Label { text: parent.text; color: "#00E5FF"; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#111D3E"; border.width: 1; border.color: "#2A448A" }
            }

            Controls.Button {
                text: "JSON"
                onClicked: jsonExportDialog.open()
                contentItem: Controls.Label { text: parent.text; color: "#8055D9"; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#111D3E"; border.width: 1; border.color: "#2A448A" }
            }

            Controls.Button {
                text: "Kapat"
                onClicked: histView.closeRequested()
                contentItem: Controls.Label { text: parent.text; color: "#E8F0FF"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#0B132B"; border.width: 1; border.color: "#2A448A" }
            }
        }

        // 2. Summary Stats Strip (only completed tests included)
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            columnSpacing: 8
            rowSpacing: 8

            Repeater {
                model: [
                    { t: "ORT. İNDİRME", v: histView.completedCount > 0 ? (Number(histView.summary.avgDownloadMbps || 0).toFixed(1) + " Mbps") : "—", c: "#00E5FF" },
                    { t: "ORT. YÜKLEME", v: histView.completedCount > 0 ? (Number(histView.summary.avgUploadMbps || 0).toFixed(1) + " Mbps") : "—", c: "#8055D9" },
                    { t: "MEDYAN PİNG", v: histView.completedCount > 0 ? (Number(histView.summary.medianPingMs || 0).toFixed(1) + " ms") : "—", c: "#2979FF" },
                    { t: "BAŞARILI / TOPLAM", v: histView.completedCount + " / " + Number(histView.summary.totalRecords || 0), c: "#C4D4EC" }
                ]

                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 50
                    radius: 8
                    color: "#0B132B"
                    border.width: 1
                    border.color: "#1E3469"

                    Column {
                        anchors { fill: parent; margins: 7 }
                        spacing: 2
                        Controls.Label { text: modelData.t; color: "#8E9FB8"; font.pixelSize: 9; font.bold: true }
                        Controls.Label { text: modelData.v; color: modelData.c; font.pixelSize: 13; font.bold: true }
                    }
                }
            }
        }

        // 3. Trend Graph (or honest insufficient-data notice)
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 92
            radius: 10
            color: "#0B132B"
            border.width: 1
            border.color: "#1E3469"

            LiveGraph {
                anchors.fill: parent
                visible: histView.completedCount >= 2
                downloadSamples: histView.controller ? histView.controller.historyTrendDl : []
                uploadSamples: histView.controller ? histView.controller.historyTrendUl : []
            }

            Controls.Label {
                anchors.centerIn: parent
                visible: histView.completedCount < 2
                text: "Eğilim grafiği için en az 2 tamamlanmış test kaydı gereklidir."
                color: "#8E9FB8"
                font.pixelSize: 11
            }
        }

        // 4. Filter & Clear Bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Controls.TextField {
                id: serverFilterInput
                Layout.fillWidth: true
                placeholderText: "Sunucu, konum veya sağlayıcı ara..."
                onTextChanged: {
                    if (histView.controller) {
                        histView.controller.refreshHistory(histView.selectedDaysBack, text, 100)
                    }
                }
            }

            Controls.Button {
                text: histView.selectedDaysBack === 0 ? "Tümü" : (histView.selectedDaysBack + " Gün")
                onClicked: {
                    histView.selectedDaysBack = (histView.selectedDaysBack === 0) ? 7 : (histView.selectedDaysBack === 7 ? 30 : 0)
                    if (histView.controller) {
                        histView.controller.refreshHistory(histView.selectedDaysBack, serverFilterInput.text, 100)
                    }
                }
                contentItem: Controls.Label { text: parent.text; color: "#C4D4EC"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#111D3E"; border.width: 1; border.color: "#2A448A" }
            }

            Controls.Button {
                visible: !histView.confirmClear
                text: "Tümünü Sil"
                onClicked: histView.confirmClear = true
                contentItem: Controls.Label { text: parent.text; color: "#FF6B81"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#0B132B"; border.width: 1; border.color: "#5C2232" }
            }

            Controls.Button {
                visible: histView.confirmClear
                text: "Onayla"
                onClicked: {
                    histView.confirmClear = false
                    if (histView.controller) histView.controller.clearHistory()
                }
                contentItem: Controls.Label { text: parent.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#D63031" }
            }

            Controls.Button {
                visible: histView.confirmClear
                text: "İptal"
                onClicked: histView.confirmClear = false
                contentItem: Controls.Label { text: parent.text; color: "#C4D4EC"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#111D3E" }
            }
        }

        Controls.Label {
            visible: histView.exportStatusText.length > 0
            text: histView.exportStatusText
            color: "#00E5FF"
            font.pixelSize: 11
        }

        // 5. History List
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: histView.controller ? histView.controller.historyRecords : []

            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width
                height: 54
                radius: 8
                color: "#0B132B"
                border.width: 1
                border.color: modelData.status === "completed" ? "#1E3469"
                              : (modelData.status === "cancelled" ? "#5C4B22" : "#5C2232")

                RowLayout {
                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Controls.Label {
                            text: modelData.timestampLocal + "  •  " + modelData.serverName
                            color: "#FFFFFF"
                            font.pixelSize: 12
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Controls.Label {
                            text: modelData.status === "completed"
                                  ? ("DL: " + Number(modelData.downloadMbps).toFixed(1) + " Mbps  •  UL: "
                                     + Number(modelData.uploadMbps).toFixed(1) + " Mbps  •  Ping: "
                                     + Number(modelData.pingMs).toFixed(1) + " ms")
                                  : (modelData.status === "cancelled" ? "İptal Edildi" : ("Hata: " + modelData.errorMessage))
                            color: modelData.status === "completed" ? "#00E5FF" : "#FF9F43"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }

                    Controls.ToolButton {
                        text: "×"
                        onClicked: if (histView.controller) histView.controller.deleteHistoryRecord(modelData.id)
                        contentItem: Controls.Label { text: parent.text; color: "#8E9FB8"; font.pixelSize: 15; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }
    }
}

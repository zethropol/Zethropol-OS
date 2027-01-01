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

    color: (Window.window ? Window.window.bgCanvas : "#070C18")

    property string pendingDeleteKind: ""
    property var pendingDeleteId: null

    Controls.Dialog {
        id: confirmDeleteDialog
        modal: true
        anchors.centerIn: parent
        width: 360
        title: "Geçmiş Silme Onayı"
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.No
        Controls.Label {
            width: parent.width
            text: histView.pendingDeleteKind === "all"
                ? "Tüm hız testi geçmişini silmek istediğinize emin misiniz?"
                : "Seçili hız testi kaydını silmek istediğinize emin misiniz?"
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (!histView.controller) return
            if (histView.pendingDeleteKind === "all") histView.controller.clearHistory()
            else if (histView.pendingDeleteKind === "single") histView.controller.deleteHistoryRecord(histView.pendingDeleteId)
            histView.pendingDeleteKind = ""; histView.pendingDeleteId = null
        }
    }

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
                color: (Window.window ? Window.window.accent : "#38BDF8")
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 1.2
            }

            Item { Layout.fillWidth: true }

            Controls.Button {
                text: "CSV"
                onClicked: csvExportDialog.open()
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.accent : "#38BDF8"); font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: (Window.window ? Window.window.bgCardAlt : "#101D38"); border.width: 1; border.color: (Window.window ? Window.window.borderSubtle : "#1F3256") }
            }

            Controls.Button {
                text: "JSON"
                onClicked: jsonExportDialog.open()
                contentItem: Controls.Label { text: parent.text; color: "#8055D9"; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: (Window.window ? Window.window.bgCardAlt : "#101D38"); border.width: 1; border.color: (Window.window ? Window.window.borderSubtle : "#1F3256") }
            }

            Controls.Button {
                text: "Kapat"
                onClicked: histView.closeRequested()
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.textPrimary : "#F1F5F9"); font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: (Window.window ? Window.window.bgCard : "#0E172A"); border.width: 1; border.color: (Window.window ? Window.window.borderSubtle : "#1F3256") }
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
                    { t: "ORT. İNDİRME", v: histView.completedCount > 0 ? (Number(histView.summary.avgDownloadMbps || 0).toFixed(1) + " Mbps") : "—", c: (Window.window ? Window.window.accent : "#38BDF8") },
                    { t: "ORT. YÜKLEME", v: histView.completedCount > 0 ? (Number(histView.summary.avgUploadMbps || 0).toFixed(1) + " Mbps") : "—", c: "#8055D9" },
                    { t: "MEDYAN PİNG", v: histView.completedCount > 0 ? (Number(histView.summary.medianPingMs || 0).toFixed(1) + " ms") : "—", c: (Window.window ? Window.window.accent : "#38BDF8") },
                    { t: "BAŞARILI / TOPLAM", v: histView.completedCount + " / " + Number(histView.summary.totalRecords || 0), c: (Window.window ? Window.window.textSecondary : "#94A3B8") }
                ]

                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 50
                    radius: 8
                    color: (Window.window ? Window.window.bgCard : "#0E172A")
                    border.width: 1
                    border.color: (Window.window ? Window.window.borderSubtle : "#1F3256")

                    Column {
                        anchors { fill: parent; margins: 7 }
                        spacing: 2
                        Controls.Label { text: modelData.t; color: (Window.window ? Window.window.textSecondary : "#94A3B8"); font.pixelSize: 9; font.bold: true }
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
            color: (Window.window ? Window.window.bgCard : "#0E172A")
            border.width: 1
            border.color: (Window.window ? Window.window.borderSubtle : "#1F3256")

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
                color: (Window.window ? Window.window.textSecondary : "#94A3B8")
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
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.textSecondary : "#94A3B8"); font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: (Window.window ? Window.window.bgCardAlt : "#101D38"); border.width: 1; border.color: (Window.window ? Window.window.borderSubtle : "#1F3256") }
            }

            Controls.Button {
                visible: !histView.confirmClear
                text: "Tümünü Sil"
                onClicked: histView.confirmClear = true
                contentItem: Controls.Label { text: parent.text; color: "#FF6B81"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: (Window.window ? Window.window.bgCard : "#0E172A"); border.width: 1; border.color: "#5C2232" }
            }

            Controls.Button {
                visible: histView.confirmClear
                text: "Onayla"
                onClicked: {
                    histView.confirmClear = false
                    histView.pendingDeleteKind = "all"
                    confirmDeleteDialog.open()
                }
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.textPrimary : "#F1F5F9"); font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: "#D63031" }
            }

            Controls.Button {
                visible: histView.confirmClear
                text: "İptal"
                onClicked: histView.confirmClear = false
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.textSecondary : "#94A3B8"); font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 7; color: (Window.window ? Window.window.bgCardAlt : "#101D38") }
            }
        }

        Controls.Label {
            visible: histView.exportStatusText.length > 0
            text: histView.exportStatusText
            color: (Window.window ? Window.window.accent : "#38BDF8")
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
                color: (Window.window ? Window.window.bgCard : "#0E172A")
                border.width: 1
                border.color: modelData.status === "completed" ? (Window.window ? Window.window.borderSubtle : "#1F3256")
                              : (modelData.status === "cancelled" ? "#5C4B22" : "#5C2232")

                RowLayout {
                    anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Controls.Label {
                            text: modelData.timestampLocal + "  •  " + modelData.serverName
                            color: (Window.window ? Window.window.textPrimary : "#F1F5F9")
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
                            color: modelData.status === "completed" ? (Window.window ? Window.window.accent : "#38BDF8") : "#FF9F43"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }

                    Controls.ToolButton {
                        text: "×"
                        onClicked: {
                            histView.pendingDeleteKind = "single"
                            histView.pendingDeleteId = modelData.id
                            confirmDeleteDialog.open()
                        }
                        contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.textSecondary : "#94A3B8"); font.pixelSize: 15; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }
    }
}

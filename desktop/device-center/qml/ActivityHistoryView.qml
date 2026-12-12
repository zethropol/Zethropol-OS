import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "activityHistoryView"

    property var controller: null
    property string viewMode: "timeline" // "timeline" | "list"
    readonly property var historyModel: controller ? controller.activityHistoryModel : null

    function outcomeColor(outcome) {
        switch (outcome) {
        case 0: return "#22C55E" // Success
        case 1: return "#EF4444" // Failed
        case 2: return "#94A3B8" // Cancelled
        default: return "#38BDF8" // Pending
        }
    }

    function openDetail(item) {
        detailDialog.recordEventId = item.eventId
        detailDialog.recordTimestamp = item.timestamp
        detailDialog.recordDeviceId = item.deviceId
        detailDialog.recordModule = item.module
        detailDialog.recordActionType = item.actionType
        detailDialog.recordOutcomeLabel = item.outcomeLabel
        detailDialog.recordOutcome = item.outcome
        detailDialog.recordPrivacyLabel = item.privacyLabel
        detailDialog.recordSummary = item.summary
        detailDialog.open()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Header & View Mode toggle
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 46
            radius: 12
            color: "#091029"
            border.color: "#1E336B"
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Label {
                    text: "İşlem Geçmişi"
                    color: "#EAF2FF"
                    font.pixelSize: 14
                    font.bold: true
                }

                Item { Layout.preferredWidth: 8 }

                ZethropolButton {
                    objectName: "historyTimelineModeBtn"
                    text: "Zaman Çizelgesi"
                    tone: root.viewMode === "timeline" ? "primary" : "secondary"
                    implicitHeight: 28
                    onClicked: root.viewMode = "timeline"
                }
                ZethropolButton {
                    objectName: "historyListModeBtn"
                    text: "Kayıt Listesi"
                    tone: root.viewMode === "list" ? "primary" : "secondary"
                    implicitHeight: 28
                    onClicked: root.viewMode = "list"
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "Dışa Aktar"
                    implicitHeight: 28
                    onClicked: exportDialog.open()
                }
                Button {
                    text: "Geçmişi Temizle"
                    implicitHeight: 28
                    onClicked: clearConfirmDialog.open()
                }
            }
        }

        // Combined filter bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            TextField {
                id: deviceField
                Layout.preferredWidth: 160
                placeholderText: "Cihaz filtresi..."
                onTextChanged: if (root.historyModel) root.historyModel.deviceFilter = text.trim()
            }

            ComboBox {
                id: moduleCombo
                model: ["Tüm Modüller", "Connection", "Transfer", "Apps", "Storage", "Performance"]
                onActivated: {
                    if (root.historyModel) {
                        root.historyModel.moduleFilter = currentIndex === 0 ? "" : currentText
                    }
                }
            }

            ComboBox {
                id: outcomeCombo
                model: ["Tüm Sonuçlar", "Başarılı", "Başarısız", "İptal Edildi", "Beklemede"]
                onActivated: {
                    if (root.historyModel) {
                        root.historyModel.outcomeFilter = currentIndex - 1
                    }
                }
            }

            ComboBox {
                id: daysCombo
                model: ["Tüm Tarihler", "Son 24 Saat", "Son 7 Gün", "Son 30 Gün"]
                onActivated: {
                    if (!root.historyModel) return
                    var map = [0, 1, 7, 30]
                    root.historyModel.daysRangeFilter = map[currentIndex]
                }
            }

            Item { Layout.fillWidth: true }

            Button {
                text: "Filtreleri Temizle"
                onClicked: {
                    deviceField.text = ""
                    moduleCombo.currentIndex = 0
                    outcomeCombo.currentIndex = 0
                    daysCombo.currentIndex = 0
                    if (root.historyModel) root.historyModel.clearFilters()
                }
            }
        }

        // Main content: Timeline OR Compact List sharing the exact same filtered model
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#080E29"
            border.color: "#2A448A"
            border.width: 1

            // A. Timeline View (chronological + day sections + vertical status rail)
            ListView {
                id: timelineView
                objectName: "activityTimelineView"
                visible: root.viewMode === "timeline"
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 8
                model: root.historyModel

                section.property: "dateGroup"
                section.criteria: ViewSection.FullString
                section.delegate: Rectangle {
                    required property string section
                    width: timelineView.width
                    height: 26
                    color: "transparent"
                    Label {
                        anchors.verticalCenter: parent.verticalCenter
                        text: section
                        color: "#00E5FF"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }

                delegate: Item {
                    id: tlItem
                    required property string eventId
                    required property var timestamp
                    required property string timeLabel
                    required property string deviceId
                    required property string module
                    required property string actionType
                    required property int outcome
                    required property string outcomeLabel
                    required property string summary
                    required property string privacyLabel

                    width: timelineView.width
                    height: 64

                    // Vertical timeline rail + status node
                    Rectangle {
                        x: 10
                        y: 0
                        width: 2
                        height: parent.height
                        color: "#1E336B"
                    }
                    Rectangle {
                        x: 5
                        y: 24
                        width: 12
                        height: 12
                        radius: 6
                        color: root.outcomeColor(outcome)
                        border.color: "#080E29"
                        border.width: 2
                    }

                    Rectangle {
                        anchors.left: parent.left
                        anchors.leftMargin: 28
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        radius: 8
                        color: "#0E1A3D"
                        border.color: "#1E336B"

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.openDetail(tlItem)
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    text: module + " • " + actionType + " (" + outcomeLabel + ")"
                                    color: "#EAF2FF"
                                    font.pixelSize: 12
                                    font.bold: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    text: summary
                                    color: "#CBD5E1"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }

                            Label {
                                text: (deviceId.length > 0 ? deviceId : "Sistem") + " • " + timeLabel
                                color: "#94A3B8"
                                font.pixelSize: 10
                            }
                        }
                    }
                }
            }

            // B. Compact Record List View
            ListView {
                id: compactListView
                objectName: "activityCompactListView"
                visible: root.viewMode === "list"
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 4
                model: root.historyModel

                delegate: Rectangle {
                    id: rowItem
                    required property string eventId
                    required property var timestamp
                    required property string timeLabel
                    required property string dateGroup
                    required property string deviceId
                    required property string module
                    required property string actionType
                    required property int outcome
                    required property string outcomeLabel
                    required property string summary
                    required property string privacyLabel

                    width: compactListView.width
                    height: 36
                    radius: 6
                    color: "#0E1A3D"
                    border.color: "#1E336B"

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.openDetail(rowItem)
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 10

                        Rectangle {
                            width: 8
                            height: 8
                            radius: 4
                            color: root.outcomeColor(outcome)
                        }

                        Label {
                            text: dateGroup + " " + timeLabel
                            color: "#94A3B8"
                            font.pixelSize: 10
                            Layout.preferredWidth: 110
                        }

                        Label {
                            text: module + "/" + actionType
                            color: "#EAF2FF"
                            font.pixelSize: 11
                            font.bold: true
                            Layout.preferredWidth: 140
                            elide: Text.ElideRight
                        }

                        Label {
                            Layout.fillWidth: true
                            text: summary
                            color: "#CBD5E1"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }

                        Label {
                            text: deviceId.length > 0 ? deviceId : "Sistem"
                            color: "#94A3B8"
                            font.pixelSize: 10
                        }
                    }
                }
            }
        }
    }

    // Clear confirmation dialog (normal activity history ONLY; never touches security_events.json)
    Dialog {
        id: clearConfirmDialog
        title: "İşlem Geçmişini Temizle"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 420
        padding: 16

        background: Rectangle {
            color: "#0B132B"
            border.color: "#2A448A"
            radius: 12
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: "Yalnızca normal işlem geçmişi (activity_history.json) temizlenecek. Güvenlik olayları (security_events.json) korunacaktır. Devam edilsin mi?"
                color: "#EAF2FF"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: "İptal"; onClicked: clearConfirmDialog.close() }
                Button {
                    text: "Temizle"
                    onClicked: {
                        clearConfirmDialog.close()
                        if (root.controller) {
                            root.controller.clearActivityHistoryConfirmed(true)
                        }
                    }
                }
            }
        }
    }

    ActivityDetailDialog { id: detailDialog }
    ActivityExportDialog { id: exportDialog; controller: root.controller }
}

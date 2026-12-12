import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "unifiedNotificationsPanel"

    property var controller: null
    property var deviceModel: null
    property bool filterSelectedDevicesOnly: false

    readonly property var notifModel: controller ? controller.interactionNotificationModel : null

    function syncSelectedDevicesFilter() {
        if (!notifModel) return
        if (filterSelectedDevicesOnly && deviceModel) {
            notifModel.deviceIdsFilter = deviceModel.selectedDeviceIds()
        } else {
            notifModel.deviceIdsFilter = []
        }
    }

    function deviceLabelFor(deviceId) {
        if (!deviceId || deviceId.length === 0) return "Sistem"
        return deviceId
    }

    function categoryLabelFor(cat) {
        switch (cat) {
        case 0: return "Cihaz"
        case 1: return "Dosya Aktarımı"
        case 2: return "Güvenlik"
        case 3: return "Uygulama"
        default: return "Sistem"
        }
    }

    onFilterSelectedDevicesOnlyChanged: syncSelectedDevicesFilter()
    onControllerChanged: syncSelectedDevicesFilter()

    Connections {
        target: panel.deviceModel
        function onSelectionChanged() {
            if (panel.filterSelectedDevicesOnly) {
                panel.syncSelectedDevicesFilter()
            }
        }
    }

    radius: 12
    color: "#0B132B"
    border.color: "#2A448A"
    border.width: 1
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        // Header with shared unread & critical badges
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Label {
                text: "Birleşik Bildirimler"
                color: "#EAF2FF"
                font.pixelSize: 14
                font.bold: true
            }

            Rectangle {
                visible: panel.controller !== null && panel.controller.unreadNotificationCount > 0
                color: "#1F6FEB"
                radius: 8
                implicitWidth: unreadLbl.implicitWidth + 10
                implicitHeight: 20
                Label {
                    id: unreadLbl
                    anchors.centerIn: parent
                    text: panel.controller ? String(panel.controller.unreadNotificationCount) : "0"
                    color: "#FFFFFF"
                    font.pixelSize: 10
                    font.bold: true
                }
            }

            Rectangle {
                visible: panel.controller !== null && panel.controller.hasCriticalNotifications
                color: "#B91C1C"
                radius: 8
                implicitWidth: critLbl.implicitWidth + 10
                implicitHeight: 20
                Label {
                    id: critLbl
                    anchors.centerIn: parent
                    text: panel.controller ? (panel.controller.criticalNotificationCount + " kritik") : ""
                    color: "#FFFFFF"
                    font.pixelSize: 10
                    font.bold: true
                }
            }

            Item { Layout.fillWidth: true }
        }

        // View-only filter controls (responsive wrap so controls never clip on narrow widths)
        Flow {
            id: filterFlow
            objectName: "notificationFilterFlow"
            Layout.fillWidth: true
            spacing: 6

            CheckBox {
                id: selectedOnlyCheck
                text: "Seçili Cihazlar"
                checked: panel.filterSelectedDevicesOnly
                onToggled: panel.filterSelectedDevicesOnly = checked
            }

            CheckBox {
                id: unreadOnlyCheck
                text: "Okunmamış"
                onToggled: {
                    if (panel.notifModel) panel.notifModel.unreadOnly = checked
                }
            }

            ComboBox {
                id: categoryCombo
                implicitWidth: Math.min(168, Math.max(128, Math.floor(filterFlow.width * 0.44)))
                model: ["Tüm Kategoriler", "Cihaz", "Aktarım", "Güvenlik", "Uygulama", "Sistem"]
                onActivated: {
                    if (panel.notifModel) panel.notifModel.categoryFilter = currentIndex - 1
                }
            }

            ComboBox {
                id: severityCombo
                implicitWidth: Math.min(120, Math.max(96, Math.floor(filterFlow.width * 0.3)))
                model: ["Tümü", "Uyarı+", "Kritik"]
                onActivated: {
                    if (panel.notifModel) panel.notifModel.minimumSeverityFilter = currentIndex
                }
            }
        }

        // Notification list
        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 110
            clip: true
            spacing: 6
            model: panel.notifModel

            delegate: Rectangle {
                required property string eventId
                required property string deviceId
                required property int category
                required property int severity
                required property var timestamp
                required property string title
                required property string description
                required property string toastSummary
                required property int relatedAction
                required property string actionTarget
                required property bool isUnread

                width: listView.width
                implicitHeight: rowCol.implicitHeight + 14
                radius: 8
                color: isUnread ? "#13224A" : "#0C1530"
                border.color: severity === 2 ? "#EF4444" : (severity === 1 ? "#F59E0B" : "#1E336B")
                border.width: severity === 2 ? 2 : 1

                ColumnLayout {
                    id: rowCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 7
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            text: title
                            color: "#F8FAFC"
                            font.pixelSize: 12
                            font.bold: isUnread
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }

                        Label {
                            text: panel.categoryLabelFor(category)
                            color: category === 2 ? "#FCA5A5" : "#38BDF8"
                            font.pixelSize: 10
                        }

                        Label {
                            text: Qt.formatDateTime(timestamp, "HH:mm")
                            color: "#64748B"
                            font.pixelSize: 10
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: (toastSummary.length > 0 ? toastSummary : description)
                              + " • " + panel.deviceLabelFor(deviceId)
                        color: "#CBD5E1"
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: relatedAction > 0
                            implicitHeight: 22
                            text: "Aç"
                            onClicked: {
                                if (panel.controller) {
                                    panel.controller.activateNotificationAction(relatedAction, actionTarget)
                                }
                            }
                        }

                        Button {
                            implicitHeight: 22
                            text: isUnread ? "Okundu" : "Okunmadı"
                            onClicked: {
                                if (panel.controller) {
                                    panel.controller.toggleNotificationRead(eventId)
                                }
                            }
                        }

                        Button {
                            // Security events (category === 2) are NEVER deletable from normal panel
                            visible: category !== 2
                            implicitHeight: 22
                            text: "Sil"
                            onClicked: {
                                if (panel.controller) {
                                    panel.controller.deleteNormalNotification(eventId)
                                }
                            }
                        }
                    }
                }
            }
        }

        // Bottom normal-only clear action (NEVER touches security_events.json)
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Button {
                text: "Normal Geçmişi Temizle"
                implicitHeight: 26
                onClicked: {
                    if (panel.controller) {
                        panel.controller.clearNormalNotificationHistory()
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }
    }
}

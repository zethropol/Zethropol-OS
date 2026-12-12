import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "Bildirim Merkezi"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 60 : 880, 880)
    height: Math.min(parent ? parent.height - 60 : 620, 620)
    padding: 18

    property var controller: null

    signal exportRequested(bool securityOnly)

    background: Rectangle {
        color: "#0b132b"
        border.color: "#1c2541"
        border.width: 1
        radius: 12
    }

    header: Rectangle {
        color: "#111b38"
        implicitHeight: 56
        radius: 12

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 12

            Label {
                text: "Bildirim Merkezi"
                color: "#e6f1ff"
                font.pixelSize: 16
                font.bold: true
            }

            Rectangle {
                visible: root.controller !== null && root.controller.unreadNotificationCount > 0
                color: "#1f6feb"
                radius: 10
                implicitWidth: unreadLbl.implicitWidth + 14
                implicitHeight: 22
                Label {
                    id: unreadLbl
                    anchors.centerIn: parent
                    text: root.controller ? (root.controller.unreadNotificationCount + " okunmamış") : ""
                    color: "#ffffff"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            Rectangle {
                visible: root.controller !== null && root.controller.hasCriticalNotifications
                color: "#b91c1c"
                radius: 10
                implicitWidth: critLbl.implicitWidth + 14
                implicitHeight: 22
                Label {
                    id: critLbl
                    anchors.centerIn: parent
                    text: root.controller ? (root.controller.criticalNotificationCount + " kritik") : ""
                    color: "#ffffff"
                    font.pixelSize: 11
                    font.bold: true
                }
            }

            Item { Layout.fillWidth: true }

            ComboBox {
                id: profileCombo
                model: ["normal", "silent", "do_not_disturb", "auto"]
                currentIndex: {
                    if (!root.controller) return 0
                    if (!root.controller.isManualNotificationProfile) return 3
                    var idx = model.indexOf(root.controller.activeNotificationProfile)
                    return idx >= 0 ? idx : 0
                }
                onActivated: {
                    if (root.controller) {
                        root.controller.setNotificationProfile(currentText)
                    }
                }
            }

            Button {
                text: "Kapat"
                onClicked: root.close()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Filter bar
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            CheckBox {
                id: securityOnlyCheck
                text: "Güvenlik Günlüğü"
                onToggled: {
                    if (root.controller && root.controller.notificationModel) {
                        root.controller.notificationModel.securityOnly = checked
                    }
                }
            }

            CheckBox {
                id: unreadOnlyCheck
                text: "Yalnızca okunmamış"
                onToggled: {
                    if (root.controller && root.controller.notificationModel) {
                        root.controller.notificationModel.unreadOnly = checked
                    }
                }
            }

            ComboBox {
                id: categoryCombo
                model: ["Tüm Kategoriler", "Cihaz", "Dosya Aktarımı", "Güvenlik", "Uygulamalar", "Sistem"]
                onActivated: {
                    if (root.controller && root.controller.notificationModel) {
                        root.controller.notificationModel.categoryFilter = currentIndex - 1
                    }
                }
            }

            ComboBox {
                id: severityCombo
                model: ["Tüm Önemler", "Uyarı+", "Yalnızca Kritik"]
                onActivated: {
                    if (root.controller && root.controller.notificationModel) {
                        root.controller.notificationModel.minimumSeverityFilter = currentIndex
                    }
                }
            }

            TextField {
                id: deviceFilterField
                Layout.fillWidth: true
                placeholderText: "Cihaz kimliği filtresi..."
                onTextChanged: {
                    if (root.controller && root.controller.notificationModel) {
                        root.controller.notificationModel.deviceFilter = text.trim()
                    }
                }
            }
        }

        // Notification list
        ListView {
            id: notificationList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: root.controller ? root.controller.notificationModel : null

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

                width: notificationList.width
                implicitHeight: itemCol.implicitHeight + 20
                radius: 8
                color: isUnread ? "#162447" : "#0f172a"
                border.color: severity === 2 ? "#ef4444" : (severity === 1 ? "#f59e0b" : "#1f3460")
                border.width: severity === 2 ? 2 : 1

                ColumnLayout {
                    id: itemCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: title
                            color: "#f8fafc"
                            font.bold: isUnread
                            font.pixelSize: 13
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }

                        Label {
                            text: deviceId.length > 0 ? deviceId : "Sistem"
                            color: "#94a3b8"
                            font.pixelSize: 11
                        }

                        Label {
                            text: Qt.formatDateTime(timestamp, "dd.MM HH:mm:ss")
                            color: "#64748b"
                            font.pixelSize: 11
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: toastSummary.length > 0 ? toastSummary : description
                        color: "#cbd5e1"
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: relatedAction > 0
                            text: "İlgili Ekrana Git"
                            onClicked: {
                                if (root.controller) {
                                    root.controller.activateNotificationAction(relatedAction, actionTarget)
                                }
                            }
                        }

                        Button {
                            visible: isUnread
                            text: "Okundu"
                            onClicked: {
                                if (root.controller) {
                                    root.controller.markNotificationRead(eventId)
                                }
                            }
                        }

                        Button {
                            // Security events (category === 2) cannot be deleted from normal list
                            visible: category !== 2
                            text: "Sil"
                            onClicked: {
                                if (root.controller) {
                                    root.controller.deleteNormalNotification(eventId)
                                }
                            }
                        }
                    }
                }
            }
        }

        // Bottom actions
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Button {
                text: "Normal Geçmişi Temizle"
                enabled: !securityOnlyCheck.checked
                onClicked: {
                    if (root.controller) {
                        root.controller.clearNormalNotificationHistory()
                    }
                }
            }

            Button {
                text: "Tümünü Okundu İşaretle"
                onClicked: {
                    if (root.controller) {
                        root.controller.markAllNormalNotificationsRead()
                    }
                }
            }

            Item { Layout.fillWidth: true }

            Button {
                text: securityOnlyCheck.checked ? "Güvenlik Günlüğünü Dışa Aktar" : "Geçmişi Dışa Aktar"
                onClicked: root.exportRequested(securityOnlyCheck.checked)
            }
        }
    }
}

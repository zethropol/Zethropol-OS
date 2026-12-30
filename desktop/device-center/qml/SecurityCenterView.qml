import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "securityCenterView"

    property var controller: null
    property int activeTab: 0 // 0=Güvenilir Cihazlar, 1=İzinler, 2=Eşleştirme, 3=Güvenlik Olayları
    property var deviceSummaries: []
    property string feedbackMessage: ""
    property string feedbackTone: "info" // "info" | "warning" | "error"

    // Pending confirmation state
    property string pendingActionType: "" // "permission" | "revoke_trust"
    property string pendingDeviceId: ""
    property string pendingDeviceName: ""
    property string pendingCapability: ""
    property bool pendingGrant: false

    signal openPairingRequested()

    function refreshSummaries() {
        if (!controller) {
            deviceSummaries = []
            return
        }
        deviceSummaries = controller.securityDeviceSummaries()
    }

    function requestPermissionChange(deviceId, deviceName, capability, grant) {
        pendingActionType = "permission"
        pendingDeviceId = deviceId
        pendingDeviceName = deviceName
        pendingCapability = capability
        pendingGrant = grant
        confirmDialog.open()
    }

    function requestRevokeTrust(deviceId, deviceName) {
        pendingActionType = "revoke_trust"
        pendingDeviceId = deviceId
        pendingDeviceName = deviceName
        pendingCapability = ""
        pendingGrant = false
        confirmDialog.open()
    }

    function executeConfirmedAction() {
        if (!controller) return
        var res = ({})
        if (pendingActionType === "permission") {
            res = controller.setDevicePermissionConfirmed(
                        pendingDeviceId, pendingCapability, pendingGrant, true)
        } else if (pendingActionType === "revoke_trust") {
            res = controller.revokeDeviceTrustConfirmed(pendingDeviceId, true)
        } else {
            return
        }

        if (!res.ok) {
            feedbackTone = "error"
            feedbackMessage = res.error || "Güvenlik işlemi başarısız oldu."
        } else if (res.noOp) {
            feedbackTone = "info"
            feedbackMessage = "İzin zaten istenen durumdaydı; değişiklik yapılmadı."
        } else if (!res.auditRecorded) {
            // Explicitly distinguish ok=true with auditRecorded=false (NEVER show as full audited success!)
            feedbackTone = "warning"
            feedbackMessage = "İşlem uygulandı ancak güvenlik denetim kaydı diske yazılamadı: "
                              + (res.auditWarning || "Bilinmeyen depolama hatası")
        } else {
            feedbackTone = "info"
            feedbackMessage = pendingActionType === "revoke_trust"
                              ? "Cihaz güveni iptal edildi ve denetim kaydı oluşturuldu."
                              : "İzin değişikliği uygulandı ve güvenlik günlüğüne kaydedildi."
        }
        refreshSummaries()
    }

    Component.onCompleted: refreshSummaries()
    onControllerChanged: refreshSummaries()

    Connections {
        target: root.controller
        function onStateChanged() { root.refreshSummaries() }
        function onPairingStateChanged() { root.refreshSummaries() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Sub-navigation bar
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
                    text: "Güvenlik Merkezi"
                    color: "#EAF2FF"
                    font.pixelSize: 14
                    font.bold: true
                }

                Item { Layout.preferredWidth: 8 }

                ZethropolButton {
                    text: "Güvenilir Cihazlar"
                    tone: root.activeTab === 0 ? "primary" : "secondary"
                    implicitHeight: 28
                    onClicked: root.activeTab = 0
                }
                ZethropolButton {
                    text: "İzin Yönetimi"
                    tone: root.activeTab === 1 ? "primary" : "secondary"
                    implicitHeight: 28
                    onClicked: root.activeTab = 1
                }
                ZethropolButton {
                    text: "Eşleştirme & Onaylar"
                    tone: root.activeTab === 2 ? "primary" : "secondary"
                    implicitHeight: 28
                    onClicked: root.activeTab = 2
                }
                ZethropolButton {
                    text: "Güvenlik Olayları"
                    tone: root.activeTab === 3 ? "primary" : "secondary"
                    implicitHeight: 28
                    onClicked: root.activeTab = 3
                }

                Item { Layout.fillWidth: true }
            }
        }

        // Audit & operation feedback banner
        Rectangle {
            objectName: "securityFeedbackBanner"
            visible: root.feedbackMessage.length > 0
            Layout.fillWidth: true
            implicitHeight: fbLbl.implicitHeight + 14
            radius: 8
            color: root.feedbackTone === "error"
                   ? "#3B1219"
                   : (root.feedbackTone === "warning" ? "#2B1E0A" : "#0F2942")
            border.color: root.feedbackTone === "error"
                          ? "#EF4444"
                          : (root.feedbackTone === "warning" ? "#F59E0B" : "#38BDF8")
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 7
                spacing: 8

                Label {
                    id: fbLbl
                    Layout.fillWidth: true
                    text: root.feedbackMessage
                    color: "#F8FAFC"
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }
                Button {
                    text: "×"
                    implicitWidth: 24
                    implicitHeight: 24
                    onClicked: root.feedbackMessage = ""
                }
            }
        }

        // Main tab content container
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#080E29"
            border.color: "#2A448A"
            border.width: 1

            // Tab 0: Trusted Devices
            ListView {
                visible: root.activeTab === 0
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 8
                model: root.deviceSummaries

                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    implicitHeight: 64
                    radius: 10
                    color: "#0E1A3D"
                    border.color: modelData.isTrusted ? "#00E5FF" : (modelData.isRevoked ? "#EF4444" : "#334155")
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 12

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: modelData.displayName
                                color: "#EAF2FF"
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Label {
                                text: "Durum: " + modelData.trustState
                                      + (modelData.hasVerifiedFingerprint ? " • Doğrulanmış parmak izi" : "")
                                color: "#94A3B8"
                                font.pixelSize: 11
                            }
                        }

                        ZethropolButton {
                            visible: modelData.isTrusted
                            text: "Güveni İptal Et"
                            tone: "danger"
                            implicitHeight: 30
                            onClicked: root.requestRevokeTrust(modelData.deviceId, modelData.displayName)
                        }

                        Label {
                            visible: modelData.isRevoked
                            text: "İptal Edildi (Yeniden eşleştirme gerekir)"
                            color: "#FCA5A5"
                            font.pixelSize: 11
                        }
                    }
                }
            }

            // Tab 1: Permission Management
            ListView {
                visible: root.activeTab === 1
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 8
                model: root.deviceSummaries

                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    implicitHeight: 74
                    radius: 10
                    color: "#0E1A3D"
                    border.color: "#1E336B"
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        ColumnLayout {
                            Layout.preferredWidth: 180
                            spacing: 2
                            Label {
                                text: modelData.displayName
                                color: "#EAF2FF"
                                font.pixelSize: 13
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Label {
                                text: modelData.isTrusted ? "Güvenilir" : "İzin verilemez (" + modelData.trustState + ")"
                                color: modelData.isTrusted ? "#4ADE80" : "#F59E0B"
                                font.pixelSize: 10
                            }
                        }

                        Button {
                            enabled: modelData.isTrusted
                            text: modelData.permNotifications ? "Bildirimler: Açık" : "Bildirimler: Kapalı"
                            onClicked: root.requestPermissionChange(
                                           modelData.deviceId, modelData.displayName,
                                           "notifications", !modelData.permNotifications)
                        }

                        Button {
                            enabled: modelData.isTrusted
                            text: modelData.permFileTransfer ? "Aktarım: Açık" : "Aktarım: Kapalı"
                            onClicked: root.requestPermissionChange(
                                           modelData.deviceId, modelData.displayName,
                                           "file_transfer", !modelData.permFileTransfer)
                        }

                        Button {
                            enabled: modelData.isTrusted
                            text: modelData.permClipboardSync ? "Pano: Açık" : "Pano: Kapalı"
                            onClicked: root.requestPermissionChange(
                                           modelData.deviceId, modelData.displayName,
                                           "clipboard_sync", !modelData.permClipboardSync)
                        }

                        Button {
                            enabled: modelData.isTrusted
                            text: modelData.permDeviceInfo ? "Cihaz Bilgisi: Açık" : "Cihaz Bilgisi: Kapalı"
                            onClicked: root.requestPermissionChange(
                                           modelData.deviceId, modelData.displayName,
                                           "device_info", !modelData.permDeviceInfo)
                        }

                        Button {
                            enabled: modelData.isTrusted
                            text: modelData.permAppManagement ? "Uygulamalar: Açık" : "Uygulamalar: Kapalı"
                            onClicked: root.requestPermissionChange(
                                           modelData.deviceId, modelData.displayName,
                                           "app_management", !modelData.permAppManagement)
                        }

                        Button {
                            enabled: modelData.isTrusted
                            text: modelData.permRemoteControl ? "Uzaktan Kontrol: Açık" : "Uzaktan Kontrol: Kapalı"
                            onClicked: root.requestPermissionChange(
                                           modelData.deviceId, modelData.displayName,
                                           "remote_control", !modelData.permRemoteControl)
                        }

                        Item { Layout.fillWidth: true }
                    }
                }
            }

            // Tab 2: Pairing & Approvals (uses existing PairingManager / PairingDialog)
            ColumnLayout {
                visible: root.activeTab === 2
                anchors.fill: parent
                anchors.margins: 18
                spacing: 12

                Label {
                    text: "Cihaz Eşleştirme ve SAS Doğrulaması"
                    color: "#EAF2FF"
                    font.pixelSize: 15
                    font.bold: true
                }

                Label {
                    Layout.fillWidth: true
                    text: "Mevcut QR, Yerel Ağ (LAN) ve Manuel Kod eşleştirme akışları X25519 + HKDF-SHA256 + iki taraflı zorunlu 6 haneli SAS doğrulaması kullanır. Manuel Kod yöntemi PAKE değildir; aktif MITM koruması için SAS karşılaştırması zorunludur."
                    color: "#CBD5E1"
                    font.pixelSize: 12
                    wrapMode: Text.Wrap
                }

                ZethropolButton {
                    text: "Eşleştirme Sihirbazını Aç (QR / LAN / Manuel Kod)"
                    tone: "primary"
                    onClicked: root.openPairingRequested()
                }

                Item { Layout.fillHeight: true }
            }

            // Tab 3: Security Events (isolated security_events.json via securityEventsModel)
            ListView {
                visible: root.activeTab === 3
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 8
                model: root.controller ? root.controller.securityEventsModel : null

                delegate: Rectangle {
                    required property string eventId
                    required property string deviceId
                    required property string sourceModule
                    required property int severity
                    required property var timestamp
                    required property string title
                    required property string description

                    width: ListView.view.width
                    implicitHeight: 60
                    radius: 8
                    color: "#0E1A3D"
                    border.color: severity === 2 ? "#EF4444" : (severity === 1 ? "#F59E0B" : "#1E336B")
                    border.width: severity === 2 ? 2 : 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: title
                                color: "#F8FAFC"
                                font.pixelSize: 12
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Label {
                                text: (deviceId.length > 0 ? deviceId : "Sistem")
                                      + " • " + Qt.formatDateTime(timestamp, "dd.MM HH:mm:ss")
                                color: "#94A3B8"
                                font.pixelSize: 10
                            }
                        }

                        Button {
                            text: "Ayrıntı"
                            implicitHeight: 26
                            onClicked: {
                                detailDialog.eventId = eventId
                                detailDialog.eventTitle = title
                                detailDialog.eventDescription = description
                                detailDialog.eventDeviceId = deviceId
                                detailDialog.eventSourceModule = sourceModule
                                detailDialog.eventSeverity = severity
                                detailDialog.eventTimestamp = timestamp
                                detailDialog.open()
                            }
                        }
                    }
                }
            }
        }
    }

    // Explicit user confirmation dialog for permission change / trust revocation
    Dialog {
        id: confirmDialog
        objectName: "securityActionConfirmDialog"
        title: "Güvenlik İşlemi Onayı"
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 440
        padding: 16

        background: Rectangle {
            color: "#0B132B"
            border.color: "#2A448A"
            border.width: 1
            radius: 12
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: root.pendingActionType === "revoke_trust"
                      ? (root.pendingDeviceName + " cihazının güven ilişkisi, tüm izinleri ve doğrulanmış parmak izi kalıcı olarak iptal edilecek. Devam edilsin mi?")
                      : (root.pendingDeviceName + " cihazı için '" + root.pendingCapability + "' iznini " + (root.pendingGrant ? "vermek" : "iptal etmek") + " istiyor musunuz?")
                color: "#EAF2FF"
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                Button {
                    text: "İptal"
                    onClicked: confirmDialog.close()
                }
                Button {
                    text: "Onayla"
                    onClicked: {
                        confirmDialog.close()
                        root.executeConfirmedAction()
                    }
                }
            }
        }
    }

    SecurityEventDetailDialog {
        id: detailDialog
    }
}

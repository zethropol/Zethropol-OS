import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: pairingDialog
    objectName: "pairingDialog"
    title: "Cihaz Ekle ve Güvenli Eşleştirme"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(620, parent ? parent.width - 40 : 620)
    height: Math.min(480, parent ? parent.height - 40 : 480)
    padding: 16

    required property var controller
    property string activeTab: "select" // "select" | "qr" | "lan" | "manual" | "confirm"
    readonly property var session: controller ? controller.activePairingSession : ({})

    background: Rectangle {
        radius: 14
        color: "#080E29"
        border.width: 1
        border.color: "#2A448A"
    }

    header: Rectangle {
        implicitHeight: 46
        color: "#0E173D"
        radius: 14
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 12
            Text {
                text: pairingDialog.title
                textFormat: Text.PlainText
                color: "#EAF2FF"
                font.pixelSize: 15
                font.bold: true
                Layout.fillWidth: true
            }
            ZethropolButton {
                text: "Kapat"
                implicitHeight: 28
                onClicked: pairingDialog.close()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Stage 2.4.9: Accurate Android Agent Stage 1.5 pairing notice
        Rectangle {
            objectName: "androidAgentRequirementBanner"
            Layout.fillWidth: true
            implicitHeight: agentNoteLbl.implicitHeight + 14
            radius: 8
            color: "#0E173D"
            border.color: "#00E5FF"
            border.width: 1

            Label {
                id: agentNoteLbl
                objectName: "androidAgentRequirementLabel"
                anchors.fill: parent
                anchors.margins: 7
                text: "Bilgi: Zethropol Android Agent QR tabanlı eşleştirmeyi destekler (TLS 1.3, SHA-256 sertifika pinleme, P-256 kimlik imzaları, 6 haneli SAS karşılaştırması ve iki taraflı kullanıcı onayı). KDE Connect üzerinden onaylı uç nokta bağlama ('Cihazı Bağla (Onaylı)') bundan bağımsız bir akıştır."
                color: "#C6D8F0"
                font.pixelSize: 11
                wrapMode: Text.Wrap
            }
        }

        // Method selector bar (3 equal pairing methods)
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ZethropolButton {
                objectName: "pairMethodQrBtn"
                text: "1. QR Kodu"
                tone: pairingDialog.activeTab === "qr" ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: {
                    pairingDialog.activeTab = "qr"
                    if (pairingDialog.controller) {
                        pairingDialog.controller.startQrPairing("kdeconnect")
                    }
                }
            }
            ZethropolButton {
                objectName: "pairMethodLanBtn"
                text: "2. Yerel Ağ"
                tone: pairingDialog.activeTab === "lan" ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: {
                    pairingDialog.activeTab = "lan"
                    if (pairingDialog.controller) {
                        pairingDialog.controller.discoverAll()
                    }
                }
            }
            ZethropolButton {
                objectName: "pairMethodManualBtn"
                text: "3. Manuel Kod"
                tone: pairingDialog.activeTab === "manual" ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: {
                    pairingDialog.activeTab = "manual"
                    if (pairingDialog.controller) {
                        pairingDialog.controller.startManualCodePairing("Yeni Cihaz", "kdeconnect")
                    }
                }
            }
        }

        // Content stack
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "#050818"
            border.width: 1
            border.color: "#2A448A"
            clip: true

            // Initial method selection hint
            ColumnLayout {
                anchors.centerIn: parent
                visible: pairingDialog.activeTab === "select"
                spacing: 8
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Eşleştirme Yöntemi Seçin"
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 15
                    font.bold: true
                }
                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: "Tüm yöntemlerde karşılıklı kimlik doğrulama ve iki tarafın açık onayı zorunludur."
                    textFormat: Text.PlainText
                    color: "#C6D8F0"
                    font.pixelSize: 12
                }
            }

            // 1. QR Code view
            ColumnLayout {
                id: qrViewRoot
                anchors.fill: parent
                anchors.margins: 14
                visible: pairingDialog.activeTab === "qr"
                spacing: 10

                property int remainingSeconds: 0
                property bool invitationExpired: false
                property string copyFeedbackText: ""

                function refreshExpiryState() {
                    var exp = (pairingDialog.session && pairingDialog.session.expiresAtEpoch)
                              ? Number(pairingDialog.session.expiresAtEpoch) : 0;
                    if (exp <= 0) {
                        remainingSeconds = 0;
                        invitationExpired = Boolean(pairingDialog.session && pairingDialog.session.isExpired);
                        return;
                    }
                    var nowSec = Math.floor(Date.now() / 1000);
                    var diff = exp - nowSec;
                    remainingSeconds = diff > 0 ? diff : 0;
                    invitationExpired = (diff <= 0) || Boolean(pairingDialog.session && pairingDialog.session.isExpired);
                }

                onVisibleChanged: {
                    if (visible) {
                        refreshExpiryState();
                    }
                }

                Connections {
                    target: pairingDialog
                    function onSessionChanged() {
                        qrViewRoot.copyFeedbackText = "";
                        qrViewRoot.refreshExpiryState();
                        if (pairingDialog.opened && pairingDialog.activeTab === "qr"
                            && pairingDialog.session && pairingDialog.session.mutualAuthVerified
                            && pairingDialog.session.sasCode && pairingDialog.session.sasCode.length === 6) {
                            pairingDialog.activeTab = "confirm";
                        }
                    }
                }

                Timer {
                    interval: 1000
                    repeat: true
                    running: pairingDialog.opened && pairingDialog.activeTab === "qr" && Boolean(pairingDialog.session && pairingDialog.session.qrPayload)
                    onTriggered: qrViewRoot.refreshExpiryState()
                }

                Timer {
                    id: copyFeedbackTimer
                    interval: 3000
                    repeat: false
                    onTriggered: qrViewRoot.copyFeedbackText = ""
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        text: qrViewRoot.invitationExpired
                              ? "QR Davet Süresi Doldu (Geçersiz)"
                              : ("Geçici QR Eşleştirme Oturumu (" + (qrViewRoot.remainingSeconds > 0 ? (qrViewRoot.remainingSeconds + " sn kaldı") : "120 sn süre sınırlı") + ")")
                        textFormat: Text.PlainText
                        color: qrViewRoot.invitationExpired ? "#FCA5A5" : "#00E5FF"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: "Güvenlik uyarısı: Bu davet bağlantısı tek kullanımlık ve süre sınırlı (120 sn) hassas oturum bilgisi içerir. Yalnızca kendi cihazınızda kullanın; QR ve metin bağlantısı aynı oturuma aittir."
                    textFormat: Text.PlainText
                    color: "#C6D8F0"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        objectName: "qrCodeFrame"
                        implicitWidth: 168
                        implicitHeight: 168
                        radius: 8
                        color: (!qrViewRoot.invitationExpired && qrCodeImage.status === Image.Ready && qrCodeImage.source.toString() !== "") ? "#FFFFFF" : "#0E173D"
                        border.width: 1
                        border.color: qrViewRoot.invitationExpired ? "#EF4444" : "#2A448A"

                        Image {
                            id: qrCodeImage
                            objectName: "qrCodeImage"
                            anchors.fill: parent
                            anchors.margins: 6
                            cache: false
                            smooth: false
                            fillMode: Image.PreserveAspectFit
                            source: (!qrViewRoot.invitationExpired && pairingDialog.controller && pairingDialog.session && pairingDialog.session.qrPayload)
                                    ? pairingDialog.controller.qrCodeImageSource(pairingDialog.session.qrPayload)
                                    : ""
                            visible: !qrViewRoot.invitationExpired && status === Image.Ready && source.toString() !== ""
                        }

                        Label {
                            objectName: "qrCodeErrorLabel"
                            anchors.fill: parent
                            anchors.margins: 10
                            visible: !qrCodeImage.visible
                            text: qrViewRoot.invitationExpired
                                  ? "Davet süresi doldu.\nYeni davet oluşturun."
                                  : ((!pairingDialog.controller || !pairingDialog.controller.qrCodeAvailable)
                                     ? "QR üretim kütüphanesi kullanılamıyor."
                                     : ((pairingDialog.session && pairingDialog.session.qrPayload)
                                        ? "QR görseli oluşturulamadı."
                                        : "Geçerli QR oturumu bekleniyor..."))
                            color: qrViewRoot.invitationExpired ? "#FCA5A5" : "#FDE68A"
                            font.pixelSize: 11
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            wrapMode: Text.Wrap
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        implicitHeight: 168
                        radius: 8
                        color: "#0E173D"
                        border.width: 1
                        border.color: qrViewRoot.invitationExpired ? "#EF4444" : "#2A448A"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 6

                            Text {
                                text: qrViewRoot.invitationExpired
                                      ? "Davet Bağlantısı (Süresi Doldu - Geçersiz):"
                                      : "Davet Bağlantısı (Seçilebilir):"
                                textFormat: Text.PlainText
                                color: qrViewRoot.invitationExpired ? "#FCA5A5" : "#93C5FD"
                                font.pixelSize: 10
                                font.bold: true
                            }

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true

                                TextEdit {
                                    id: qrPayloadTextEdit
                                    objectName: "qrInvitationLinkField"
                                    width: parent.width
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.WrapAnywhere
                                    color: qrViewRoot.invitationExpired ? "#94A3B8" : "#E2E8F0"
                                    selectionColor: "#0284C7"
                                    selectedTextColor: "#FFFFFF"
                                    font.family: "monospace"
                                    font.pixelSize: 10
                                    text: (pairingDialog.session && pairingDialog.session.qrPayload)
                                          ? pairingDialog.session.qrPayload
                                          : ""
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                ZethropolButton {
                                    objectName: "copyQrLinkButton"
                                    text: "Bağlantıyı Kopyala"
                                    enabled: !qrViewRoot.invitationExpired && Boolean(pairingDialog.session && pairingDialog.session.qrPayload)
                                    onClicked: {
                                        if (pairingDialog.controller && pairingDialog.controller.copyActiveQrInvitationToClipboard()) {
                                            qrViewRoot.copyFeedbackText = "Bağlantı panoya kopyalandı.";
                                            copyFeedbackTimer.restart();
                                        } else {
                                            qrViewRoot.copyFeedbackText = "Bağlantı kopyalanamadı (süresi dolmuş olabilir).";
                                            copyFeedbackTimer.restart();
                                        }
                                    }
                                }

                                ZethropolButton {
                                    objectName: "regenerateQrInvitationButton"
                                    text: "Yeni Davet Oluştur"
                                    visible: qrViewRoot.invitationExpired
                                    tone: "primary"
                                    onClicked: {
                                        if (pairingDialog.controller) {
                                            var tr = (pairingDialog.session && pairingDialog.session.transport)
                                                     ? pairingDialog.session.transport : "kdeconnect";
                                            pairingDialog.controller.startQrPairing(tr);
                                        }
                                    }
                                }

                                Text {
                                    objectName: "copyQrLinkFeedback"
                                    Layout.fillWidth: true
                                    visible: qrViewRoot.copyFeedbackText.length > 0
                                    text: qrViewRoot.copyFeedbackText
                                    textFormat: Text.PlainText
                                    color: "#86EFAC"
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    spacing: 8
                    ZethropolButton {
                        text: "Onay Ekranına Geç"
                        tone: "primary"
                        enabled: !qrViewRoot.invitationExpired && Boolean(pairingDialog.session.sessionId)
                        onClicked: pairingDialog.activeTab = "confirm"
                    }
                }
                Item { Layout.fillHeight: true }
            }

            // 2. Local Network discovery view
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                visible: pairingDialog.activeTab === "lan"
                spacing: 8

                Text {
                    text: "Yerel Ağda Keşfedilen Eşleştirilmemiş Uç Noktalar"
                    textFormat: Text.PlainText
                    color: "#00E5FF"
                    font.pixelSize: 13
                    font.bold: true
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: pairingDialog.controller ? pairingDialog.controller.unmatchedEndpoints : []
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 52
                        radius: 8
                        color: "#0E173D"
                        border.width: 1
                        border.color: "#2A448A"
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    text: modelData.displayName + " (" + modelData.transport + ")"
                                    textFormat: Text.PlainText
                                    color: "#EAF2FF"
                                    font.pixelSize: 12
                                    font.bold: true
                                }
                                Text {
                                    text: "Kimlik: " + modelData.transportDeviceId + " • Durum: Güvenilir Değil"
                                    textFormat: Text.PlainText
                                    color: "#C6D8F0"
                                    font.pixelSize: 10
                                }
                            }
                            ZethropolButton {
                                text: "Eşleştir"
                                tone: "primary"
                                implicitHeight: 28
                                onClicked: {
                                    if (pairingDialog.controller) {
                                        pairingDialog.controller.startLanPairing(
                                            modelData.transport,
                                            modelData.transportDeviceId,
                                            modelData.displayName,
                                            modelData.endpointLabel)
                                        pairingDialog.activeTab = "confirm"
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // 3. Manual Connection Code view
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                visible: pairingDialog.activeTab === "manual"
                spacing: 10

                Text {
                    text: "Geçici Manuel Eşleştirme Kodu"
                    textFormat: Text.PlainText
                    color: "#00E5FF"
                    font.pixelSize: 13
                    font.bold: true
                }
                Text {
                    text: pairingDialog.session.manualCode ? ("Kod: " + pairingDialog.session.manualCode) : "Kod üretiliyor..."
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 20
                    font.bold: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    TextField {
                        id: manualCodeInput
                        Layout.fillWidth: true
                        placeholderText: "Karşı cihazdaki kodu girin (XXXX-XXXX)"
                        color: "#EAF2FF"
                        background: Rectangle {
                            radius: 8
                            color: "#0E173D"
                            border.width: 1
                            border.color: "#2A448A"
                        }
                    }
                    ZethropolButton {
                        text: "Doğrula"
                        tone: "primary"
                        enabled: Boolean(pairingDialog.session.sessionId) && manualCodeInput.text.length > 0
                        onClicked: {
                            if (pairingDialog.controller
                                && pairingDialog.controller.verifyManualPairingCode(
                                    pairingDialog.session.sessionId, manualCodeInput.text)) {
                                pairingDialog.activeTab = "confirm"
                            }
                        }
                    }
                }
                Text {
                    text: "Hatalı deneme: " + (pairingDialog.session.failedAttempts || 0)
                          + " / " + (pairingDialog.session.maxFailedAttempts || 5)
                    textFormat: Text.PlainText
                    color: "#C6D8F0"
                    font.pixelSize: 11
                }
                Item { Layout.fillHeight: true }
            }

            // Mutual confirmation & SAS verification screen
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                visible: pairingDialog.activeTab === "confirm"
                spacing: 10

                property bool hasVerifiedSas: Boolean(
                    pairingDialog.session
                    && pairingDialog.session.mutualAuthVerified
                    && pairingDialog.session.sasCode
                    && pairingDialog.session.sasCode.length === 6
                    && !pairingDialog.session.cancelled
                    && !pairingDialog.session.completed
                    && !pairingDialog.session.isExpired
                    && !pairingDialog.session.disconnected)

                Text {
                    text: "Karşılıklı Kimlik Doğrulama ve SAS Onayı"
                    textFormat: Text.PlainText
                    color: "#00E5FF"
                    font.pixelSize: 14
                    font.bold: true
                }
                Text {
                    text: "Cihaz: " + (pairingDialog.session.peerDisplayName || "Bilinmiyor")
                          + " • Taşıma: " + (pairingDialog.session.transport || "-")
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 12
                }

                // 6-digit SAS verification card (shown ONLY after cryptographic verification succeeds)
                Rectangle {
                    objectName: "sasVerificationCard"
                    Layout.fillWidth: true
                    visible: parent.hasVerifiedSas
                    implicitHeight: sasCardCol.implicitHeight + 20
                    radius: 10
                    color: "#0E173D"
                    border.width: 1.5
                    border.color: "#00E5FF"

                    ColumnLayout {
                        id: sasCardCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "6 Haneli SAS Güvenlik Kodu"
                            textFormat: Text.PlainText
                            color: "#93C5FD"
                            font.pixelSize: 11
                            font.bold: true
                        }
                        Text {
                            objectName: "sasCodeDisplay"
                            Layout.alignment: Qt.AlignHCenter
                            text: pairingDialog.session.sasCode || ""
                            textFormat: Text.PlainText
                            color: "#00E5FF"
                            font.family: "monospace"
                            font.pixelSize: 34
                            font.bold: true
                            font.letterSpacing: 6
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: "Bu kodu Android Agent ekranındaki 6 haneli kodla karşılaştırın. Yalnızca her iki ekrandaki kod birebir eşleşiyorsa onaylayın."
                            textFormat: Text.PlainText
                            color: "#C6D8F0"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Status banner for waiting / completed / disconnected / expired / cancelled
                Rectangle {
                    objectName: "pairingStatusBanner"
                    Layout.fillWidth: true
                    implicitHeight: statusBannerText.implicitHeight + 16
                    radius: 8
                    color: "#0E173D"
                    border.width: 1
                    border.color: pairingDialog.session.completed
                                  ? "#22C55E"
                                  : ((pairingDialog.session.cancelled || pairingDialog.session.disconnected || pairingDialog.session.isExpired)
                                     ? "#EF4444" : "#2A448A")

                    Text {
                        id: statusBannerText
                        anchors.fill: parent
                        anchors.margins: 8
                        text: pairingDialog.session.completed
                              ? "Eşleştirme tamamlandı ve cihaz Güvenilir (Trusted) olarak kaydedildi."
                              : (pairingDialog.session.cancelled
                                 ? "Eşleştirme iptal edildi veya SAS uyuşmazlığı nedeniyle reddedildi."
                                 : (pairingDialog.session.disconnected
                                    ? "Eşleştirme sırasında cihaz bağlantısı kesildi. Yeni bir QR daveti başlatabilirsiniz."
                                    : (pairingDialog.session.isExpired
                                       ? "Eşleştirme davetinin süresi doldu. Yeni bir QR daveti oluşturun."
                                       : (pairingDialog.session.localConfirmed
                                          ? "Yerel onay gönderildi; Android Agent tarafının onayı bekleniyor..."
                                          : (pairingDialog.session.mutualAuthVerified
                                             ? "Karşılıklı kriptografik doğrulama tamamlandı; kullanıcı SAS onayı bekleniyor."
                                             : "Karşılıklı kriptografik doğrulama bekleniyor...")))))
                        textFormat: Text.PlainText
                        color: pairingDialog.session.completed
                               ? "#86EFAC"
                               : ((pairingDialog.session.cancelled || pairingDialog.session.disconnected || pairingDialog.session.isExpired)
                                  ? "#FCA5A5" : "#C6D8F0")
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }
                }

                RowLayout {
                    spacing: 8
                    ZethropolButton {
                        objectName: "approveSasButton"
                        text: parent.parent.hasVerifiedSas ? "Kodlar eşleşiyor — Onayla" : "Bu Cihazda Onayla"
                        tone: "primary"
                        enabled: Boolean(pairingDialog.session.sessionId)
                                 && Boolean(pairingDialog.session.mutualAuthVerified)
                                 && !pairingDialog.session.localConfirmed
                                 && !pairingDialog.session.cancelled
                                 && !pairingDialog.session.completed
                                 && !pairingDialog.session.isExpired
                                 && !pairingDialog.session.disconnected
                        onClicked: {
                            if (pairingDialog.controller) {
                                pairingDialog.controller.confirmPairingLocal(pairingDialog.session.sessionId)
                            }
                        }
                    }
                    ZethropolButton {
                        objectName: "rejectSasButton"
                        text: parent.parent.hasVerifiedSas ? "Kodlar eşleşmiyor — Reddet" : "Oturumu İptal Et"
                        enabled: Boolean(pairingDialog.session.sessionId) && !pairingDialog.session.completed
                        onClicked: {
                            if (pairingDialog.controller) {
                                if (parent.parent.hasVerifiedSas) {
                                    pairingDialog.controller.rejectPairingLocal(pairingDialog.session.sessionId)
                                } else {
                                    pairingDialog.controller.cancelPairing(pairingDialog.session.sessionId)
                                    pairingDialog.activeTab = "select"
                                }
                            }
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }
    }
}

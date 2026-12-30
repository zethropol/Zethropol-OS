import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "phoneBridgeMainWindow"

    visible: true
    width: 1060
    height: 740
    minimumWidth: 840
    minimumHeight: 580
    title: "Zethropol Phone Bridge — Samsung A04S Pasif Bildirim Köprüsü"
    color: "#050818"

    property var recentEvents: PhoneBridge.recentEvents()
    property var queuedEvents: PhoneBridge.queuedEvents()

    Connections {
        target: PhoneBridge
        function onStateChanged() {
            root.recentEvents = PhoneBridge.recentEvents()
            root.queuedEvents = PhoneBridge.queuedEvents()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + 22
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Rectangle {
                    width: 46
                    height: 46
                    radius: 12
                    color: "#050818"
                    border.width: 1
                    border.color: "#00E5FF"
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: 3
                        source: "qrc:/icons/zethropol-phone-bridge-256.png"
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3

                    RowLayout {
                        spacing: 8
                        Text {
                            text: "Zethropol Phone Bridge"
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 19
                            font.bold: true
                        }
                        Rectangle {
                            radius: 6
                            color: PhoneBridge.paired ? "#11334A" : "#24194A"
                            border.width: 1
                            border.color: PhoneBridge.paired ? "#00E5FF" : "#7C4DFF"
                            implicitWidth: badgeText.implicitWidth + 14
                            implicitHeight: badgeText.implicitHeight + 6

                            Text {
                                id: badgeText
                                objectName: "phoneBridgePairBadge"
                                anchors.centerIn: parent
                                text: PhoneBridge.paired ? "EŞLEŞTİRİLDİ" : "EŞLEŞTİRME BEKLENİYOR"
                                textFormat: Text.PlainText
                                color: PhoneBridge.paired ? "#00E5FF" : "#D6C4FF"
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }

                    Text {
                        objectName: "phoneBridgeSubtitle"
                        text: PhoneBridge.sourceHost + "  ↔  " + PhoneBridge.deviceName
                              + "  •  Cihaz: " + PhoneBridge.deviceCount
                              + "  •  Kuyruk: " + PhoneBridge.queuedCount
                              + "  •  İletilen: " + PhoneBridge.deliveredCount
                              + "  •  Dedup: " + PhoneBridge.dedupCacheSize
                              + "  •  OTP Maske: " + (PhoneBridge.maskSensitiveContent ? "Açık" : "Kapalı")
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }
                }

                ZethropolButton {
                    objectName: "phoneBridgeTestRelayButton"
                    text: "Röle Testi"
                    onClicked: PhoneBridge.runRelayTest()
                }

                ZethropolButton {
                    objectName: "phoneBridgeFlushQueueButton"
                    text: "Kuyruğu İlet (" + PhoneBridge.queuedCount + ")"
                    tone: "primary"
                    enabled: PhoneBridge.queuedCount > 0 && PhoneBridge.paired
                    onClicked: PhoneBridge.flushQueue()
                }
            }
        }

        // Role & Status Banner
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: bannerCol.implicitHeight + 16
            radius: 12
            color: "#0A1030"
            border.width: 1
            border.color: PhoneBridge.relayReachable ? "#00E5FF" : "#1F3370"

            ColumnLayout {
                id: bannerCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 4

                Text {
                    objectName: "phoneBridgeStatusBanner"
                    Layout.fillWidth: true
                    text: PhoneBridge.statusBanner
                    textFormat: Text.PlainText
                    color: "#E6F1FF"
                    font.pixelSize: 13
                    font.bold: true
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: "Çalışma Modeli: Yalnızca pasif bildirim + uzaktan erişim aracı katmanı (mobil veri/Tailscale + yerel KDE Connect). Tam masaüstü kontrolü: "
                          + PhoneBridge.remoteControlHosts.join(" / ")
                    textFormat: Text.PlainText
                    color: "#9BB8E8"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
            }
        }

        // Main two-column workspace
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left column: Pairing, Endpoints & Test Notification
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 460
                Layout.fillHeight: true
                spacing: 12

                // Pairing & Tailscale / LAN Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: pairCol.implicitHeight + 24
                    radius: 12
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"

                    ColumnLayout {
                        id: pairCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text {
                            text: "Eşleştirme ve Ağ Uç Noktaları (Mobil Veri / Tailscale + LAN)"
                            textFormat: Text.PlainText
                            color: "#00E5FF"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        TextField {
                            id: tailscaleInput
                            objectName: "phoneBridgeTailscaleInput"
                            Layout.fillWidth: true
                            text: PhoneBridge.tailscaleEndpoint
                            placeholderText: "Tailscale IP veya MagicDNS (ör. 100.64.0.47:17160 veya a04s.tailnet.ts.net:17160)"
                            color: "#FFFFFF"
                            placeholderTextColor: "#7E98C8"
                            background: Rectangle {
                                radius: 8
                                color: "#050818"
                                border.width: 1
                                border.color: tailscaleInput.activeFocus ? "#00E5FF" : "#1F3370"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            TextField {
                                id: lanInput
                                objectName: "phoneBridgeLanInput"
                                Layout.fillWidth: true
                                text: PhoneBridge.localLanEndpoint
                                placeholderText: "Yerel LAN (ör. 192.168.1.47:1716)"
                                color: "#FFFFFF"
                                placeholderTextColor: "#7E98C8"
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: lanInput.activeFocus ? "#2979FF" : "#1F3370"
                                }
                            }

                            TextField {
                                id: kdeIdInput
                                objectName: "phoneBridgeKdeIdInput"
                                Layout.preferredWidth: 165
                                text: PhoneBridge.kdeConnectDeviceId
                                placeholderText: "KDE Connect ID"
                                color: "#FFFFFF"
                                placeholderTextColor: "#7E98C8"
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: kdeIdInput.activeFocus ? "#7C4DFF" : "#1F3370"
                                }
                            }
                        }

                        TextField {
                            id: webhookInput
                            objectName: "phoneBridgeWebhookInput"
                            Layout.fillWidth: true
                            text: PhoneBridge.webhookEndpoint
                            placeholderText: "İsteğe bağlı mobil veri HTTP/HTTPS webhook (ör. https://ntfy.sh/zethropol-a04s)"
                            color: "#FFFFFF"
                            placeholderTextColor: "#7E98C8"
                            background: Rectangle {
                                radius: 8
                                color: "#050818"
                                border.width: 1
                                border.color: webhookInput.activeFocus ? "#7C4DFF" : "#1F3370"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            ZethropolButton {
                                objectName: "phoneBridgePairButton"
                                text: PhoneBridge.paired ? "Yeniden Eşleştir" : "Eşleştir"
                                tone: "primary"
                                onClicked: PhoneBridge.pairDevice(tailscaleInput.text, lanInput.text, kdeIdInput.text)
                            }

                            ZethropolButton {
                                objectName: "phoneBridgeSaveEndpointsButton"
                                text: "Uç Noktaları Kaydet"
                                onClicked: PhoneBridge.saveTransportConfig(tailscaleInput.text, lanInput.text, "auto", webhookInput.text)
                            }

                            ZethropolButton {
                                objectName: "phoneBridgeUnpairButton"
                                text: "Eşleştirmeyi Kaldır"
                                tone: "danger"
                                enabled: PhoneBridge.paired
                                onClicked: PhoneBridge.unpairDevice()
                            }
                        }

                        Text {
                            objectName: "phoneBridgePairingCodeLabel"
                            text: PhoneBridge.paired
                                  ? ("Eşleştirme Kodu: " + PhoneBridge.pairingCode + "  •  Son Görülme: " + PhoneBridge.lastSeenText)
                                  : "Henüz eşleştirilmedi — mobil veri üzerinden bağlantı için Tailscale uç noktası gereklidir."
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }
                    }
                }

                // Test Notification Composer Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text {
                            text: "Pasif Test Bildirimi Gönder"
                            textFormat: Text.PlainText
                            color: "#00E5FF"
                            font.pixelSize: 13
                            font.bold: true
                        }

                        TextField {
                            id: notifTitleInput
                            objectName: "phoneBridgeNotifTitleInput"
                            Layout.fillWidth: true
                            text: "dev-pc Görev Tamamlandı"
                            placeholderText: "Bildirim başlığı"
                            color: "#FFFFFF"
                            placeholderTextColor: "#7E98C8"
                            background: Rectangle {
                                radius: 8
                                color: "#050818"
                                border.width: 1
                                border.color: notifTitleInput.activeFocus ? "#00E5FF" : "#1F3370"
                            }
                        }

                        TextField {
                            id: notifBodyInput
                            objectName: "phoneBridgeNotifBodyInput"
                            Layout.fillWidth: true
                            text: "Paket derleme ve yerel pacman repo doğrulaması tamamlandı."
                            placeholderText: "Bildirim içeriği"
                            color: "#FFFFFF"
                            placeholderTextColor: "#7E98C8"
                            background: Rectangle {
                                radius: 8
                                color: "#050818"
                                border.width: 1
                                border.color: notifBodyInput.activeFocus ? "#2979FF" : "#1F3370"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            ComboBox {
                                id: categoryBox
                                objectName: "phoneBridgeCategoryBox"
                                Layout.fillWidth: true
                                model: ["system_event", "service_alert", "task_complete", "remote_handoff", "desktop_control", "noise"]
                                currentIndex: 2
                            }

                            ComboBox {
                                id: severityBox
                                objectName: "phoneBridgeSeverityBox"
                                Layout.preferredWidth: 125
                                model: ["low", "normal", "high", "critical"]
                                currentIndex: 1
                            }

                            ZethropolButton {
                                objectName: "phoneBridgeSendNotifButton"
                                text: "Bildirim Gönder"
                                tone: "primary"
                                onClicked: PhoneBridge.sendTestNotification(
                                    notifTitleInput.text,
                                    notifBodyInput.text,
                                    categoryBox.currentText,
                                    severityBox.currentText)
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }
                }
            }

            // Right column: Queue & Recent Event Feed
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredWidth: 500
                Layout.fillHeight: true
                radius: 12
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    Text {
                        text: "Çevrimdışı Kuyruk ve Olay Geçmişi"
                        textFormat: Text.PlainText
                        color: "#00E5FF"
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Text {
                        text: "Bekleyen Çevrimdışı Kuyruk (" + root.queuedEvents.length + ")"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    ListView {
                        id: queueList
                        objectName: "phoneBridgeQueueList"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 150
                        clip: true
                        spacing: 6
                        model: root.queuedEvents

                        delegate: Rectangle {
                            required property var modelData
                            width: queueList.width
                            implicitHeight: qCol.implicitHeight + 12
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: "#7C4DFF"

                            ColumnLayout {
                                id: qCol
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 2

                                Text {
                                    text: "[" + modelData.category + " / " + modelData.severity + "] " + modelData.title
                                    textFormat: Text.PlainText
                                    color: "#FFFFFF"
                                    font.pixelSize: 12
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.statusDetail
                                    textFormat: Text.PlainText
                                    color: "#B8D8FF"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }

                    Text {
                        text: "Son İşlenen Olaylar (" + root.recentEvents.length + ")"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    ListView {
                        id: historyList
                        objectName: "phoneBridgeHistoryList"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: root.recentEvents

                        delegate: Rectangle {
                            required property var modelData
                            width: historyList.width
                            implicitHeight: hCol.implicitHeight + 12
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: modelData.status === "delivered" ? "#00E5FF" : "#1F3370"

                            ColumnLayout {
                                id: hCol
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 2

                                Text {
                                    text: modelData.createdAt + "  •  [" + modelData.status.toUpperCase() + "]  " + modelData.title
                                    textFormat: Text.PlainText
                                    color: modelData.status === "delivered" ? "#00E5FF" : "#E6F1FF"
                                    font.pixelSize: 12
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.body + " — " + modelData.statusDetail
                                    textFormat: Text.PlainText
                                    color: "#9BB8E8"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

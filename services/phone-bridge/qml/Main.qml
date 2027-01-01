import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    objectName: "phoneBridgeMainWindow"

    visible: true
    width: 1060
    height: 740
    minimumWidth: 840
    minimumHeight: 580
    title: "Zethropol Phone Bridge — Samsung A04S Pasif Bildirim Köprüsü"
    color: root.bgCanvas

    Settings {
        id: uiSettings
        category: "Appearance"
        property string themeName: "Neon Navy"
    }

    readonly property var themes: ({
        "Neon Navy": {
            gradTop: "#070C18", gradMid: "#0B1326", gradBot: "#070D1B",
            bgHeader: "#0D162B", bgCard: "#0E172A", bgCardAlt: "#101D38",
            borderSubtle: "#1F3256", textPrimary: "#F1F5F9", textSecondary: "#94A3B8",
            accent: "#38BDF8", accentText: "#06101D", shadowColor: "#5938BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgHeader: "#20170E", bgCard: "#231910", bgCardAlt: "#2B1F14",
            borderSubtle: "#4A3522", textPrimary: "#FEF3C7", textSecondary: "#D6B892",
            accent: "#F59E0B", accentText: "#1A1106", shadowColor: "#59F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgHeader: "#323C4A", bgCard: "#36404E", bgCardAlt: "#252C36",
            borderSubtle: "#485466", textPrimary: "#E2E7EE", textSecondary: "#A5B2C4",
            accent: "#5BA8B8", accentText: "#142029", shadowColor: "#595BA8B8"
        }
    })
    readonly property var activeTheme: themes[uiSettings.themeName] || themes["Neon Navy"]
    readonly property color bgCanvas: activeTheme.gradMid
    readonly property color bgHeader: activeTheme.bgHeader
    readonly property color bgCard: activeTheme.bgCard
    readonly property color bgCardAlt: activeTheme.bgCardAlt
    readonly property color borderSubtle: activeTheme.borderSubtle
    readonly property color textPrimary: activeTheme.textPrimary
    readonly property color textSecondary: activeTheme.textSecondary
    readonly property color accent: activeTheme.accent
    readonly property color accentText: activeTheme.accentText
    readonly property color shadowColor: activeTheme.shadowColor
    readonly property color accentEmerald: "#10B981"
    readonly property color accentAmber: "#F59E0B"
    readonly property color accentDanger: "#EF4444"

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.activeTheme.gradTop }
            GradientStop { position: 0.5; color: root.activeTheme.gradMid }
            GradientStop { position: 1.0; color: root.activeTheme.gradBot }
        }
    }

    Shortcut {
        sequences: [StandardKey.Refresh, "F5"]
        onActivated: PhoneBridge.refresh()
    }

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
            implicitHeight: headerCol.implicitHeight + 22
            radius: 14
            color: root.bgHeader
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8

                RowLayout {
                    id: headerRow
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        width: 44
                        height: 44
                        radius: 12
                        color: root.bgCanvas
                        border.width: 1
                        border.color: root.accent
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
                        Layout.minimumWidth: 0
                        spacing: 3

                        RowLayout {
                            spacing: 8
                            Text {
                                text: "Zethropol Phone Bridge"
                                textFormat: Text.PlainText
                                color: root.textPrimary
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: root.borderSubtle
                                implicitWidth: pbVerLbl.implicitWidth + 12
                                implicitHeight: 20
                                Text { id: pbVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accent; font.pixelSize: 10; font.bold: true }
                            }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: root.accent
                                implicitWidth: badgeText.implicitWidth + 14
                                implicitHeight: badgeText.implicitHeight + 6

                                Text {
                                    id: badgeText
                                    objectName: "phoneBridgePairBadge"
                                    anchors.centerIn: parent
                                    text: PhoneBridge.paired ? "EŞLEŞTİRİLDİ" : "EŞLEŞTİRME BEKLENİYOR"
                                    textFormat: Text.PlainText
                                    color: PhoneBridge.paired ? root.accent : root.textSecondary
                                    font.pixelSize: 10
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
                            color: root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }
                    }

                    ComboBox {
                        id: themeCombo
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                        implicitWidth: 124
                        font.pixelSize: 11
                        onActivated: uiSettings.themeName = currentText
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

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
        }

        // Role & Status Banner
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: bannerCol.implicitHeight + 16
            radius: 12
            color: root.bgCard
            border.width: 1
            border.color: PhoneBridge.relayReachable ? root.accent : root.borderSubtle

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
                    color: root.textPrimary
                    font.pixelSize: 13
                    font.bold: true
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: "Çalışma Modeli: Yalnızca pasif bildirim + uzaktan erişim aracı katmanı (mobil veri/Tailscale + yerel KDE Connect). Tam masaüstü kontrolü: "
                          + PhoneBridge.remoteControlHosts.join(" / ")
                    textFormat: Text.PlainText
                    color: root.textSecondary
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
                    color: root.bgCard
                    border.width: 1
                    border.color: root.borderSubtle
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                    ColumnLayout {
                        id: pairCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text {
                            text: "Eşleştirme ve Ağ Uç Noktaları (Mobil Veri / Tailscale + LAN)"
                            textFormat: Text.PlainText
                            color: root.accent
                            font.pixelSize: 13
                            font.bold: true
                        }

                        TextField {
                            id: tailscaleInput
                            objectName: "phoneBridgeTailscaleInput"
                            Layout.fillWidth: true
                            text: PhoneBridge.tailscaleEndpoint
                            placeholderText: "Tailscale IP veya MagicDNS (ör. 100.64.0.47:17160 veya a04s.tailnet.ts.net:17160)"
                            color: root.textPrimary
                            placeholderTextColor: root.textSecondary
                            background: Rectangle {
                                radius: 8
                                color: root.bgCanvas
                                border.width: 1
                                border.color: tailscaleInput.activeFocus ? root.accent : root.borderSubtle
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
                                color: root.textPrimary
                                placeholderTextColor: root.textSecondary
                                background: Rectangle {
                                    radius: 8
                                    color: root.bgCanvas
                                    border.width: 1
                                    border.color: lanInput.activeFocus ? root.accent : root.borderSubtle
                                }
                            }

                            TextField {
                                id: kdeIdInput
                                objectName: "phoneBridgeKdeIdInput"
                                Layout.preferredWidth: 165
                                text: PhoneBridge.kdeConnectDeviceId
                                placeholderText: "KDE Connect ID"
                                color: root.textPrimary
                                placeholderTextColor: root.textSecondary
                                background: Rectangle {
                                    radius: 8
                                    color: root.bgCanvas
                                    border.width: 1
                                    border.color: kdeIdInput.activeFocus ? root.accent : root.borderSubtle
                                }
                            }
                        }

                        TextField {
                            id: webhookInput
                            objectName: "phoneBridgeWebhookInput"
                            Layout.fillWidth: true
                            text: PhoneBridge.webhookEndpoint
                            placeholderText: "İsteğe bağlı mobil veri HTTP/HTTPS webhook (ör. https://ntfy.sh/zethropol-a04s)"
                            color: root.textPrimary
                            placeholderTextColor: root.textSecondary
                            background: Rectangle {
                                radius: 8
                                color: root.bgCanvas
                                border.width: 1
                                border.color: webhookInput.activeFocus ? root.accent : root.borderSubtle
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
                            color: root.textSecondary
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
                    color: root.bgCard
                    border.width: 1
                    border.color: root.borderSubtle
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text {
                            text: "Pasif Test Bildirimi Gönder"
                            textFormat: Text.PlainText
                            color: root.accent
                            font.pixelSize: 13
                            font.bold: true
                        }

                        TextField {
                            id: notifTitleInput
                            objectName: "phoneBridgeNotifTitleInput"
                            Layout.fillWidth: true
                            text: "dev-pc Görev Tamamlandı"
                            placeholderText: "Bildirim başlığı"
                            color: root.textPrimary
                            placeholderTextColor: root.textSecondary
                            background: Rectangle {
                                radius: 8
                                color: root.bgCanvas
                                border.width: 1
                                border.color: notifTitleInput.activeFocus ? root.accent : root.borderSubtle
                            }
                        }

                        TextField {
                            id: notifBodyInput
                            objectName: "phoneBridgeNotifBodyInput"
                            Layout.fillWidth: true
                            text: "Paket derleme ve yerel pacman repo doğrulaması tamamlandı."
                            placeholderText: "Bildirim içeriği"
                            color: root.textPrimary
                            placeholderTextColor: root.textSecondary
                            background: Rectangle {
                                radius: 8
                                color: root.bgCanvas
                                border.width: 1
                                border.color: notifBodyInput.activeFocus ? root.accent : root.borderSubtle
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
                color: root.bgCard
                border.width: 1
                border.color: root.borderSubtle
                layer.enabled: true
                layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    Text {
                        text: "Çevrimdışı Kuyruk ve Olay Geçmişi"
                        textFormat: Text.PlainText
                        color: root.accent
                        font.pixelSize: 13
                        font.bold: true
                    }

                    Text {
                        text: "Bekleyen Çevrimdışı Kuyruk (" + root.queuedEvents.length + ")"
                        textFormat: Text.PlainText
                        color: root.textSecondary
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
                            color: root.bgCanvas
                            border.width: 1
                            border.color: root.accent

                            ColumnLayout {
                                id: qCol
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 2

                                Text {
                                    text: "[" + modelData.category + " / " + modelData.severity + "] " + modelData.title
                                    textFormat: Text.PlainText
                                    color: root.textPrimary
                                    font.pixelSize: 12
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.statusDetail
                                    textFormat: Text.PlainText
                                    color: root.textSecondary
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
                        color: root.textSecondary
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
                            color: root.bgCanvas
                            border.width: 1
                            border.color: modelData.status === "delivered" ? root.accent : root.borderSubtle

                            ColumnLayout {
                                id: hCol
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 2

                                Text {
                                    text: modelData.createdAt + "  •  [" + modelData.status.toUpperCase() + "]  " + modelData.title
                                    textFormat: Text.PlainText
                                    color: modelData.status === "delivered" ? root.accent : root.textPrimary
                                    font.pixelSize: 12
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: modelData.body + " — " + modelData.statusDetail
                                    textFormat: Text.PlainText
                                    color: root.textSecondary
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

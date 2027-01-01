import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

Controls.ApplicationWindow {
    id: win

    property var controller: (typeof speedController !== "undefined") ? speedController : null
    property bool showServerList: false
    property bool showHistoryView: false

    Settings {
        id: uiSettings
        category: "Appearance"
        property string themeName: "Neon Navy"
    }

    readonly property var themes: ({
        "Neon Navy": {
            gradTop: "#070C18", gradMid: "#0B1326", gradBot: "#070D1B",
            bgCard: "#0E172A", bgCardAlt: "#101D38", borderSubtle: "#1F3256",
            textPrimary: "#F1F5F9", textSecondary: "#94A3B8",
            accent: "#38BDF8", accentText: "#06101D", shadowColor: "#5938BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgCard: "#231910", bgCardAlt: "#2B1F14", borderSubtle: "#4A3522",
            textPrimary: "#FEF3C7", textSecondary: "#D6B892",
            accent: "#F59E0B", accentText: "#1A1106", shadowColor: "#59F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgCard: "#36404E", bgCardAlt: "#252C36", borderSubtle: "#485466",
            textPrimary: "#E2E7EE", textSecondary: "#A5B2C4",
            accent: "#5BA8B8", accentText: "#142029", shadowColor: "#595BA8B8"
        }
    })
    readonly property var activeTheme: themes[uiSettings.themeName] || themes["Neon Navy"]
    readonly property color bgCanvas: activeTheme.gradMid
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

    width: 740
    height: 640
    minimumWidth: 500
    minimumHeight: 540
    visible: true
    title: "Zethropol Hız Testi"
    color: win.bgCanvas

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: win.activeTheme.gradTop }
            GradientStop { position: 0.5; color: win.activeTheme.gradMid }
            GradientStop { position: 1.0; color: win.activeTheme.gradBot }
        }
    }

    ColumnLayout {
        anchors { fill: parent; margins: 18 }
        spacing: 14

        // 1. Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Controls.Label {
                text: "ZETHROPOL HIZ TESTİ"
                color: win.accent
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 1.4
            }

            Rectangle {
                radius: 6
                color: win.bgCardAlt
                border.width: 1
                border.color: win.borderSubtle
                implicitWidth: stVerLbl.implicitWidth + 12
                implicitHeight: 20
                Text { id: stVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: win.accent; font.pixelSize: 10; font.bold: true }
            }

            Item { Layout.fillWidth: true }

            Controls.ComboBox {
                id: themeCombo
                model: ["Neon Navy", "Amber Night", "Slate Mist"]
                currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                implicitWidth: 118
                font.pixelSize: 11
                onActivated: uiSettings.themeName = currentText
            }

            Controls.Button {
                objectName: "openHistoryButton"
                text: "Geçmiş"
                onClicked: {
                    if (win.controller) win.controller.refreshHistory()
                    win.showHistoryView = true
                }
                contentItem: Controls.Label {
                    text: parent.text
                    color: win.accent
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 8
                    color: win.bgCard
                    border.width: 1
                    border.color: win.borderSubtle
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.68; shadowVerticalOffset: 3; shadowColor: win.shadowColor }
                }
            }

            Controls.Button {
                objectName: "openServersButton"
                text: (win.controller ? win.controller.serverName : "Sunucu") + " ▾"
                onClicked: win.showServerList = true
                contentItem: Controls.Label {
                    text: parent.text
                    color: win.textSecondary
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 8
                    color: win.bgCard
                    border.width: 1
                    border.color: win.borderSubtle
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.68; shadowVerticalOffset: 3; shadowColor: win.shadowColor }
                }
            }
        }

        // 1b. Active Network Connection Banner
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 30
            radius: 8
            color: win.bgCard
            border.width: 1
            border.color: win.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.68; shadowVerticalOffset: 3; shadowColor: win.shadowColor }

            RowLayout {
                anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
                spacing: 8

                Rectangle {
                    width: 8; height: 8; radius: 4
                    color: (win.controller && win.controller.networkOnline) ? "#2ED573" : "#FF6B81"
                }

                Controls.Label {
                    text: win.controller
                          ? (win.controller.connectionType
                             + (win.controller.interfaceName.length > 0 ? (" (" + win.controller.interfaceName + ")") : "")
                             + (win.controller.vpnDetected ? " • VPN Aktif" : ""))
                          : "Ağ algılanıyor..."
                    color: win.textPrimary
                    font.pixelSize: 11
                }

                Item { Layout.fillWidth: true }

                Controls.Label {
                    text: win.controller ? ("Protokol: " + win.controller.ipProtocolSummary) : ""
                    color: win.textSecondary
                    font.pixelSize: 11
                }
            }
        }

        // 2. Central Gauge + Start/Stop
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 220
            spacing: 18

            SpeedGauge {
                id: gauge
                Layout.preferredWidth: 210
                Layout.preferredHeight: 210
                Layout.alignment: Qt.AlignVCenter
                valueMbps: win.controller ? win.controller.currentMbps : 0.0
                phaseLabel: win.controller ? win.controller.phaseLabel : "Hazır"
                accentColor: (win.controller && win.controller.phaseId === "upload") ? "#8055D9" : win.accent
                progress: win.controller ? win.controller.progress : 0.0
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 10

                Controls.Label {
                    Layout.fillWidth: true
                    text: win.controller ? win.controller.phaseLabel : "Hazır"
                    color: win.textPrimary
                    font.pixelSize: 16
                    font.bold: true
                    elide: Text.ElideRight
                }

                Controls.Label {
                    Layout.fillWidth: true
                    visible: win.controller !== null && win.controller.errorMessage.length > 0
                    text: win.controller ? win.controller.errorMessage : ""
                    color: "#FF6B81"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: win.controller && win.controller.running
                          ? ("Aktif paralel akış: " + win.controller.activeStreams)
                          : "Sınırsız adaptif paralel akış motoru"
                    color: win.textSecondary
                    font.pixelSize: 11
                }

                Controls.Button {
                    objectName: "startStopButton"
                    Layout.preferredWidth: 180
                    implicitHeight: 40
                    text: (win.controller && win.controller.running) ? "Testi Durdur" : "Hız Testini Başlat"
                    onClicked: {
                        if (!win.controller) return
                        if (win.controller.running) win.controller.cancelTest()
                        else win.controller.startTest()
                    }
                    contentItem: Controls.Label {
                        text: parent.text
                        color: (win.controller && win.controller.running) ? win.textPrimary : win.bgCanvas
                        font.pixelSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 10
                        color: (win.controller && win.controller.running) ? "#D63031" : win.accent
                        border.width: 1
                        border.color: win.textSecondary
                    }
                }
            }
        }

        // 3. Metrics Grid (Download, Upload, Ping, Jitter, Loaded Latency)
        GridLayout {
            Layout.fillWidth: true
            columns: win.width < 560 ? 2 : 3
            columnSpacing: 10
            rowSpacing: 10

            Repeater {
                model: [
                    { title: "İNDİRME", value: win.controller ? (win.controller.downloadMbps.toFixed(1) + " Mbps") : "0.0 Mbps", accent: win.accent },
                    { title: "YÜKLEME", value: win.controller ? (win.controller.uploadMbps.toFixed(1) + " Mbps") : "0.0 Mbps", accent: "#8055D9" },
                    { title: "HTTP/TCP PİNG", value: win.controller ? (win.controller.pingMs.toFixed(1) + " ms") : "0.0 ms", accent: Qt.darker(win.accent, 1.15) },
                    { title: "JİTTER", value: win.controller ? (win.controller.jitterMs.toFixed(2) + " ms") : "0.00 ms", accent: win.textSecondary },
                    { title: "YÜK ALTINDA (DL)", value: win.controller ? (win.controller.loadedPingDlMs.toFixed(1) + " ms") : "0.0 ms", accent: win.accent },
                    { title: "YÜK ALTINDA (UL)", value: win.controller ? (win.controller.loadedPingUlMs.toFixed(1) + " ms") : "0.0 ms", accent: "#8055D9" }
                ]

                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 62
                    radius: 10
                    color: win.bgCard
                    border.width: 1
                    border.color: win.borderSubtle
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.68; shadowVerticalOffset: 3; shadowColor: win.shadowColor }

                    Column {
                        anchors { fill: parent; margins: 10 }
                        spacing: 3

                        Controls.Label {
                            text: modelData.title
                            color: win.textSecondary
                            font.pixelSize: 10
                            font.bold: true
                        }
                        Controls.Label {
                            text: modelData.value
                            color: modelData.accent
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }
                }
            }
        }

        // 4. Live Speed Graph
        LiveGraph {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 110
            downloadSamples: win.controller ? win.controller.downloadSamples : []
            uploadSamples: win.controller ? win.controller.uploadSamples : []
        }
    }

    ServerListView {
        anchors.fill: parent
        visible: win.showServerList
        controller: win.controller
        onCloseRequested: win.showServerList = false
    }

    HistoryView {
        anchors.fill: parent
        visible: win.showHistoryView
        controller: win.controller
        onCloseRequested: win.showHistoryView = false
    }
}

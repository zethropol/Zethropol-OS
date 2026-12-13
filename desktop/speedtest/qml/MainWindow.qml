import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Controls.ApplicationWindow {
    id: win

    property var controller: (typeof speedController !== "undefined") ? speedController : null
    property bool showServerList: false
    property bool showHistoryView: false

    width: 720
    height: 620
    minimumWidth: 480
    minimumHeight: 520
    visible: true
    title: "Zethropol Hız Testi"
    color: "#050A18"

    ColumnLayout {
        anchors { fill: parent; margins: 18 }
        spacing: 14

        // 1. Header
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Controls.Label {
                text: "ZETHROPOL HIZ TESTİ"
                color: "#00E5FF"
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 1.4
            }

            Item { Layout.fillWidth: true }

            Controls.Button {
                objectName: "openHistoryButton"
                text: "Geçmiş"
                onClicked: {
                    if (win.controller) win.controller.refreshHistory()
                    win.showHistoryView = true
                }
                contentItem: Controls.Label {
                    text: parent.text
                    color: "#00E5FF"
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 8
                    color: "#0B132B"
                    border.width: 1
                    border.color: "#2A448A"
                }
            }

            Controls.Button {
                objectName: "openServersButton"
                text: (win.controller ? win.controller.serverName : "Sunucu") + " ▾"
                onClicked: win.showServerList = true
                contentItem: Controls.Label {
                    text: parent.text
                    color: "#C4D4EC"
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 8
                    color: "#0B132B"
                    border.width: 1
                    border.color: "#2A448A"
                }
            }
        }

        // 1b. Active Network Connection Banner
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 30
            radius: 8
            color: "#0B132B"
            border.width: 1
            border.color: "#1E3469"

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
                    color: "#E8F0FF"
                    font.pixelSize: 11
                }

                Item { Layout.fillWidth: true }

                Controls.Label {
                    text: win.controller ? ("Protokol: " + win.controller.ipProtocolSummary) : ""
                    color: "#8E9FB8"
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
                accentColor: (win.controller && win.controller.phaseId === "upload") ? "#8055D9" : "#00E5FF"
                progress: win.controller ? win.controller.progress : 0.0
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 10

                Controls.Label {
                    Layout.fillWidth: true
                    text: win.controller ? win.controller.phaseLabel : "Hazır"
                    color: "#FFFFFF"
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
                    color: "#8E9FB8"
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
                        color: (win.controller && win.controller.running) ? "#FFFFFF" : "#050A18"
                        font.pixelSize: 13
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: 10
                        color: (win.controller && win.controller.running) ? "#D63031" : "#00E5FF"
                        border.width: 1
                        border.color: "#C4D4EC"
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
                    { title: "İNDİRME", value: win.controller ? (win.controller.downloadMbps.toFixed(1) + " Mbps") : "0.0 Mbps", accent: "#00E5FF" },
                    { title: "YÜKLEME", value: win.controller ? (win.controller.uploadMbps.toFixed(1) + " Mbps") : "0.0 Mbps", accent: "#8055D9" },
                    { title: "HTTP/TCP PİNG", value: win.controller ? (win.controller.pingMs.toFixed(1) + " ms") : "0.0 ms", accent: "#2979FF" },
                    { title: "JİTTER", value: win.controller ? (win.controller.jitterMs.toFixed(2) + " ms") : "0.00 ms", accent: "#C4D4EC" },
                    { title: "YÜK ALTINDA (DL)", value: win.controller ? (win.controller.loadedPingDlMs.toFixed(1) + " ms") : "0.0 ms", accent: "#00E5FF" },
                    { title: "YÜK ALTINDA (UL)", value: win.controller ? (win.controller.loadedPingUlMs.toFixed(1) + " ms") : "0.0 ms", accent: "#8055D9" }
                ]

                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 62
                    radius: 10
                    color: "#0B132B"
                    border.width: 1
                    border.color: "#1E3469"

                    Column {
                        anchors { fill: parent; margins: 10 }
                        spacing: 3

                        Controls.Label {
                            text: modelData.title
                            color: "#8E9FB8"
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

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Rectangle {
    id: serverView

    property var controller: null
    signal closeRequested()

    color: (Window.window ? Window.window.bgCanvas : "#070C18")

    ColumnLayout {
        anchors { fill: parent; margins: 18 }
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Controls.Label {
                text: "TEST SUNUCULARI"
                color: (Window.window ? Window.window.accent : "#38BDF8")
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 1.2
            }

            Item { Layout.fillWidth: true }

            Controls.Button {
                text: (serverView.controller && serverView.controller.probingServers) ? "Ölçülüyor..." : "Gecikme Ölç"
                enabled: serverView.controller !== null && !serverView.controller.probingServers
                onClicked: if (serverView.controller) serverView.controller.probeServers()
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.accent : "#38BDF8"); font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 8; color: (Window.window ? Window.window.bgCardAlt : "#101D38"); border.width: 1; border.color: (Window.window ? Window.window.borderSubtle : "#1F3256") }
            }

            Controls.Button {
                text: "Kapat"
                onClicked: serverView.closeRequested()
                contentItem: Controls.Label { text: parent.text; color: (Window.window ? Window.window.textPrimary : "#F1F5F9"); font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 8; color: (Window.window ? Window.window.bgCard : "#0E172A"); border.width: 1; border.color: (Window.window ? Window.window.borderSubtle : "#1F3256") }
            }
        }

        Controls.CheckBox {
            text: "Otomatik en uygun sunucuyu seç (gecikme + kapasite + yedek geçiş)"
            checked: serverView.controller ? serverView.controller.autoSelectServer : true
            onToggled: if (serverView.controller) serverView.controller.autoSelectServer = checked
            contentItem: Controls.Label {
                text: parent.text
                color: (Window.window ? Window.window.textSecondary : "#94A3B8")
                font.pixelSize: 12
                leftPadding: parent.indicator.width + 6
                verticalAlignment: Text.AlignVCenter
            }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: serverView.controller ? serverView.controller.serverList : []

            delegate: Rectangle {
                required property var modelData
                width: ListView.view.width
                height: 64
                radius: 10
                readonly property bool isSelected: serverView.controller !== null
                                                   && serverView.controller.selectedServerId === modelData.id
                color: isSelected ? (Window.window ? Window.window.bgCardAlt : "#101D38") : (Window.window ? Window.window.bgCard : "#0E172A")
                border.width: isSelected ? 2 : 1
                border.color: isSelected ? (Window.window ? Window.window.accent : "#38BDF8") : (Window.window ? Window.window.borderSubtle : "#1F3256")

                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Controls.Label {
                            text: modelData.name + "  •  " + modelData.location
                            color: (Window.window ? Window.window.textPrimary : "#F1F5F9")
                            font.pixelSize: 13
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            text: modelData.provider
                                  + (modelData.capacityTierMbps > 0 ? (" • " + (modelData.capacityTierMbps / 1000) + " Gbps") : "")
                                  + " • " + (modelData.supportsUdpLoss ? "DL/UL/Ping/Kayıp" : "DL/UL/HTTP-Ping")
                            color: (Window.window ? Window.window.textSecondary : "#94A3B8")
                            font.pixelSize: 10
                        }
                    }

                    Controls.Label {
                        text: modelData.reachable && modelData.latencyMs >= 0
                              ? (modelData.latencyMs.toFixed(1) + " ms")
                              : "Ölçülmedi"
                        color: modelData.reachable ? (Window.window ? Window.window.accent : "#38BDF8") : (Window.window ? Window.window.textSecondary : "#94A3B8")
                        font.pixelSize: 12
                        font.bold: true
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (serverView.controller) {
                            serverView.controller.selectServer(modelData.id)
                            serverView.closeRequested()
                        }
                    }
                }
            }
        }
    }
}

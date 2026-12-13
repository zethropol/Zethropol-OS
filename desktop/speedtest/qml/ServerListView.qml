import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Rectangle {
    id: serverView

    property var controller: null
    signal closeRequested()

    color: "#050A18"

    ColumnLayout {
        anchors { fill: parent; margins: 18 }
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Controls.Label {
                text: "TEST SUNUCULARI"
                color: "#00E5FF"
                font.pixelSize: 15
                font.bold: true
                font.letterSpacing: 1.2
            }

            Item { Layout.fillWidth: true }

            Controls.Button {
                text: (serverView.controller && serverView.controller.probingServers) ? "Ölçülüyor..." : "Gecikme Ölç"
                enabled: serverView.controller !== null && !serverView.controller.probingServers
                onClicked: if (serverView.controller) serverView.controller.probeServers()
                contentItem: Controls.Label { text: parent.text; color: "#00E5FF"; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 8; color: "#111D3E"; border.width: 1; border.color: "#2A448A" }
            }

            Controls.Button {
                text: "Kapat"
                onClicked: serverView.closeRequested()
                contentItem: Controls.Label { text: parent.text; color: "#E8F0FF"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 8; color: "#0B132B"; border.width: 1; border.color: "#2A448A" }
            }
        }

        Controls.CheckBox {
            text: "Otomatik en uygun sunucuyu seç (gecikme + kapasite + yedek geçiş)"
            checked: serverView.controller ? serverView.controller.autoSelectServer : true
            onToggled: if (serverView.controller) serverView.controller.autoSelectServer = checked
            contentItem: Controls.Label {
                text: parent.text
                color: "#C4D4EC"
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
                color: isSelected ? "#111D3E" : "#0B132B"
                border.width: isSelected ? 2 : 1
                border.color: isSelected ? "#00E5FF" : "#1E3469"

                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                    spacing: 10

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Controls.Label {
                            text: modelData.name + "  •  " + modelData.location
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            text: modelData.provider
                                  + (modelData.capacityTierMbps > 0 ? (" • " + (modelData.capacityTierMbps / 1000) + " Gbps") : "")
                                  + " • " + (modelData.supportsUdpLoss ? "DL/UL/Ping/Kayıp" : "DL/UL/HTTP-Ping")
                            color: "#8E9FB8"
                            font.pixelSize: 10
                        }
                    }

                    Controls.Label {
                        text: modelData.reachable && modelData.latencyMs >= 0
                              ? (modelData.latencyMs.toFixed(1) + " ms")
                              : "Ölçülmedi"
                        color: modelData.reachable ? "#00E5FF" : "#8E9FB8"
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

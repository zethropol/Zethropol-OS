import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card

    required property string deviceId
    required property string displayName
    required property string deviceType
    required property string preferredTransport
    required property string connectionState
    required property bool isOnline
    required property bool isSelected
    required property string connectionsSummary

    signal clicked()

    radius: 12
    color: "#0E173D"
    border.width: isSelected ? 2 : 1
    border.color: isSelected ? "#00E5FF" : (cardMouse.containsMouse ? "#2979FF" : "#2A448A")

    gradient: Gradient {
        GradientStop { position: 0.0; color: isSelected ? "#16265C" : "#0E173D" }
        GradientStop { position: 1.0; color: "#080E29" }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            // Compact device type visual badge (2D stylized chrome icon; no fake 3D asset)
            Rectangle {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                radius: 8
                color: "#050818"
                border.width: 1
                border.color: card.isOnline ? "#00E5FF" : "#2A448A"

                Text {
                    anchors.centerIn: parent
                    text: card.deviceType === "phone" ? "📱"
                        : (card.deviceType === "tablet" ? "📲"
                        : (card.deviceType === "laptop" ? "💻" : "⬡"))
                    font.pixelSize: 16
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Text {
                    Layout.fillWidth: true
                    text: card.displayName
                    textFormat: Text.PlainText
                    color: "#EAF2FF"
                    font.pixelSize: 13
                    font.bold: true
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    text: card.deviceType.toUpperCase() + " • " + card.preferredTransport
                    textFormat: Text.PlainText
                    color: "#C6D8F0"
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                Layout.preferredWidth: 10
                Layout.preferredHeight: 10
                radius: 5
                color: card.isOnline ? "#00E5FF" : "#8055D9"
            }
        }

        Text {
            Layout.fillWidth: true
            text: card.connectionState + " — " + card.connectionsSummary
            textFormat: Text.PlainText
            color: "#C6D8F0"
            font.pixelSize: 10
            elide: Text.ElideRight
        }
    }

    MouseArea {
        id: cardMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Effects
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

    readonly property bool amberMode: ApplicationWindow.window && ApplicationWindow.window.amberMode === true
    readonly property bool slateMode: ApplicationWindow.window && ApplicationWindow.window.slateMode === true
    readonly property color accentColor: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color borderNormal: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color shadowColor: slateMode ? "#47141A22" : (amberMode ? "#4AD97706" : "#4538BDF8")

    radius: 14
    color: slateMode ? "#36404E" : (amberMode ? "#140F0D" : "#0E173D")
    border.width: isSelected ? 2 : 1
    border.color: isSelected ? accentColor : (cardMouse.containsMouse ? accentColor : borderNormal)

    gradient: Gradient {
        GradientStop { position: 0.0; color: isSelected ? (slateMode ? "#3E4A5A" : (amberMode ? "#221814" : "#16265C")) : (slateMode ? "#36404E" : (amberMode ? "#140F0D" : "#0E173D")) }
        GradientStop { position: 1.0; color: slateMode ? "#2E3744" : (amberMode ? "#0D0908" : "#080E29") }
    }

    layer.enabled: true
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowBlur: 0.68
        shadowVerticalOffset: 4
        shadowColor: card.shadowColor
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
                color: card.slateMode ? "#252C36" : (card.amberMode ? "#0A0706" : "#050818")
                border.width: 1
                border.color: card.isOnline ? card.accentColor : card.borderNormal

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

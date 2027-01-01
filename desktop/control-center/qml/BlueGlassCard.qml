import QtQuick
import QtQuick.Controls
import QtQuick.Effects

Rectangle {
    id: card
    property bool interactive: false
    property bool alertHighlight: false
    readonly property bool amberMode: ApplicationWindow.window && ApplicationWindow.window.amberMode === true
    readonly property bool slateMode: ApplicationWindow.window && ApplicationWindow.window.slateMode === true
    property color accentColor: alertHighlight ? "#F87171" : (slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8"))

    radius: 14
    color: "transparent"
    border.width: 0

    Rectangle {
        id: cardBg
        anchors.fill: parent
        z: -1
        radius: card.radius
        border.width: 1
        border.color: card.alertHighlight
            ? "#88F87171"
            : (hoverArea.containsMouse && card.interactive
                ? (card.slateMode ? "#6FB8C7" : (card.amberMode ? "#99F59E0B" : "#8838BDF8"))
                : (card.slateMode ? "#485466" : (card.amberMode ? "#44D97706" : "#3038BDF8")))

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: card.slateMode ? "#36404E" : (card.amberMode ? "#18110E" : "#101D38") }
            GradientStop { position: 1.0; color: card.slateMode ? "#313A47" : (card.amberMode ? "#100B09" : "#0B152A") }
        }

        Behavior on border.color {
            ColorAnimation { duration: 160 }
        }

        // Subtle top specular edge
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 1
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            height: 1
            radius: 0.5
            color: card.slateMode
                ? Qt.rgba(226 / 255, 231 / 255, 238 / 255, 0.14)
                : Qt.rgba(card.accentColor.r, card.accentColor.g, card.accentColor.b, 0.30)
        }
    }

    MultiEffect {
        source: cardBg
        anchors.fill: cardBg
        z: -2
        shadowEnabled: true
        shadowColor: card.slateMode
            ? Qt.rgba(20 / 255, 26 / 255, 34 / 255, 0.28)
            : Qt.rgba(
                card.accentColor.r,
                card.accentColor.g,
                card.accentColor.b,
                card.alertHighlight ? 0.42 : (hoverArea.containsMouse && card.interactive ? 0.40 : 0.28)
            )
        shadowBlur: 0.75
        shadowVerticalOffset: 5
        shadowHorizontalOffset: 0
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: card.interactive
        acceptedButtons: Qt.NoButton
    }
}

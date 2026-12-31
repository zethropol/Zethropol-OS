import QtQuick
import QtQuick.Effects

Rectangle {
    id: card
    property bool interactive: false
    property bool alertHighlight: false
    property color accentColor: alertHighlight ? "#F87171" : "#38BDF8"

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
            : (hoverArea.containsMouse && card.interactive ? "#8838BDF8" : "#3038BDF8")

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: "#101D38" }
            GradientStop { position: 1.0; color: "#0B152A" }
        }

        Behavior on border.color {
            ColorAnimation { duration: 160 }
        }

        // Subtle top ice-blue specular edge
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 1
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            height: 1
            radius: 0.5
            color: Qt.rgba(card.accentColor.r, card.accentColor.g, card.accentColor.b, 0.30)
        }
    }

    MultiEffect {
        source: cardBg
        anchors.fill: cardBg
        z: -2
        shadowEnabled: true
        shadowColor: Qt.rgba(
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

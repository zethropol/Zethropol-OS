import QtQuick

Rectangle {
    id: card
    property bool interactive: false
    property bool alertHighlight: false
    property color accentColor: alertHighlight ? "#F87171" : "#38BDF8"

    radius: 14
    border.width: 1
    border.color: alertHighlight
        ? "#F87171"
        : (hoverArea.containsMouse && interactive ? "#38BDF8" : "#1D3666")

    gradient: Gradient {
        orientation: Gradient.Vertical
        GradientStop { position: 0.0; color: "#102142" }
        GradientStop { position: 1.0; color: "#0B162F" }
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
        color: Qt.rgba(card.accentColor.r, card.accentColor.g, card.accentColor.b, 0.28)
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: card.interactive
        acceptedButtons: Qt.NoButton
    }
}

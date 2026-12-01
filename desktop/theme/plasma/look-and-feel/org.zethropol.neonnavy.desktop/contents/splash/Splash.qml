import QtQuick

Rectangle {
    id: splashRoot
    color: "#050818"

    property int stage: 0

    Image {
        id: splashImage
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -28
        source: "images/Zethropol-splash.png"
        fillMode: Image.PreserveAspectFit
        width: Math.min(parent.width * 0.55, 520)
        height: Math.min(parent.height * 0.50, 340)
        smooth: true
    }

    Text {
        anchors.top: splashImage.bottom
        anchors.topMargin: 18
        anchors.horizontalCenter: parent.horizontalCenter
        text: "Zethropol OS"
        color: "#FFFFFF"
        font.pixelSize: 22
        font.bold: true
    }

    Rectangle {
        id: barTrack
        anchors.top: splashImage.bottom
        anchors.topMargin: 56
        anchors.horizontalCenter: parent.horizontalCenter
        width: 260
        height: 6
        radius: 3
        color: "#0A1030"
        border.width: 1
        border.color: "#1F3370"

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            radius: 3
            width: Math.max(24, parent.width * Math.min(1.0, Math.max(0.15, splashRoot.stage / 6.0)))
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#00E5FF" }
                GradientStop { position: 0.55; color: "#2979FF" }
                GradientStop { position: 1.0; color: "#7C4DFF" }
            }
            Behavior on width {
                NumberAnimation { duration: 250; easing.type: Easing.OutCubic }
            }
        }
    }
}

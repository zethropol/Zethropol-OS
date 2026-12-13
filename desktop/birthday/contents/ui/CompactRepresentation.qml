import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: compactRoot

    required property var store
    signal toggleRequested()

    implicitWidth: 32
    implicitHeight: 32
    Layout.minimumWidth: 24
    Layout.minimumHeight: 24

    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: 8
        color: "#0B132B"
        border.width: 1
        border.color: "#00E5FF"

        Controls.Label {
            anchors.centerIn: parent
            text: String(new Date().getDate())
            color: "#FFFFFF"
            font.pixelSize: 12
            font.bold: true
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: compactRoot.toggleRequested()
    }
}

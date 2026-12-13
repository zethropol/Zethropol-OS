import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: compactRoot

    property var model: null
    signal toggleRequested()

    implicitWidth: Math.max(120, row.implicitWidth + 16)
    implicitHeight: 32

    Rectangle {
        anchors.fill: parent
        radius: 9
        color: "#0B132B"
        border.width: 1
        border.color: "#2A448A"

        RowLayout {
            id: row
            anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
            spacing: 6

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: "#00E5FF"
            }

            Controls.Label {
                Layout.fillWidth: true
                text: (compactRoot.model && compactRoot.model.currentLocation && compactRoot.model.currentLocation.name)
                    ? compactRoot.model.currentLocation.name
                    : "Kör Uçuş"
                color: "#E8F0FF"
                font.pixelSize: 11
                font.bold: true
                elide: Text.ElideRight
            }
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: compactRoot.toggleRequested()
        }
    }
}

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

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
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Kirigami.Theme.highlightColor

        Controls.Label {
            anchors.centerIn: parent
            text: String(new Date().getDate())
            color: Kirigami.Theme.textColor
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

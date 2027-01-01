import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: compactRoot

    required property var controller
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
        border.color: (compactRoot.controller && compactRoot.controller.cardVisible)
            ? Kirigami.Theme.highlightColor
            : Kirigami.Theme.disabledTextColor

        Controls.Label {
            anchors.centerIn: parent
            text: "i"
            color: (compactRoot.controller && compactRoot.controller.cardVisible)
                ? Kirigami.Theme.highlightColor
                : Kirigami.Theme.textColor
            font.pixelSize: 13
            font.bold: true
        }

        Rectangle {
            visible: Boolean(compactRoot.controller && compactRoot.controller.cardVisible)
            width: 6
            height: 6
            radius: 3
            color: Kirigami.Theme.highlightColor
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 3
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: compactRoot.toggleRequested()
    }
}

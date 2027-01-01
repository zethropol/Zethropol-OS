import QtQuick
import org.kde.kirigami as Kirigami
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
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.55)

        RowLayout {
            id: row
            anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
            spacing: 6

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: Kirigami.Theme.highlightColor
            }

            Controls.Label {
                Layout.fillWidth: true
                text: (compactRoot.model && compactRoot.model.currentLocation && compactRoot.model.currentLocation.name)
                    ? compactRoot.model.currentLocation.name
                    : "Kör Uçuş"
                color: Kirigami.Theme.textColor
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

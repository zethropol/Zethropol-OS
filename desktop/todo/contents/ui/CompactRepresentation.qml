import QtQuick
import QtQuick.Layouts

Item {
    id: compactRoot

    required property var taskModel
    signal toggleRequested()

    implicitWidth: compactPill.implicitWidth + 8
    implicitHeight: Math.max(30, compactPill.implicitHeight + 4)

    Rectangle {
        id: compactPill
        anchors.centerIn: parent
        implicitWidth: pillRow.implicitWidth + 16
        implicitHeight: 30
        radius: 9
        border.width: 1
        border.color: compactMouse.containsMouse
            ? Qt.rgba(1, 1, 1, 0.85)
            : Qt.rgba(1, 1, 1, 0.50)

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: compactMouse.containsMouse ? "#1D2B6E" : "#131C4A" }
            GradientStop { position: 1.0; color: compactMouse.containsMouse ? "#111B4D" : "#0A1030" }
        }

        RowLayout {
            id: pillRow
            anchors.centerIn: parent
            spacing: 6

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: compactRoot.taskModel && compactRoot.taskModel.highPriorityCount > 0
                    ? "#FF4D8D"
                    : "#00E5FF"
            }

            Text {
                objectName: "compactTodoLabel"
                text: "Yapılacaklar (" + (compactRoot.taskModel ? compactRoot.taskModel.activeCount : 0) + ")"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 12
                font.bold: true
            }
        }

        MouseArea {
            id: compactMouse
            objectName: "compactTodoMouse"
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: compactRoot.toggleRequested()
        }
    }
}

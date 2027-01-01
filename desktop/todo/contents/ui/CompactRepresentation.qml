import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: compactRoot
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    required property var taskModel
    signal toggleRequested()

    readonly property color themeBg: Kirigami.Theme.backgroundColor
    readonly property color themeAltBg: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeText: Kirigami.Theme.textColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeBorder: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.45)

    implicitWidth: compactPill.implicitWidth + 8
    implicitHeight: Math.max(30, compactPill.implicitHeight + 4)

    Rectangle {
        id: compactPill
        anchors.centerIn: parent
        implicitWidth: pillRow.implicitWidth + 16
        implicitHeight: 30
        radius: 9
        border.width: 1
        border.color: compactMouse.containsMouse ? compactRoot.themeAccent : compactRoot.themeBorder

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: compactMouse.containsMouse
                    ? Qt.tint(compactRoot.themeAltBg, Qt.rgba(compactRoot.themeAccent.r, compactRoot.themeAccent.g, compactRoot.themeAccent.b, 0.16))
                    : compactRoot.themeAltBg
            }
            GradientStop {
                position: 1.0
                color: compactRoot.themeBg
            }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            height: 1
            color: Qt.rgba(compactRoot.themeText.r, compactRoot.themeText.g, compactRoot.themeText.b, 0.22)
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
                    : compactRoot.themeAccent
            }

            Text {
                objectName: "compactTodoLabel"
                text: "Yapılacaklar (" + (compactRoot.taskModel ? compactRoot.taskModel.activeCount : 0) + ")"
                textFormat: Text.PlainText
                color: compactRoot.themeText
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

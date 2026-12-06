import QtQuick
import QtQuick.Layouts

Item {
    id: compactRoot

    required property var quakeModel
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
        border.color: compactMouse.containsMouse ? "#00E5FF" : "#7EA8DC"

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: compactMouse.containsMouse ? "#1B2D6B" : "#101B46" }
            GradientStop { position: 1.0; color: compactMouse.containsMouse ? "#0E1944" : "#080E29" }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            height: 1
            color: "#38D8ECFF"
        }

        RowLayout {
            id: pillRow
            anchors.centerIn: parent
            spacing: 6

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: (compactRoot.quakeModel && compactRoot.quakeModel.maxMagnitude24h >= 5.0)
                    ? "#EF4444"
                    : ((compactRoot.quakeModel && compactRoot.quakeModel.maxMagnitude24h >= 4.0)
                        ? "#F59E0B"
                        : "#00E5FF")
            }

            Text {
                objectName: "compactQuakeLabel"
                text: "Deprem (" + (compactRoot.quakeModel ? compactRoot.quakeModel.total24h : 0)
                      + (compactRoot.quakeModel && compactRoot.quakeModel.truncated24h ? "+" : "") + ")"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 12
                font.bold: true
            }
        }

        MouseArea {
            id: compactMouse
            objectName: "compactQuakeMouse"
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: compactRoot.toggleRequested()
        }
    }
}

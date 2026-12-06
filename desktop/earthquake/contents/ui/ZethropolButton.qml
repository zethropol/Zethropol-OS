import QtQuick
import QtQuick.Controls

Button {
    id: control

    property string tone: ""
    readonly property bool isPrimary: tone === "primary"
        || (tone === "" && (control.highlighted || control.checked))

    implicitWidth: Math.max(44, implicitContentWidth + 20)
    implicitHeight: 30
    leftPadding: 10
    rightPadding: 10
    topPadding: 5
    bottomPadding: 5
    hoverEnabled: true

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        cursorShape: control.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    contentItem: Text {
        text: control.text
        textFormat: Text.PlainText
        font.pixelSize: 11
        font.bold: control.isPrimary || control.hovered
        color: control.enabled
            ? (control.isPrimary ? "#050818" : (control.hovered ? "#FFFFFF" : "#EAF2FF"))
            : "#8FA8CC"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        y: control.down ? 1 : 0
        radius: 8
        opacity: control.enabled ? 1.0 : 0.48
        border.width: 1
        border.color: control.isPrimary
            ? "#00E5FF"
            : ((control.hovered || control.activeFocus) ? "#00E5FF" : "#4A669C")

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: control.isPrimary
                    ? (control.down ? "#D4E4F8" : (control.hovered ? "#FFFFFF" : "#EAF2FF"))
                    : (control.down ? "#0B1233" : (control.hovered ? "#1D2F70" : "#142152"))
            }
            GradientStop {
                position: 1.0
                color: control.isPrimary
                    ? (control.down ? "#AFC7E6" : (control.hovered ? "#D6ECFF" : "#C6D8F0"))
                    : (control.down ? "#060A20" : (control.hovered ? "#101B4A" : "#0A1132"))
            }
        }
    }
}

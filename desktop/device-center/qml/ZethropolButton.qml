import QtQuick
import QtQuick.Controls

Button {
    id: control

    property string tone: "secondary" // "primary" | "secondary" | "danger"
    readonly property bool isPrimary: tone === "primary"
    readonly property bool isDanger: tone === "danger"

    implicitHeight: 34
    implicitWidth: Math.max(76, contentItem.implicitWidth + 24)
    hoverEnabled: true

    contentItem: Text {
        text: control.text
        textFormat: Text.PlainText
        font.pixelSize: 12
        font.bold: control.isPrimary
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: !control.enabled
            ? "#5C6E91"
            : (control.isPrimary ? "#050818" : (control.hovered ? "#FFFFFF" : "#EAF2FF"))
    }

    background: Rectangle {
        radius: 9
        border.width: 1
        border.color: !control.enabled
            ? "#1B2A52"
            : (control.isPrimary
                ? (control.down ? "#00B8D4" : "#00E5FF")
                : (control.isDanger
                    ? "#EF4444"
                    : (control.hovered ? "#00E5FF" : "#2A448A")))
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: !control.enabled
                    ? "#0A1128"
                    : (control.isPrimary
                        ? (control.down ? "#C6D8F0" : (control.hovered ? "#FFFFFF" : "#EAF2FF"))
                        : (control.down ? "#080E29" : (control.hovered ? "#17275E" : "#0E173D")))
            }
            GradientStop {
                position: 1.0
                color: !control.enabled
                    ? "#070C1E"
                    : (control.isPrimary
                        ? (control.down ? "#9BB8DE" : "#C6D8F0")
                        : "#080E29")
            }
        }
    }
}

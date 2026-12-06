import QtQuick
import QtQuick.Controls

Button {
    id: control

    property string tone: ""
    property real uiScale: 1.0
    property real textScale: 1.0

    readonly property real sUi: Math.max(0.40, Math.min(1.50, uiScale))
    readonly property real sText: Math.max(0.40, Math.min(1.80, textScale))
    readonly property int scaledHeight: Math.max(18, Math.round(32 * sUi))
    readonly property int scaledPadX: Math.max(5, Math.round(12 * sUi))
    readonly property int scaledPadY: Math.max(2, Math.round(6 * sUi))
    readonly property int scaledRadius: Math.max(4, Math.round(9 * sUi))
    readonly property int scaledFontPx: Math.max(7, Math.round((control.font.pixelSize > 0 ? control.font.pixelSize : 12) * sText))

    readonly property bool isPrimary: tone === "primary"
        || (tone === "" && (control.highlighted || control.checked))
    readonly property bool isDanger: tone === "danger"

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(scaledHeight, implicitContentHeight + topPadding + bottomPadding)
    leftPadding: scaledPadX
    rightPadding: scaledPadX
    topPadding: scaledPadY
    bottomPadding: scaledPadY
    hoverEnabled: true

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        cursorShape: control.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    contentItem: Text {
        text: control.text
        textFormat: Text.PlainText
        font.pixelSize: control.scaledFontPx
        font.bold: control.isPrimary || control.font.bold || control.hovered
        color: control.enabled
            ? (control.isPrimary ? "#050818" : (control.isDanger || control.hovered ? "#FFFFFF" : "#EAF2FF"))
            : "#8FA8CC"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        opacity: control.enabled ? 1.0 : 0.65
    }

    background: Rectangle {
        y: control.down ? 1 : 0
        implicitWidth: Math.max(36, Math.round(76 * control.sUi))
        implicitHeight: control.scaledHeight
        radius: control.scaledRadius
        opacity: control.enabled ? 1.0 : 0.48
        border.width: 1
        border.color: control.isPrimary
            ? "#00E5FF"
            : ((control.hovered || control.visualFocus || control.activeFocus) ? "#00E5FF" : "#4A669C")

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: {
                    if (control.isDanger) {
                        return control.down ? "#9f1239" : (control.hovered ? "#e11d48" : "#be123c")
                    }
                    if (control.isPrimary) {
                        return control.down ? "#D4E4F8" : (control.hovered ? "#FFFFFF" : "#EAF2FF")
                    }
                    return control.down ? "#0B1233" : (control.hovered ? "#1D2F70" : "#142152")
                }
            }
            GradientStop {
                position: 1.0
                color: {
                    if (control.isDanger) {
                        return control.down ? "#6b0f2a" : (control.hovered ? "#9f1239" : "#881337")
                    }
                    if (control.isPrimary) {
                        return control.down ? "#AFC7E6" : (control.hovered ? "#D6ECFF" : "#C6D8F0")
                    }
                    return control.down ? "#060A20" : (control.hovered ? "#101B4A" : "#0A1132")
                }
            }
        }
    }
}

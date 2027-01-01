import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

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

    readonly property color themeBg: Kirigami.Theme.backgroundColor
    readonly property color themeAltBg: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeText: Kirigami.Theme.textColor
    readonly property color themeSubtext: Kirigami.Theme.disabledTextColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeBorder: Qt.rgba(themeAccent.r, themeAccent.g, themeAccent.b, 0.35)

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
            ? (control.isPrimary ? control.themeBg : (control.isDanger ? "#FFFFFF" : control.themeText))
            : control.themeSubtext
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
        border.color: control.isDanger
            ? "#E11D48"
            : ((control.isPrimary || control.hovered || control.visualFocus || control.activeFocus) ? control.themeAccent : control.themeBorder)

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: {
                    if (control.isDanger) {
                        return control.down ? "#9F1239" : (control.hovered ? "#E11D48" : "#BE123C")
                    }
                    if (control.isPrimary) {
                        return control.down ? Qt.darker(control.themeAccent, 1.1) : (control.hovered ? Qt.lighter(control.themeAccent, 1.2) : Qt.lighter(control.themeAccent, 1.08))
                    }
                    return control.down ? control.themeBg : (control.hovered ? Qt.lighter(control.themeAltBg, 1.2) : control.themeAltBg)
                }
            }
            GradientStop {
                position: 1.0
                color: {
                    if (control.isDanger) {
                        return control.down ? "#6B0F2A" : (control.hovered ? "#9F1239" : "#881337")
                    }
                    if (control.isPrimary) {
                        return control.down ? Qt.darker(control.themeAccent, 1.25) : control.themeAccent
                    }
                    return control.down ? Qt.darker(control.themeBg, 1.1) : control.themeBg
                }
            }
        }
    }
}

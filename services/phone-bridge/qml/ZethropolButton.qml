import QtQuick
import QtQuick.Controls

Button {
    id: control

    property string tone: ""

    readonly property bool isPrimary: tone === "primary"
        || (tone === "" && (control.highlighted || control.checked))
    readonly property bool isDanger: tone === "danger"
    readonly property var w: control.Window.window
    readonly property color cAccent: w && w.accent !== undefined ? w.accent : "#38BDF8"
    readonly property color cAccentText: w && w.accentText !== undefined ? w.accentText : "#06101D"
    readonly property color cCardAlt: w && w.bgCardAlt !== undefined ? w.bgCardAlt : "#101D38"
    readonly property color cCard: w && w.bgCard !== undefined ? w.bgCard : "#0E172A"
    readonly property color cBorder: w && w.borderSubtle !== undefined ? w.borderSubtle : "#1F3256"
    readonly property color cText: w && w.textPrimary !== undefined ? w.textPrimary : "#F1F5F9"
    readonly property color cMuted: w && w.textSecondary !== undefined ? w.textSecondary : "#94A3B8"

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(32, implicitContentHeight + topPadding + bottomPadding)
    leftPadding: 12
    rightPadding: 12
    topPadding: 6
    bottomPadding: 6
    hoverEnabled: true

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        cursorShape: control.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    contentItem: Text {
        text: control.text
        textFormat: Text.PlainText
        font.pixelSize: control.font.pixelSize > 0 ? control.font.pixelSize : 12
        font.bold: control.isPrimary || control.font.bold || control.hovered
        color: !control.enabled ? control.cMuted
            : (control.isPrimary ? control.cAccentText : (control.isDanger ? "#FFFFFF" : control.cText))
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        opacity: control.enabled ? 1.0 : 0.65
    }

    background: Rectangle {
        id: btnBg
        y: control.down ? 1 : 0
        implicitWidth: 72
        implicitHeight: 32
        radius: 8
        opacity: control.enabled ? 1.0 : 0.48
        color: {
            if (control.isDanger) return control.down ? "#991B1B" : (control.hovered ? "#EF4444" : "#DC2626")
            if (control.isPrimary) return control.down ? Qt.darker(control.cAccent, 1.15) : (control.hovered ? Qt.lighter(control.cAccent, 1.12) : control.cAccent)
            return control.down ? control.cCard : (control.hovered ? Qt.lighter(control.cCardAlt, 1.18) : control.cCardAlt)
        }
        border.width: 1
        border.color: (control.hovered || control.visualFocus || control.activeFocus || control.isPrimary)
            ? (control.isDanger ? "#FCA5A5" : control.cAccent)
            : control.cBorder
    }
}

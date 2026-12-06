import QtQuick
import QtQuick.Controls

TextField {
    id: control

    color: control.enabled ? ZepicaTheme.textPrimary : ZepicaTheme.textSecondary
    placeholderTextColor: ZepicaTheme.textSecondary
    selectionColor: ZepicaTheme.accentCobalt
    selectedTextColor: "#FFFFFF"
    font.pixelSize: 12
    leftPadding: 10
    rightPadding: 10
    topPadding: 7
    bottomPadding: 7
    implicitHeight: ZepicaTheme.controlHeight

    background: Item {
        Rectangle {
            visible: control.enabled && control.activeFocus
            anchors.fill: inputRect
            anchors.margins: -2
            radius: inputRect.radius + 2
            color: "transparent"
            border.width: 2
            border.color: ZepicaTheme.cyanGlowSubtle
        }

        Rectangle {
            id: inputRect
            anchors.fill: parent
            radius: ZepicaTheme.radiusSm
            color: control.enabled ? ZepicaTheme.bgInput : ZepicaTheme.bgInputDisabled
            border.width: 1
            border.color: (control.enabled && control.activeFocus) ? ZepicaTheme.borderFocus : ZepicaTheme.borderSubtle
        }
    }
}

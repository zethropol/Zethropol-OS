import QtQuick
import QtQuick.Controls

TextArea {
    id: control

    color: control.enabled ? ZepicaTheme.textPrimary : ZepicaTheme.textSecondary
    placeholderTextColor: ZepicaTheme.textSecondary
    selectionColor: ZepicaTheme.accentCobalt
    selectedTextColor: "#FFFFFF"
    font.pixelSize: 13
    wrapMode: TextArea.Wrap
    padding: 10

    background: Item {
        Rectangle {
            visible: control.enabled && control.activeFocus
            anchors.fill: areaRect
            anchors.margins: -2
            radius: areaRect.radius + 2
            color: "transparent"
            border.width: 2
            border.color: ZepicaTheme.cyanGlowSubtle
        }

        Rectangle {
            id: areaRect
            anchors.fill: parent
            radius: ZepicaTheme.radiusSm
            color: control.enabled ? ZepicaTheme.bgInput : ZepicaTheme.bgInputDisabled
            border.width: 1
            border.color: (control.enabled && control.activeFocus) ? ZepicaTheme.borderFocus : ZepicaTheme.borderSubtle
        }
    }
}

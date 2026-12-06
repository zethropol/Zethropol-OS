import QtQuick
import QtQuick.Controls

SpinBox {
    id: control

    implicitHeight: ZepicaTheme.controlHeight
    font.pixelSize: 12

    contentItem: TextInput {
        z: 2
        text: control.textFromValue(control.value, control.locale)
        font: control.font
        color: control.enabled ? ZepicaTheme.textPrimary : ZepicaTheme.textSecondary
        selectionColor: ZepicaTheme.accentCobalt
        selectedTextColor: "#FFFFFF"
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
    }

    up.indicator: Rectangle {
        x: control.mirrored ? 0 : parent.width - width
        height: parent.height
        implicitWidth: 28
        implicitHeight: ZepicaTheme.controlHeight
        radius: ZepicaTheme.radiusSm
        color: control.up.pressed ? ZepicaTheme.darkChromePressedTop
             : (control.up.hovered ? ZepicaTheme.darkChromeHoverTop : ZepicaTheme.darkChromeTop)
        border.width: 1
        border.color: control.up.hovered ? ZepicaTheme.accentPrimary : ZepicaTheme.borderSubtle

        Text {
            text: "+"
            textFormat: Text.PlainText
            font.pixelSize: 13
            font.bold: true
            color: control.enabled ? ZepicaTheme.accentPrimary : ZepicaTheme.textMuted
            anchors.centerIn: parent
        }
    }

    down.indicator: Rectangle {
        x: control.mirrored ? parent.width - width : 0
        height: parent.height
        implicitWidth: 28
        implicitHeight: ZepicaTheme.controlHeight
        radius: ZepicaTheme.radiusSm
        color: control.down.pressed ? ZepicaTheme.darkChromePressedTop
             : (control.down.hovered ? ZepicaTheme.darkChromeHoverTop : ZepicaTheme.darkChromeTop)
        border.width: 1
        border.color: control.down.hovered ? ZepicaTheme.accentPrimary : ZepicaTheme.borderSubtle

        Text {
            text: "-"
            textFormat: Text.PlainText
            font.pixelSize: 13
            font.bold: true
            color: control.enabled ? ZepicaTheme.accentPrimary : ZepicaTheme.textMuted
            anchors.centerIn: parent
        }
    }

    background: Rectangle {
        implicitWidth: 110
        implicitHeight: ZepicaTheme.controlHeight
        radius: ZepicaTheme.radiusSm
        color: control.enabled ? ZepicaTheme.bgInput : ZepicaTheme.bgInputDisabled
        border.width: 1
        border.color: (control.enabled && control.activeFocus) ? ZepicaTheme.borderFocus : ZepicaTheme.borderSubtle
    }
}

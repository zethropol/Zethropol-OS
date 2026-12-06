import QtQuick
import QtQuick.Controls

Button {
    id: control

    // Variants: "primary" (Polished Chrome), "" / "secondary" (Dark Chrome), "tertiary" (Minimal), "danger"
    property string tone: ""

    readonly property bool isPrimary: tone === "primary"
    readonly property bool isTertiary: tone === "tertiary"
    readonly property bool isDanger: tone === "danger"
    readonly property bool isSelected: (tone === "" || tone === "secondary") && (control.highlighted || control.checked)
    readonly property bool isSecondary: !isPrimary && !isTertiary && !isDanger
    readonly property int cornerRadius: implicitHeight >= 38 ? ZepicaTheme.radiusMd : ZepicaTheme.radiusSm

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(ZepicaTheme.controlHeight, implicitContentHeight + topPadding + bottomPadding)
    leftPadding: 13
    rightPadding: 13
    topPadding: 7
    bottomPadding: 7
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
        font.weight: control.isPrimary ? Font.DemiBold : (control.isSelected || control.font.bold ? Font.DemiBold : Font.Normal)
        color: {
            if (!control.enabled) {
                return control.isPrimary ? ZepicaTheme.textOnChromeDisabled : ZepicaTheme.textMuted
            }
            if (control.isPrimary) return ZepicaTheme.textOnChrome
            if (control.isDanger) return "#FFFFFF"
            if (control.isTertiary) return control.hovered ? ZepicaTheme.textPrimary : ZepicaTheme.textSecondary
            if (control.isSelected) return ZepicaTheme.accentPrimary
            return control.hovered ? ZepicaTheme.textPrimary : ZepicaTheme.accentPrimary
        }
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Item {
        implicitWidth: 80
        implicitHeight: ZepicaTheme.controlHeight

        // Controlled outer cyan glow (off when disabled or tertiary)
        Rectangle {
            visible: control.enabled && !control.isTertiary && !control.isDanger
                     && (control.isPrimary || control.hovered || control.isSelected || control.activeFocus)
            anchors.fill: btnBody
            anchors.margins: -2
            radius: btnBody.radius + 2
            color: "transparent"
            border.width: 2
            border.color: (control.hovered || control.activeFocus)
                ? ZepicaTheme.cyanGlowHover
                : ZepicaTheme.cyanGlowSubtle
        }

        Rectangle {
            id: btnBody
            anchors.fill: parent
            y: !control.enabled ? 0 : (control.down ? 1 : (control.hovered && control.isPrimary ? -1 : 0))
            scale: (control.enabled && control.down) ? 0.985 : 1.0
            radius: control.cornerRadius
            border.width: control.isTertiary ? 0 : 1
            border.color: {
                if (!control.enabled) return ZepicaTheme.borderSubtle
                if (control.isDanger) return ZepicaTheme.dangerBorder
                if (control.isPrimary) return control.hovered ? ZepicaTheme.accentPrimary : Qt.rgba(0.0, 0.898, 1.0, 0.55)
                if (control.isSelected || control.hovered || control.activeFocus) return ZepicaTheme.accentPrimary
                return ZepicaTheme.borderStrong
            }
            color: {
                if (control.isTertiary) {
                    return (control.enabled && control.hovered) ? Qt.rgba(0.07, 0.11, 0.24, 0.65) : "transparent"
                }
                if (!control.enabled && control.isSecondary) return ZepicaTheme.darkChromeDisabled
                return "transparent"
            }

            gradient: control.isTertiary ? null : (control.isPrimary ? polishedChromeGrad : (control.isDanger ? dangerGrad : darkChromeGrad))

            Gradient {
                id: polishedChromeGrad
                GradientStop {
                    position: 0.0
                    color: !control.enabled ? ZepicaTheme.chromeDisabledTop
                         : (control.down ? ZepicaTheme.chromePressedTop
                         : (control.hovered ? ZepicaTheme.chromeHoverTop : ZepicaTheme.chromeTop))
                }
                GradientStop {
                    position: 0.45
                    color: !control.enabled ? ZepicaTheme.chromeDisabledTop
                         : (control.down ? ZepicaTheme.chromePressedTop
                         : (control.hovered ? ZepicaTheme.chromeHoverMid : ZepicaTheme.chromeMid))
                }
                GradientStop {
                    position: 1.0
                    color: !control.enabled ? ZepicaTheme.chromeDisabledBot
                         : (control.down ? ZepicaTheme.chromePressedBot
                         : (control.hovered ? ZepicaTheme.chromeHoverBot : ZepicaTheme.chromeBot))
                }
            }

            Gradient {
                id: darkChromeGrad
                GradientStop {
                    position: 0.0
                    color: !control.enabled ? ZepicaTheme.darkChromeDisabled
                         : (control.down ? ZepicaTheme.darkChromePressedTop
                         : (control.hovered || control.isSelected ? ZepicaTheme.darkChromeHoverTop : ZepicaTheme.darkChromeTop))
                }
                GradientStop {
                    position: 1.0
                    color: !control.enabled ? ZepicaTheme.darkChromeDisabled
                         : (control.down ? ZepicaTheme.darkChromePressedBot
                         : (control.hovered || control.isSelected ? ZepicaTheme.darkChromeHoverBot : ZepicaTheme.darkChromeBot))
                }
            }

            Gradient {
                id: dangerGrad
                GradientStop {
                    position: 0.0
                    color: !control.enabled ? ZepicaTheme.dangerDisabledTop
                         : (control.down ? ZepicaTheme.dangerPressed
                         : (control.hovered ? ZepicaTheme.dangerHover : ZepicaTheme.danger))
                }
                GradientStop {
                    position: 1.0
                    color: !control.enabled ? ZepicaTheme.dangerDisabledBot : ZepicaTheme.dangerGradBot
                }
            }

            // Specular top sheen for metallic surfaces
            Rectangle {
                visible: control.enabled && !control.isTertiary
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.topMargin: 1
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                height: 1
                radius: 0.5
                color: control.isPrimary ? ZepicaTheme.chromeHighlight : Qt.rgba(0.0, 0.898, 1.0, 0.25)
            }
        }
    }
}

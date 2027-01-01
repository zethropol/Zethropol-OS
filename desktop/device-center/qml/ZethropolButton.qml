import QtQuick
import QtQuick.Controls
import QtQuick.Effects

Button {
    id: control

    property string tone: "secondary" // "primary" | "secondary" | "danger"
    readonly property bool isPrimary: tone === "primary"
    readonly property bool isDanger: tone === "danger"
    readonly property bool amberMode: ApplicationWindow.window && ApplicationWindow.window.amberMode === true
    readonly property bool slateMode: ApplicationWindow.window && ApplicationWindow.window.slateMode === true
    readonly property color accentColor: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color borderNormal: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")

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
            ? "#78869B"
            : (control.isPrimary ? "#FFFFFF" : (control.hovered ? "#FFFFFF" : (control.slateMode ? "#E2E7EE" : (control.amberMode ? "#E7D5C9" : "#EAF2FF"))))
    }

    background: Rectangle {
        id: btnBg
        radius: 9
        border.width: 1
        border.color: !control.enabled
            ? "#36404E"
            : (control.isPrimary
                ? control.accentColor
                : (control.isDanger
                    ? "#EF4444"
                    : (control.hovered ? control.accentColor : control.borderNormal)))
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: !control.enabled
                    ? "#1E2530"
                    : (control.isPrimary
                        ? (control.slateMode
                            ? (control.down ? "#4A91A0" : (control.hovered ? "#6FB8C7" : "#5BA8B8"))
                            : (control.amberMode
                                ? (control.down ? "#B45309" : (control.hovered ? "#F59E0B" : "#D97706"))
                                : (control.down ? "#0284C7" : (control.hovered ? "#38BDF8" : "#0EA5E9"))))
                        : (control.slateMode
                            ? (control.down ? "#252C36" : (control.hovered ? "#424E60" : "#36404E"))
                            : (control.amberMode
                                ? (control.down ? "#140D0A" : (control.hovered ? "#2B1D16" : "#1B1412"))
                                : (control.down ? "#080E29" : (control.hovered ? "#17275E" : "#0E173D")))))
            }
            GradientStop {
                position: 1.0
                color: !control.enabled
                    ? "#181E27"
                    : (control.isPrimary
                        ? (control.slateMode ? "#3E7D8B" : (control.amberMode ? "#92400E" : "#1D4ED8"))
                        : (control.slateMode ? "#2E3744" : (control.amberMode ? "#120D0B" : "#080E29")))
            }
        }
        layer.enabled: control.isPrimary || control.hovered
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.65
            shadowVerticalOffset: 3
            shadowColor: control.slateMode ? "#47141A22" : (control.amberMode ? "#4AD97706" : "#4538BDF8")
        }
    }
}

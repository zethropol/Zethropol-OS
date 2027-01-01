import QtQuick
import QtQuick.Controls
import org.kde.kirigami as Kirigami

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
            ? (control.isPrimary ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor)
            : Kirigami.Theme.disabledTextColor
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
            ? Kirigami.Theme.highlightColor
            : ((control.hovered || control.activeFocus)
                ? Kirigami.Theme.highlightColor
                : Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45))

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: control.isPrimary
                    ? (control.down ? Qt.darker(Kirigami.Theme.highlightColor, 1.15) : (control.hovered ? Qt.lighter(Kirigami.Theme.highlightColor, 1.15) : Kirigami.Theme.highlightColor))
                    : (control.down ? Kirigami.Theme.backgroundColor : (control.hovered ? Qt.lighter(Kirigami.Theme.alternateBackgroundColor, 1.18) : Kirigami.Theme.alternateBackgroundColor))
            }
            GradientStop {
                position: 1.0
                color: control.isPrimary
                    ? Qt.darker(Kirigami.Theme.highlightColor, 1.12)
                    : Kirigami.Theme.backgroundColor
            }
        }
    }
}

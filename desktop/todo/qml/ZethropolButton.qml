import QtQuick
import QtQuick.Controls

Button {
    id: control

    // Optional explicit tone: "", "primary", "secondary", "danger"
    // When empty, automatically promotes highlighted/checked buttons to "primary".
    property string tone: ""

    readonly property bool isPrimary: tone === "primary"
        || (tone === "" && (control.highlighted || control.checked))
    readonly property bool isDanger: tone === "danger"

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(34, implicitContentHeight + topPadding + bottomPadding)
    leftPadding: 14
    rightPadding: 14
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
        font.bold: control.isPrimary || control.font.bold || control.hovered
        color: control.enabled
            ? (control.isPrimary || control.isDanger || control.hovered ? "#FFFFFF" : "#E6F1FF")
            : "#B8D8FF"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        opacity: control.enabled ? 1.0 : 0.65
    }

    background: Rectangle {
        id: btnBg
        y: control.down ? 1 : 0
        implicitWidth: 88
        implicitHeight: 34
        radius: 9
        opacity: control.enabled ? 1.0 : 0.48
        border.width: 1
        border.color: (control.hovered || control.visualFocus || control.activeFocus)
            ? Qt.rgba(1, 1, 1, 0.85)
            : Qt.rgba(1, 1, 1, 0.50)

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop {
                position: 0.0
                color: {
                    if (control.isDanger) {
                        return control.down ? "#9f1239" : (control.hovered ? "#e11d48" : "#be123c")
                    }
                    if (control.isPrimary) {
                        if (control.checked && control.tone === "") {
                            return control.down ? "#1E5FCC" : (control.hovered ? "#4C91FF" : "#2979FF")
                        }
                        return control.down ? "#00B8D4" : (control.hovered ? "#33ECFF" : "#00E5FF")
                    }
                    return control.down ? "#0D1438" : (control.hovered ? "#1D2B6E" : "#131C4A")
                }
            }
            GradientStop {
                position: 1.0
                color: {
                    if (control.isDanger) {
                        return control.down ? "#6b0f2a" : (control.hovered ? "#9f1239" : "#881337")
                    }
                    if (control.isPrimary) {
                        if (control.checked && control.tone === "") {
                            return control.down ? "#5B32CC" : (control.hovered ? "#936BFF" : "#7C4DFF")
                        }
                        return control.down ? "#1E5FCC" : (control.hovered ? "#4C91FF" : "#2979FF")
                    }
                    return control.down ? "#060A20" : (control.hovered ? "#111B4D" : "#0A1030")
                }
            }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 1
            anchors.leftMargin: 6
            anchors.rightMargin: 6
            height: 1
            radius: 0.5
            color: control.isPrimary
                ? Qt.rgba(1, 1, 1, 0.34)
                : Qt.rgba(1, 1, 1, 0.16)
        }
    }
}

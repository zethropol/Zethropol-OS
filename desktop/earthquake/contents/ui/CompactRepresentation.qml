import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: compactRoot

    required property var quakeModel
    signal toggleRequested()

    implicitWidth: compactPill.implicitWidth + 8
    implicitHeight: Math.max(30, compactPill.implicitHeight + 4)

    Rectangle {
        id: compactPill
        anchors.centerIn: parent
        implicitWidth: pillRow.implicitWidth + 16
        implicitHeight: 30
        radius: 9
        border.width: 1
        border.color: compactMouse.containsMouse ? Kirigami.Theme.highlightColor : Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.55)

        gradient: Gradient {
            orientation: Gradient.Vertical
            GradientStop { position: 0.0; color: compactMouse.containsMouse ? Qt.lighter(Kirigami.Theme.alternateBackgroundColor, 1.15) : Kirigami.Theme.alternateBackgroundColor }
            GradientStop { position: 1.0; color: Kirigami.Theme.backgroundColor }
        }

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            height: 1
            color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.16)
        }

        RowLayout {
            id: pillRow
            anchors.centerIn: parent
            spacing: 6

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: (compactRoot.quakeModel && compactRoot.quakeModel.maxMagnitude24h >= 5.0)
                    ? "#EF4444"
                    : ((compactRoot.quakeModel && compactRoot.quakeModel.maxMagnitude24h >= 4.0)
                        ? "#F59E0B"
                        : Kirigami.Theme.highlightColor)
            }

            Text {
                objectName: "compactQuakeLabel"
                text: "Deprem (" + (compactRoot.quakeModel ? compactRoot.quakeModel.total24h : 0)
                      + (compactRoot.quakeModel && compactRoot.quakeModel.truncated24h ? "+" : "") + ")"
                      + (compactRoot.quakeModel && compactRoot.quakeModel.maxMagnitude24h >= 4.0
                         ? (" • M" + compactRoot.quakeModel.maxMagnitude24h.toFixed(1))
                         : "")
                textFormat: Text.PlainText
                color: Kirigami.Theme.textColor
                font.pixelSize: 12
                font.bold: true
            }
        }

        MouseArea {
            id: compactMouse
            objectName: "compactQuakeMouse"
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: compactRoot.toggleRequested()
        }

        ToolTip.visible: compactMouse.containsMouse
        ToolTip.delay: 400
        ToolTip.text: {
            if (!compactRoot.quakeModel) {
                return "Türkiye Deprem Takip"
            }
            const total = compactRoot.quakeModel.total24h
            const maxMag = compactRoot.quakeModel.maxMagnitude24h
            const m4 = compactRoot.quakeModel.m4PlusCount24h
            return "Son 24 saat: " + total + " deprem • En büyük: "
                + (maxMag > 0 ? ("M" + maxMag.toFixed(1)) : "—")
                + " • M ≥ 4.0: " + m4
        }
    }
}

import QtQuick
import QtQuick.Controls

Rectangle {
    id: pill
    property string text: ""
    property string tone: "info" // "ok" | "info" | "warn" | "danger"

    readonly property color dotColor: tone === "ok"
        ? "#22D3EE"
        : (tone === "warn" ? "#F59E0B" : (tone === "danger" ? "#F87171" : "#38BDF8"))

    implicitWidth: row.implicitWidth + 20
    implicitHeight: 28
    radius: 14
    color: "#0E1E3D"
    border.width: 1
    border.color: Qt.rgba(dotColor.r, dotColor.g, dotColor.b, 0.45)

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 7

        Rectangle {
            width: 7
            height: 7
            radius: 3.5
            anchors.verticalCenter: parent.verticalCenter
            color: pill.dotColor
        }

        Label {
            anchors.verticalCenter: parent.verticalCenter
            text: pill.text
            color: "#E2F0FF"
            font.pixelSize: 11
            font.bold: true
        }
    }
}

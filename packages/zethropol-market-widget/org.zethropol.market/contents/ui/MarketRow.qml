import QtQuick
import QtQuick.Layouts

Item {
    id: row
    property string symbol
    property string title
    property string value: "—"
    property string subValue: ""
    property color accent: "#00E5FF"
    property real unit: 12
    property bool stale: false

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.minimumHeight: unit * 2.2

    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: row.unit * 0.5
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#0E173D" }
            GradientStop { position: 1.0; color: "#080E29" }
        }
        border.width: 1
        border.color: "#29458C"
    }
    Rectangle {
        width: Math.max(3, row.unit * 0.25); radius: width / 2; color: row.accent
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: row.unit * 0.4 }
    }
    RowLayout {
        anchors { fill: parent; leftMargin: row.unit * 1.0; rightMargin: row.unit * 0.7 }
        spacing: row.unit * 0.5
        ColumnLayout {
            spacing: 0
            Text { text: row.symbol; color: row.accent; font.bold: true; font.pixelSize: row.unit * 1.15 }
            Text { text: row.title; color: "#B8D8FF"; font.pixelSize: row.unit * 0.75 }
        }
        Item { Layout.fillWidth: true }
        ColumnLayout {
            spacing: 0
            Text {
                Layout.alignment: Qt.AlignRight
                text: row.value; color: row.stale ? "#FFD54F" : "#FFFFFF"
                font.bold: true; font.pixelSize: row.unit * 1.3
            }
            Text {
                Layout.alignment: Qt.AlignRight
                visible: row.subValue !== ""
                text: row.subValue; color: "#8C9EFF"; font.pixelSize: row.unit * 0.8
            }
        }
    }
}

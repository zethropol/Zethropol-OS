import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: row
    property string symbol
    property string title
    property string value: "—"
    property string subValue: ""
    property color accent: Kirigami.Theme.highlightColor
    property real unit: 12
    property bool stale: false

    Layout.fillWidth: true
    Layout.fillHeight: true
    Layout.minimumHeight: unit * 2.1

    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: row.unit * 0.5
        gradient: Gradient {
            GradientStop { position: 0.0; color: Kirigami.Theme.alternateBackgroundColor }
            GradientStop { position: 1.0; color: Kirigami.Theme.backgroundColor }
        }
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.35)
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
            Text { text: row.title; color: Kirigami.Theme.disabledTextColor; font.pixelSize: row.unit * 0.75 }
        }
        Item { Layout.fillWidth: true }
        ColumnLayout {
            spacing: 0
            Text {
                Layout.alignment: Qt.AlignRight
                text: row.value; color: row.stale ? "#FFD54F" : Kirigami.Theme.textColor
                font.bold: true; font.pixelSize: row.unit * 1.3
            }
            Text {
                Layout.alignment: Qt.AlignRight
                visible: row.subValue !== ""
                text: row.subValue; color: Kirigami.Theme.disabledTextColor; font.pixelSize: row.unit * 0.8
            }
        }
    }
}

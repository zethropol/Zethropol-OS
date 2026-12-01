import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: card

    required property int index
    required property string taskId
    required property string title
    required property string notes
    required property string priority
    required property string priorityLabel
    required property string dueDate
    required property string tag
    required property bool completed

    signal toggleRequested(string taskId)
    signal editRequested(string taskId)
    signal deleteRequested(string taskId, string title)

    readonly property color priorityAccent: {
        if (priority === "high") return "#FF4D8D"
        if (priority === "low") return "#00E5FF"
        return "#2979FF"
    }

    implicitHeight: contentRow.implicitHeight + 24
    radius: 12
    color: completed ? "#080D26" : "#0A1030"
    border.width: 1
    border.color: hoverHandler.hovered ? "#2979FF" : "#1F3370"

    HoverHandler {
        id: hoverHandler
    }

    // Left priority accent strip
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: 1
        anchors.topMargin: 8
        anchors.bottomMargin: 8
        width: 4
        radius: 2
        color: card.completed ? "#334785" : card.priorityAccent
    }

    RowLayout {
        id: contentRow
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 14
        anchors.topMargin: 12
        anchors.bottomMargin: 12
        spacing: 12

        // Custom Neon Checkbox
        Rectangle {
            id: checkBoxVisual
            objectName: "taskCheckbox_" + card.index
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 2
            width: 24
            height: 24
            radius: 7
            border.width: 1.5
            border.color: card.completed ? "#00E5FF" : (checkMouse.containsMouse ? "#00E5FF" : "#4E6AB8")
            gradient: Gradient {
                GradientStop { position: 0.0; color: card.completed ? "#00E5FF" : "#101945" }
                GradientStop { position: 1.0; color: card.completed ? "#2979FF" : "#070C24" }
            }

            Text {
                anchors.centerIn: parent
                text: "✓"
                visible: card.completed
                color: "#FFFFFF"
                font.pixelSize: 14
                font.bold: true
            }

            MouseArea {
                id: checkMouse
                objectName: "taskCheckboxMouse_" + card.index
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: card.toggleRequested(card.taskId)
            }
        }

        // Task Details
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    objectName: "taskTitle_" + card.index
                    Layout.fillWidth: true
                    text: card.title
                    textFormat: Text.PlainText
                    color: card.completed ? "#84A3D9" : "#FFFFFF"
                    font.pixelSize: 15
                    font.bold: !card.completed
                    font.strikeout: card.completed
                    wrapMode: Text.WordWrap
                }

                // Priority badge
                Rectangle {
                    radius: 6
                    color: card.priority === "high"
                        ? "#361233"
                        : (card.priority === "low" ? "#0B2942" : "#112457")
                    border.width: 1
                    border.color: card.priorityAccent
                    implicitWidth: priorityText.implicitWidth + 14
                    implicitHeight: 22

                    Text {
                        id: priorityText
                        anchors.centerIn: parent
                        text: card.priorityLabel
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }

            Text {
                visible: card.notes.length > 0
                Layout.fillWidth: true
                text: card.notes
                textFormat: Text.PlainText
                color: card.completed ? "#6F88B8" : "#B8D8FF"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }

            RowLayout {
                visible: card.dueDate.length > 0 || card.tag.length > 0
                spacing: 8

                Rectangle {
                    visible: card.dueDate.length > 0
                    radius: 6
                    color: "#0F1A47"
                    border.width: 1
                    border.color: "#284494"
                    implicitWidth: dueLbl.implicitWidth + 14
                    implicitHeight: 22

                    Text {
                        id: dueLbl
                        anchors.centerIn: parent
                        text: "Son Tarih: " + card.dueDate
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 11
                    }
                }

                Rectangle {
                    visible: card.tag.length > 0
                    radius: 6
                    color: "#1B164F"
                    border.width: 1
                    border.color: "#7C4DFF"
                    implicitWidth: tagLbl.implicitWidth + 14
                    implicitHeight: 22

                    Text {
                        id: tagLbl
                        anchors.centerIn: parent
                        text: "#" + card.tag
                        textFormat: Text.PlainText
                        color: "#E0D4FF"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }
            }
        }

        // Action buttons
        RowLayout {
            Layout.alignment: Qt.AlignVCenter
            spacing: 8

            ZethropolButton {
                objectName: "taskEditButton_" + card.index
                text: "Düzenle"
                tone: "secondary"
                implicitHeight: 32
                onClicked: card.editRequested(card.taskId)
            }

            ZethropolButton {
                objectName: "taskDeleteButton_" + card.index
                text: "Sil"
                tone: "danger"
                implicitHeight: 32
                onClicked: card.deleteRequested(card.taskId, card.title)
            }
        }
    }
}

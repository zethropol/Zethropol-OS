import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property var controller: null

    implicitWidth: 360
    implicitHeight: toastColumn.implicitHeight
    visible: toastRepeater.count > 0

    ColumnLayout {
        id: toastColumn
        anchors.fill: parent
        spacing: 8

        Repeater {
            id: toastRepeater
            model: root.controller ? root.controller.toastModel : null

            delegate: Rectangle {
                required property string eventId
                required property int severity
                required property string title
                required property string body
                required property int groupCount
                required property bool persistent

                Layout.fillWidth: true
                implicitHeight: toastContent.implicitHeight + 20
                radius: 10
                color: severity === 2 ? "#2b0f16" : "#111b38"
                border.color: severity === 2 ? "#ef4444" : (severity === 1 ? "#f59e0b" : "#38bdf8")
                border.width: severity === 2 ? 2 : 1

                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.NoButton
                    onEntered: {
                        if (root.controller) {
                            root.controller.setNotificationToastHovered(eventId, true)
                        }
                    }
                    onExited: {
                        if (root.controller) {
                            root.controller.setNotificationToastHovered(eventId, false)
                        }
                    }
                }

                ColumnLayout {
                    id: toastContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            text: title
                            color: "#f8fafc"
                            font.bold: true
                            font.pixelSize: severity === 2 ? 13 : 12
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }

                        Label {
                            visible: persistent
                            text: "KRİTİK"
                            color: "#fca5a5"
                            font.pixelSize: 10
                            font.bold: true
                        }

                        Button {
                            text: "×"
                            implicitWidth: 24
                            implicitHeight: 24
                            onClicked: {
                                if (root.controller) {
                                    root.controller.dismissNotificationToast(eventId)
                                }
                            }
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: body
                        color: "#cbd5e1"
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}

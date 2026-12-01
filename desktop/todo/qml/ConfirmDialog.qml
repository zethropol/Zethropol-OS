import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: confirmDialog
    objectName: "confirmActionDialog"

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(430, parent ? parent.width - 40 : 430)
    padding: 20

    property string dialogTitle: "Onay"
    property string messageText: ""
    property string confirmLabel: "Onayla"
    property string actionType: ""
    property string targetTaskId: ""

    signal confirmed(string actionType, string targetTaskId)

    function openConfirm(titleStr, msgStr, confirmStr, action, taskId) {
        dialogTitle = titleStr
        messageText = msgStr
        confirmLabel = confirmStr
        actionType = action
        targetTaskId = taskId || ""
        open()
    }

    background: Rectangle {
        radius: 14
        color: "#0A1030"
        border.width: 1
        border.color: "#7C4DFF"
    }

    header: Item {
        implicitHeight: 44
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            text: confirmDialog.dialogTitle
            textFormat: Text.PlainText
            color: "#FFFFFF"
            font.pixelSize: 16
            font.bold: true
        }
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: "#1F3370"
        }
    }

    contentItem: ColumnLayout {
        spacing: 16

        Text {
            objectName: "confirmActionMessage"
            Layout.fillWidth: true
            text: confirmDialog.messageText
            textFormat: Text.PlainText
            color: "#B8D8FF"
            font.pixelSize: 13
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Item { Layout.fillWidth: true }

            ZethropolButton {
                objectName: "confirmCancelButton"
                text: "İptal"
                tone: "secondary"
                onClicked: confirmDialog.close()
            }

            ZethropolButton {
                objectName: "confirmAcceptButton"
                text: confirmDialog.confirmLabel
                tone: "danger"
                onClicked: {
                    const act = confirmDialog.actionType
                    const tid = confirmDialog.targetTaskId
                    confirmDialog.close()
                    confirmDialog.confirmed(act, tid)
                }
            }
        }
    }
}

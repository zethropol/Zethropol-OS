import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    objectName: "activityDetailDialog"
    title: "İşlem Kaydı Ayrıntısı"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 80 : 500, 500)
    padding: 18

    property string recordEventId: ""
    property var recordTimestamp: null
    property string recordDeviceId: ""
    property string recordModule: ""
    property string recordActionType: ""
    property string recordOutcomeLabel: ""
    property int recordOutcome: 0
    property string recordPrivacyLabel: ""
    property string recordSummary: ""

    background: Rectangle {
        color: "#091029"
        border.color: "#2A448A"
        border.width: 1
        radius: 12
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: root.recordModule + " • " + root.recordActionType
            color: "#EAF2FF"
            font.pixelSize: 15
            font.bold: true
            elide: Text.ElideRight
        }

        Rectangle {
            Layout.fillWidth: true
            color: "#0E1A3D"
            border.color: "#1E336B"
            radius: 8
            implicitHeight: metaCol.implicitHeight + 16

            ColumnLayout {
                id: metaCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4

                Label {
                    text: "Zaman (UTC): " + (root.recordTimestamp ? Qt.formatDateTime(root.recordTimestamp, "yyyy-MM-dd HH:mm:ss") : "-")
                    color: "#94A3B8"
                    font.pixelSize: 11
                }
                Label {
                    text: "Cihaz: " + (root.recordDeviceId.length > 0 ? root.recordDeviceId : "Sistem")
                    color: "#CBD5E1"
                    font.pixelSize: 11
                }
                Label {
                    text: "Sonuç: " + root.recordOutcomeLabel
                    color: root.recordOutcome === 1 ? "#FCA5A5" : (root.recordOutcome === 0 ? "#4ADE80" : "#38BDF8")
                    font.pixelSize: 11
                    font.bold: true
                }
                Label {
                    text: "Gizlilik Sınıfı: " + root.recordPrivacyLabel
                    color: "#94A3B8"
                    font.pixelSize: 11
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: root.recordSummary
            color: "#E2E8F0"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                text: "Kapat"
                onClicked: root.close()
            }
        }
    }
}

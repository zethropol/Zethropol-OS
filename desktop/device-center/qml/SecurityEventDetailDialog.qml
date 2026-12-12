import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    objectName: "securityEventDetailDialog"
    title: "Güvenlik Olayı Ayrıntısı"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 80 : 520, 520)
    padding: 18

    property string eventId: ""
    property string eventTitle: ""
    property string eventDescription: ""
    property string eventDeviceId: ""
    property string eventSourceModule: ""
    property int eventSeverity: 0
    property var eventTimestamp: null

    background: Rectangle {
        color: "#091029"
        border.color: root.eventSeverity === 2 ? "#EF4444" : "#2A448A"
        border.width: root.eventSeverity === 2 ? 2 : 1
        radius: 12
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: root.eventTitle
            color: "#EAF2FF"
            font.pixelSize: 15
            font.bold: true
            wrapMode: Text.Wrap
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
                    text: "Olay Kimliği: " + root.eventId
                    color: "#94A3B8"
                    font.pixelSize: 11
                }
                Label {
                    text: "Zaman (UTC): " + (root.eventTimestamp ? Qt.formatDateTime(root.eventTimestamp, "yyyy-MM-dd HH:mm:ss") : "-")
                    color: "#94A3B8"
                    font.pixelSize: 11
                }
                Label {
                    text: "Cihaz: " + (root.eventDeviceId.length > 0 ? root.eventDeviceId : "Sistem")
                    color: "#CBD5E1"
                    font.pixelSize: 11
                }
                Label {
                    text: "Kaynak Modül: " + (root.eventSourceModule.length > 0 ? root.eventSourceModule : "Security")
                    color: "#CBD5E1"
                    font.pixelSize: 11
                }
                Label {
                    text: "Önem: " + (root.eventSeverity === 2 ? "Kritik" : (root.eventSeverity === 1 ? "Uyarı" : "Bilgi"))
                    color: root.eventSeverity === 2 ? "#FCA5A5" : (root.eventSeverity === 1 ? "#FDE68A" : "#38BDF8")
                    font.pixelSize: 11
                    font.bold: true
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: root.eventDescription
            color: "#E2E8F0"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            text: "Not: Güvenlik olayları gizlilik politikası gereği redakte edilir; ham anahtar, parola veya oturum sırrı içermez."
            color: "#64748B"
            font.pixelSize: 10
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

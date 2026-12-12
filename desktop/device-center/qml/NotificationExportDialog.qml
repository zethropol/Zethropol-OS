import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    title: "Bildirim Dışa Aktarma Onayı"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: 480
    padding: 18

    property var controller: null
    property bool securityOnly: false
    property string selectedFormat: "json"
    property bool maskSensitiveFields: true
    property var previewData: ({})
    property string lastExportResultMessage: ""

    function refreshPreview() {
        if (!root.controller) {
            previewData = ({})
            return
        }
        previewData = root.controller.previewNotificationExport(
                    selectedFormat, securityOnly, maskSensitiveFields)
    }

    onOpened: {
        lastExportResultMessage = ""
        refreshPreview()
    }

    background: Rectangle {
        color: "#0b132b"
        border.color: "#1c2541"
        border.width: 1
        radius: 12
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: root.securityOnly
                  ? "Kapsam: Yalnızca Güvenlik Günlüğü (Normal geçmişten bağımsız)"
                  : "Kapsam: Normal Bildirim Geçmişi"
            color: "#e6f1ff"
            font.bold: true
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                text: "Biçim:"
                color: "#cbd5e1"
            }
            ComboBox {
                id: formatCombo
                model: ["json", "csv"]
                currentIndex: root.selectedFormat === "csv" ? 1 : 0
                onActivated: {
                    root.selectedFormat = currentText
                    root.refreshPreview()
                }
            }
            CheckBox {
                id: maskCheck
                text: "Hassas dosya adlarını maskele"
                checked: root.maskSensitiveFields
                onToggled: {
                    root.maskSensitiveFields = checked
                    root.refreshPreview()
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            color: "#111b38"
            border.color: "#1f3460"
            radius: 8
            implicitHeight: summaryCol.implicitHeight + 16

            ColumnLayout {
                id: summaryCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4

                Label {
                    text: "Kayıt sayısı: " + (root.previewData.recordCount !== undefined ? root.previewData.recordCount : 0)
                    color: "#f8fafc"
                }
                Label {
                    text: "Güvenlik olayları dâhil mi: " + (root.previewData.includesSecurityEvents ? "Evet" : "Hayır")
                    color: "#cbd5e1"
                }
                Label {
                    text: "Hassas veri maskeleme: " + (root.maskSensitiveFields ? "Açık (Önerilen)" : "Kapalı")
                    color: root.maskSensitiveFields ? "#4ade80" : "#fbbf24"
                }
            }
        }

        Label {
            visible: root.lastExportResultMessage.length > 0
            Layout.fillWidth: true
            text: root.lastExportResultMessage
            color: "#38bdf8"
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Item { Layout.fillWidth: true }
            Button {
                text: "İptal"
                onClicked: root.close()
            }
            Button {
                text: "Onayla ve Dışa Aktar"
                onClicked: {
                    if (!root.controller) return
                    var res = root.controller.exportNotifications(
                                root.selectedFormat,
                                root.securityOnly,
                                root.maskSensitiveFields,
                                true)
                    if (res.ok) {
                        root.lastExportResultMessage = "Dışa aktarma hazır (" + res.recordCount + " kayıt, " + res.format.toUpperCase() + ")."
                    } else {
                        root.lastExportResultMessage = res.error || "Dışa aktarma başarısız."
                    }
                }
            }
        }
    }
}

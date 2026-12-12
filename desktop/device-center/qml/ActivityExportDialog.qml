import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: root
    objectName: "activityExportDialog"
    title: "İşlem Geçmişi Dışa Aktarma Onayı"
    modal: true
    anchors.centerIn: Overlay.overlay
    width: 480
    padding: 18

    property var controller: null
    property string selectedFormat: "json"
    property bool useCurrentFilters: true
    property string outputPath: ""
    property string resultMessage: ""
    property bool resultIsError: false

    onOpened: {
        resultMessage = ""
        resultIsError = false
        if (outputPath.length === 0 && controller) {
            outputPath = controller.homeDirectory() + "/zethropol_activity_history." + selectedFormat
        }
    }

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
            text: "Yalnızca normal işlem geçmişi (activity_history.json) dışa aktarılır. Güvenlik günlüğü (security_events.json) bu dışa aktarmaya dâhil edilmez."
            color: "#CBD5E1"
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label { text: "Biçim:"; color: "#EAF2FF" }
            ComboBox {
                model: ["json", "csv"]
                currentIndex: root.selectedFormat === "csv" ? 1 : 0
                onActivated: {
                    root.selectedFormat = currentText
                    if (root.controller) {
                        root.outputPath = root.controller.homeDirectory() + "/zethropol_activity_history." + currentText
                    }
                }
            }
            CheckBox {
                text: "Aktif filtreleri uygula"
                checked: root.useCurrentFilters
                onToggled: root.useCurrentFilters = checked
            }
        }

        TextField {
            Layout.fillWidth: true
            placeholderText: "Hedef dosya yolu..."
            text: root.outputPath
            onTextChanged: root.outputPath = text
        }

        Label {
            visible: root.resultMessage.length > 0
            Layout.fillWidth: true
            text: root.resultMessage
            color: root.resultIsError ? "#FCA5A5" : "#4ADE80"
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                text: "İptal"
                onClicked: root.close()
            }
            Button {
                text: "Onayla ve Dışa Aktar"
                enabled: root.controller !== null && root.outputPath.trim().length > 0
                onClicked: {
                    var res = root.controller.exportActivityHistoryConfirmed(
                                root.selectedFormat, root.outputPath.trim(), root.useCurrentFilters, true)
                    if (res.ok) {
                        root.resultIsError = false
                        root.resultMessage = res.recordCount + " kayıt " + res.format.toUpperCase() + " olarak dışa aktarıldı."
                    } else {
                        root.resultIsError = true
                        root.resultMessage = res.error || "Dışa aktarma başarısız."
                    }
                }
            }
        }
    }
}

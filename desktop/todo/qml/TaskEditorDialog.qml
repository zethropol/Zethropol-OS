import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: editorDialog
    objectName: "taskEditorDialog"

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, parent ? parent.width - 40 : 520)
    padding: 20

    property bool editMode: false
    property string editingTaskId: ""
    property string selectedPriority: "normal"

    signal submitted(bool isEdit,
                     string taskId,
                     string title,
                     string notes,
                     string priority,
                     string dueDate,
                     string tag)

    function openForCreate(initialTitle) {
        editMode = false
        editingTaskId = ""
        titleInput.text = initialTitle ? initialTitle : ""
        notesInput.text = ""
        selectedPriority = "normal"
        dueDateInput.text = ""
        tagInput.text = ""
        validationText.text = ""
        open()
        titleInput.forceActiveFocus()
    }

    function openForEdit(taskMap) {
        editMode = true
        editingTaskId = taskMap.taskId || ""
        titleInput.text = taskMap.title || ""
        notesInput.text = taskMap.notes || ""
        selectedPriority = taskMap.priority || "normal"
        dueDateInput.text = taskMap.dueDate || ""
        tagInput.text = taskMap.tag || ""
        validationText.text = ""
        open()
        titleInput.forceActiveFocus()
    }

    function trySubmit() {
        const trimmed = titleInput.text.trim()
        if (trimmed.length === 0) {
            validationText.text = "Lütfen bir görev başlığı girin."
            titleInput.forceActiveFocus()
            return
        }
        submitted(editMode,
                  editingTaskId,
                  trimmed,
                  notesInput.text.trim(),
                  selectedPriority,
                  dueDateInput.text.trim(),
                  tagInput.text.trim())
        close()
    }

    background: Rectangle {
        radius: 14
        color: "#0A1030"
        border.width: 1
        border.color: "#2979FF"
    }

    header: Item {
        implicitHeight: 46
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            text: editorDialog.editMode ? "Görevi Düzenle" : "Yeni Görev Ekle"
            textFormat: Text.PlainText
            color: "#FFFFFF"
            font.pixelSize: 17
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
        spacing: 12

        Label {
            text: "Görev Başlığı *"
            color: "#B8D8FF"
            font.pixelSize: 12
            font.bold: true
        }

        TextField {
            id: titleInput
            objectName: "editorTitleInput"
            Layout.fillWidth: true
            placeholderText: "Örn: Haftalık sistem yedeklemesini doğrula"
            placeholderTextColor: "#6B86BA"
            color: "#FFFFFF"
            font.pixelSize: 13
            padding: 10
            onAccepted: editorDialog.trySubmit()
            background: Rectangle {
                radius: 8
                color: "#050818"
                border.width: 1
                border.color: titleInput.activeFocus ? "#00E5FF" : "#1F3370"
            }
        }

        Label {
            text: "Açıklama / Not (İsteğe Bağlı)"
            color: "#B8D8FF"
            font.pixelSize: 12
            font.bold: true
        }

        TextArea {
            id: notesInput
            objectName: "editorNotesInput"
            Layout.fillWidth: true
            Layout.preferredHeight: 82
            placeholderText: "Kısa notlar veya adımlar..."
            placeholderTextColor: "#6B86BA"
            color: "#FFFFFF"
            font.pixelSize: 13
            wrapMode: TextArea.Wrap
            padding: 10
            background: Rectangle {
                radius: 8
                color: "#050818"
                border.width: 1
                border.color: notesInput.activeFocus ? "#00E5FF" : "#1F3370"
            }
        }

        Label {
            text: "Öncelik"
            color: "#B8D8FF"
            font.pixelSize: 12
            font.bold: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ZethropolButton {
                objectName: "editorPriorityLow"
                Layout.fillWidth: true
                text: "Düşük"
                checkable: true
                checked: editorDialog.selectedPriority === "low"
                onClicked: editorDialog.selectedPriority = "low"
            }

            ZethropolButton {
                objectName: "editorPriorityNormal"
                Layout.fillWidth: true
                text: "Normal"
                checkable: true
                checked: editorDialog.selectedPriority === "normal"
                onClicked: editorDialog.selectedPriority = "normal"
            }

            ZethropolButton {
                objectName: "editorPriorityHigh"
                Layout.fillWidth: true
                text: "Yüksek"
                checkable: true
                checked: editorDialog.selectedPriority === "high"
                onClicked: editorDialog.selectedPriority = "high"
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: "Son Tarih (İsteğe Bağlı)"
                    color: "#B8D8FF"
                    font.pixelSize: 12
                    font.bold: true
                }

                TextField {
                    id: dueDateInput
                    objectName: "editorDueDateInput"
                    Layout.fillWidth: true
                    placeholderText: "YYYY-AA-GG (örn. 2026-12-15)"
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    padding: 10
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: dueDateInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: "Etiket (İsteğe Bağlı)"
                    color: "#B8D8FF"
                    font.pixelSize: 12
                    font.bold: true
                }

                TextField {
                    id: tagInput
                    objectName: "editorTagInput"
                    Layout.fillWidth: true
                    placeholderText: "Örn: İş, Kişisel, Sistem"
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    padding: 10
                    onAccepted: editorDialog.trySubmit()
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: tagInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }
        }

        Text {
            id: validationText
            visible: text.length > 0
            color: "#FF6B9D"
            font.pixelSize: 12
            font.bold: true
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            spacing: 10

            Item { Layout.fillWidth: true }

            ZethropolButton {
                objectName: "editorCancelButton"
                text: "Vazgeç"
                tone: "secondary"
                onClicked: editorDialog.close()
            }

            ZethropolButton {
                objectName: "editorSaveButton"
                text: editorDialog.editMode ? "Değişiklikleri Kaydet" : "Görevi Ekle"
                tone: "primary"
                onClicked: editorDialog.trySubmit()
            }
        }
    }
}

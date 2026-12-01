import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "todoMainWindow"

    visible: true
    width: 920
    height: 680
    minimumWidth: 680
    minimumHeight: 500
    title: "Zethropol Yapılacaklar Listesi"
    color: "#050818"

    // Subtle neon ambient top glow
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 180
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#151F54" }
            GradientStop { position: 1.0; color: "#050818" }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14

        // Top Header Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + 24
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: 14
                spacing: 14

                // App icon badge
                Rectangle {
                    width: 44
                    height: 44
                    radius: 11
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.45)
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#00E5FF" }
                        GradientStop { position: 1.0; color: "#7C4DFF" }
                    }

                    Text {
                        anchors.centerIn: parent
                        text: "✓"
                        color: "#FFFFFF"
                        font.pixelSize: 22
                        font.bold: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Text {
                        text: "Yapılacaklar Listesi"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 20
                        font.bold: true
                    }

                    Text {
                        objectName: "summaryStatsLabel"
                        text: "Aktif: " + TaskBridge.activeCount
                              + "  •  Tamamlanan: " + TaskBridge.completedCount
                              + "  •  Yüksek Öncelik: " + TaskBridge.highPriorityCount
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 13
                    }
                }

                ZethropolButton {
                    objectName: "clearCompletedButton"
                    text: "Tamamlananları Temizle"
                    tone: "secondary"
                    enabled: TaskBridge.completedCount > 0
                    onClicked: {
                        confirmDialog.openConfirm(
                            "Tamamlananları Temizle",
                            "Tamamlanmış " + TaskBridge.completedCount + " görev kalıcı olarak silinecek. Devam etmek istiyor musunuz?",
                            "Temizle",
                            "clearCompleted",
                            ""
                        )
                    }
                }

                ZethropolButton {
                    objectName: "newTaskButton"
                    text: "+ Yeni Görev"
                    tone: "primary"
                    onClicked: editorDialog.openForCreate(quickAddInput.text.trim())
                }
            }
        }

        // Quick Add Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: quickRow.implicitHeight + 20
            radius: 12
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: quickRow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                TextField {
                    id: quickAddInput
                    objectName: "quickAddInput"
                    Layout.fillWidth: true
                    placeholderText: "Hızlı görev ekle ve Enter'a bas..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 14
                    padding: 10
                    onAccepted: {
                        const t = text.trim()
                        if (t.length > 0) {
                            const id = TaskBridge.addTask(t, "", "normal", "", "")
                            if (id.length > 0) {
                                text = ""
                            }
                        }
                    }
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: quickAddInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }

                ZethropolButton {
                    objectName: "quickAddButton"
                    text: "Hızlı Ekle"
                    tone: "primary"
                    enabled: quickAddInput.text.trim().length > 0
                    onClicked: {
                        const t = quickAddInput.text.trim()
                        if (t.length > 0) {
                            const id = TaskBridge.addTask(t, "", "normal", "", "")
                            if (id.length > 0) {
                                quickAddInput.text = ""
                            }
                        }
                    }
                }
            }
        }

        // Filter & Search Toolbar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: filterRow.implicitHeight + 18
            radius: 12
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: filterRow
                anchors.fill: parent
                anchors.margins: 9
                spacing: 8

                ZethropolButton {
                    objectName: "filterAllButton"
                    text: "Tümü (" + TaskBridge.totalCount + ")"
                    checkable: true
                    checked: TaskBridge.filterMode === "all"
                    onClicked: TaskBridge.filterMode = "all"
                }

                ZethropolButton {
                    objectName: "filterActiveButton"
                    text: "Aktif (" + TaskBridge.activeCount + ")"
                    checkable: true
                    checked: TaskBridge.filterMode === "active"
                    onClicked: TaskBridge.filterMode = "active"
                }

                ZethropolButton {
                    objectName: "filterCompletedButton"
                    text: "Tamamlanan (" + TaskBridge.completedCount + ")"
                    checkable: true
                    checked: TaskBridge.filterMode === "completed"
                    onClicked: TaskBridge.filterMode = "completed"
                }

                ZethropolButton {
                    objectName: "filterHighButton"
                    text: "Yüksek Öncelik"
                    checkable: true
                    checked: TaskBridge.filterMode === "high"
                    onClicked: TaskBridge.filterMode = "high"
                }

                Item { Layout.fillWidth: true }

                TextField {
                    id: searchInput
                    objectName: "searchInput"
                    Layout.preferredWidth: 230
                    placeholderText: "Görev, not veya etiket ara..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    padding: 8
                    text: TaskBridge.searchQuery
                    onTextChanged: TaskBridge.searchQuery = text
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: searchInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }
        }

        // Error banner (only visible on I/O or validation error)
        Rectangle {
            visible: TaskBridge.lastError.length > 0
            Layout.fillWidth: true
            implicitHeight: errorLabel.implicitHeight + 14
            radius: 8
            color: "#361233"
            border.width: 1
            border.color: "#FF4D8D"

            Text {
                id: errorLabel
                anchors.fill: parent
                anchors.margins: 7
                text: TaskBridge.lastError
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
        }

        // Task List Surface
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: "#070C24"
            border.width: 1
            border.color: "#1F3370"
            clip: true

            ListView {
                id: taskListView
                objectName: "taskListView"
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10
                model: TaskBridge
                clip: true

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                delegate: TaskCard {
                    width: taskListView.width

                    onToggleRequested: function(id) {
                        TaskBridge.toggleTaskCompleted(id)
                    }
                    onEditRequested: function(id) {
                        const taskData = TaskBridge.getTask(id)
                        if (taskData && taskData.taskId) {
                            editorDialog.openForEdit(taskData)
                        }
                    }
                    onDeleteRequested: function(id, taskTitle) {
                        confirmDialog.openConfirm(
                            "Görevi Sil",
                            "\"" + taskTitle + "\" görevi kalıcı olarak silinecek. Emin misiniz?",
                            "Görevi Sil",
                            "deleteTask",
                            id
                        )
                    }
                }
            }

            // Empty State
            ColumnLayout {
                objectName: "emptyStateBox"
                anchors.centerIn: parent
                visible: TaskBridge.filteredCount === 0
                spacing: 10

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: TaskBridge.totalCount === 0
                        ? "Henüz görev eklenmedi"
                        : "Bu filtre veya arama ile eşleşen görev yok"
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: 16
                    font.bold: true
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: TaskBridge.totalCount === 0
                        ? "Yukarıdaki hızlı ekleme çubuğunu veya '+ Yeni Görev' butonunu kullanarak başlayın."
                        : "Filtreyi 'Tümü' olarak değiştirin veya arama metnini temizleyin."
                    textFormat: Text.PlainText
                    color: "#B8D8FF"
                    font.pixelSize: 13
                }
            }
        }
    }

    TaskEditorDialog {
        id: editorDialog
        onSubmitted: function(isEdit, taskId, title, notes, priority, dueDate, tag) {
            if (isEdit) {
                TaskBridge.updateTask(taskId, title, notes, priority, dueDate, tag)
            } else {
                const createdId = TaskBridge.addTask(title, notes, priority, dueDate, tag)
                if (createdId.length > 0 && quickAddInput.text.trim() === title) {
                    quickAddInput.text = ""
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDialog
        onConfirmed: function(actionType, targetTaskId) {
            if (actionType === "deleteTask") {
                TaskBridge.deleteTask(targetTaskId)
            } else if (actionType === "clearCompleted") {
                TaskBridge.clearCompleted()
            }
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: fullRoot

    required property var taskModel
    property bool isDesktopCard: true
    property real surfaceOpacity: 0.92
    property bool autoFitScale: true
    property real scaleFactor: 1.0
    property real textScale: 1.0

    WidgetScalingHelper {
        id: scaling
        widgetId: "todo"
        availableWidth: fullRoot.width
        availableHeight: fullRoot.height
        autoFit: fullRoot.autoFitScale
        userScaleMultiplier: fullRoot.scaleFactor
        textScale: fullRoot.textScale
    }

    property bool editMode: false
    property string editingTaskId: ""
    property string selectedPriority: "normal"

    property string confirmTitle: "Onay"
    property string confirmMessage: ""
    property string confirmLabel: "Onayla"
    property string confirmActionType: ""
    property string confirmTargetId: ""

    implicitWidth: scaling.preferredWidth
    implicitHeight: scaling.preferredHeight
    Layout.minimumWidth: scaling.minWidth
    Layout.minimumHeight: scaling.minHeight
    Layout.preferredWidth: scaling.preferredWidth
    Layout.preferredHeight: scaling.preferredHeight

    function openCreateDialog(initialTitle) {
        editMode = false
        editingTaskId = ""
        editorTitleInput.text = initialTitle || ""
        editorNotesInput.text = ""
        selectedPriority = "normal"
        editorDueDateInput.text = ""
        editorTagInput.text = ""
        editorErrorText.text = ""
        taskEditorDialog.open()
        editorTitleInput.forceActiveFocus()
    }

    function openEditDialog(taskId) {
        if (!taskModel) return
        const task = taskModel.getTask(taskId)
        if (!task || !task.taskId) return
        editMode = true
        editingTaskId = task.taskId
        editorTitleInput.text = task.title || ""
        editorNotesInput.text = task.notes || ""
        selectedPriority = task.priority || "normal"
        editorDueDateInput.text = task.dueDate || ""
        editorTagInput.text = task.tag || ""
        editorErrorText.text = ""
        taskEditorDialog.open()
        editorTitleInput.forceActiveFocus()
    }

    function openConfirm(titleStr, msgStr, btnStr, action, targetId) {
        confirmTitle = titleStr
        confirmMessage = msgStr
        confirmLabel = btnStr
        confirmActionType = action
        confirmTargetId = targetId || ""
        confirmActionDialog.open()
    }

    Rectangle {
        anchors.fill: parent
        radius: 16
        clip: true
        color: Qt.rgba(5 / 255, 8 / 255, 24 / 255, Math.max(0.45, Math.min(1.0, fullRoot.surfaceOpacity)))
        border.width: 1
        border.color: "#1F3370"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: scaling.cardPadding
            spacing: scaling.itemSpacing

            // Header bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: headerRow.implicitHeight + 16
                radius: 12
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"

                RowLayout {
                    id: headerRow
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 10

                    Rectangle {
                        width: 34
                        height: 34
                        radius: 9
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
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: "Zethropol Yapılacaklar"
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            objectName: "todoStatsLabel"
                            text: "Aktif: " + (fullRoot.taskModel ? fullRoot.taskModel.activeCount : 0)
                                  + "  •  Tamamlanan: " + (fullRoot.taskModel ? fullRoot.taskModel.completedCount : 0)
                                  + "  •  Yüksek: " + (fullRoot.taskModel ? fullRoot.taskModel.highPriorityCount : 0)
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 11
                        }
                    }

                    ZethropolButton {
                        objectName: "clearCompletedButton"
                        text: "Temizle"
                        tone: "secondary"
                        enabled: fullRoot.taskModel && fullRoot.taskModel.completedCount > 0
                        onClicked: {
                            fullRoot.openConfirm(
                                "Tamamlananları Temizle",
                                "Tamamlanmış " + fullRoot.taskModel.completedCount + " görev kalıcı olarak silinecek. Devam etmek istiyor musunuz?",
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
                        onClicked: fullRoot.openCreateDialog(quickAddInput.text.trim())
                    }
                }
            }

            // Quick add bar
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: quickAddInput
                    objectName: "quickAddInput"
                    Layout.fillWidth: true
                    placeholderText: "Hızlı görev ekle ve Enter'a bas..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    padding: 8
                    onAccepted: {
                        const t = text.trim()
                        if (t.length > 0 && fullRoot.taskModel) {
                            const id = fullRoot.taskModel.addTask(t, "", "normal", "", "")
                            if (id.length > 0) text = ""
                        }
                    }
                    background: Rectangle {
                        radius: 8
                        color: "#0A1030"
                        border.width: 1
                        border.color: quickAddInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }

                ZethropolButton {
                    objectName: "quickAddButton"
                    text: "Ekle"
                    tone: "primary"
                    enabled: quickAddInput.text.trim().length > 0
                    onClicked: {
                        const t = quickAddInput.text.trim()
                        if (t.length > 0 && fullRoot.taskModel) {
                            const id = fullRoot.taskModel.addTask(t, "", "normal", "", "")
                            if (id.length > 0) quickAddInput.text = ""
                        }
                    }
                }
            }

            // Filter buttons & search input
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                ZethropolButton {
                    objectName: "filterAllButton"
                    text: "Tümü"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "all"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "all"
                }

                ZethropolButton {
                    objectName: "filterActiveButton"
                    text: "Aktif"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "active"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "active"
                }

                ZethropolButton {
                    objectName: "filterCompletedButton"
                    text: "Tamamlanan"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "completed"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "completed"
                }

                ZethropolButton {
                    objectName: "filterHighButton"
                    text: "Yüksek"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "high"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "high"
                }

                Item { Layout.fillWidth: true }

                TextField {
                    id: searchInput
                    objectName: "searchInput"
                    Layout.preferredWidth: 165
                    placeholderText: "Görev veya etiket ara..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    padding: 7
                    text: fullRoot.taskModel ? fullRoot.taskModel.searchQuery : ""
                    onTextChanged: if (fullRoot.taskModel) fullRoot.taskModel.searchQuery = text
                    background: Rectangle {
                        radius: 8
                        color: "#0A1030"
                        border.width: 1
                        border.color: searchInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }

            // Error banner
            Rectangle {
                visible: fullRoot.taskModel && fullRoot.taskModel.lastError.length > 0
                Layout.fillWidth: true
                implicitHeight: errTxt.implicitHeight + 10
                radius: 8
                color: "#361233"
                border.width: 1
                border.color: "#FF4D8D"
                Text {
                    id: errTxt
                    anchors.fill: parent
                    anchors.margins: 5
                    text: fullRoot.taskModel ? fullRoot.taskModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
            }

            // Task list surface
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"
                clip: true

                ListView {
                    id: taskListView
                    objectName: "taskListView"
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8
                    clip: true
                    model: fullRoot.taskModel

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    delegate: Rectangle {
                        id: taskCard
                        required property int index
                        required property string taskId
                        required property string title
                        required property string notes
                        required property string priority
                        required property string priorityLabel
                        required property string dueDate
                        required property string tag
                        required property bool completed

                        readonly property color priorityAccent: {
                            if (priority === "high") return "#FF4D8D"
                            if (priority === "low") return "#00E5FF"
                            return "#2979FF"
                        }

                        width: taskListView.width
                        implicitHeight: rowLay.implicitHeight + 16
                        radius: 10
                        color: completed ? "#060B22" : (cardHover.hovered ? "#121E52" : "#070C24")
                        border.width: 1
                        border.color: cardHover.hovered ? "#2979FF" : "#1F3370"

                        HoverHandler {
                            id: cardHover
                        }

                        // Priority accent bar
                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.leftMargin: 1
                            anchors.topMargin: 6
                            anchors.bottomMargin: 6
                            width: 3
                            radius: 2
                            color: taskCard.completed ? "#334785" : taskCard.priorityAccent
                        }

                        RowLayout {
                            id: rowLay
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 10
                            anchors.topMargin: 8
                            anchors.bottomMargin: 8
                            spacing: 10

                            // Neon checkbox
                            Rectangle {
                                objectName: "taskCheckbox_" + taskCard.index
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 2
                                width: 22
                                height: 22
                                radius: 6
                                border.width: 1.5
                                border.color: taskCard.completed ? "#00E5FF" : (cbMouse.containsMouse ? "#00E5FF" : "#4E6AB8")
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: taskCard.completed ? "#00E5FF" : "#101945" }
                                    GradientStop { position: 1.0; color: taskCard.completed ? "#2979FF" : "#070C24" }
                                }
                                Text {
                                    anchors.centerIn: parent
                                    text: "✓"
                                    visible: taskCard.completed
                                    color: "#FFFFFF"
                                    font.pixelSize: 13
                                    font.bold: true
                                }
                                MouseArea {
                                    id: cbMouse
                                    objectName: "taskCheckboxMouse_" + taskCard.index
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.toggleTaskCompleted(taskCard.taskId)
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Text {
                                        objectName: "taskTitle_" + taskCard.index
                                        Layout.fillWidth: true
                                        text: taskCard.title
                                        textFormat: Text.PlainText
                                        color: taskCard.completed ? "#84A3D9" : "#FFFFFF"
                                        font.pixelSize: 13
                                        font.bold: !taskCard.completed
                                        font.strikeout: taskCard.completed
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        radius: 5
                                        color: taskCard.priority === "high"
                                            ? "#361233"
                                            : (taskCard.priority === "low" ? "#0B2942" : "#112457")
                                        border.width: 1
                                        border.color: taskCard.priorityAccent
                                        implicitWidth: prioLbl.implicitWidth + 10
                                        implicitHeight: 18
                                        Text {
                                            id: prioLbl
                                            anchors.centerIn: parent
                                            text: taskCard.priorityLabel
                                            textFormat: Text.PlainText
                                            color: "#FFFFFF"
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }
                                }

                                Text {
                                    visible: taskCard.notes.length > 0
                                    Layout.fillWidth: true
                                    text: taskCard.notes
                                    textFormat: Text.PlainText
                                    color: taskCard.completed ? "#6F88B8" : "#B8D8FF"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    maximumLineCount: 2
                                    wrapMode: Text.WordWrap
                                }

                                RowLayout {
                                    visible: taskCard.dueDate.length > 0 || taskCard.tag.length > 0
                                    spacing: 6

                                    Rectangle {
                                        visible: taskCard.dueDate.length > 0
                                        radius: 5
                                        color: "#0F1A47"
                                        border.width: 1
                                        border.color: "#284494"
                                        implicitWidth: dueTxt.implicitWidth + 10
                                        implicitHeight: 18
                                        Text {
                                            id: dueTxt
                                            anchors.centerIn: parent
                                            text: taskCard.dueDate
                                            textFormat: Text.PlainText
                                            color: "#B8D8FF"
                                            font.pixelSize: 10
                                        }
                                    }

                                    Rectangle {
                                        visible: taskCard.tag.length > 0
                                        radius: 5
                                        color: "#1B164F"
                                        border.width: 1
                                        border.color: "#7C4DFF"
                                        implicitWidth: tagTxt.implicitWidth + 10
                                        implicitHeight: 18
                                        Text {
                                            id: tagTxt
                                            anchors.centerIn: parent
                                            text: "#" + taskCard.tag
                                            textFormat: Text.PlainText
                                            color: "#E0D4FF"
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                spacing: 6

                                ZethropolButton {
                                    objectName: "taskEditButton_" + taskCard.index
                                    text: "Düzenle"
                                    tone: "secondary"
                                    implicitHeight: 28
                                    leftPadding: 8
                                    rightPadding: 8
                                    onClicked: fullRoot.openEditDialog(taskCard.taskId)
                                }

                                ZethropolButton {
                                    objectName: "taskDeleteButton_" + taskCard.index
                                    text: "Sil"
                                    tone: "danger"
                                    implicitHeight: 28
                                    leftPadding: 8
                                    rightPadding: 8
                                    onClicked: {
                                        fullRoot.openConfirm(
                                            "Görevi Sil",
                                            "\"" + taskCard.title + "\" görevi kalıcı olarak silinecek. Emin misiniz?",
                                            "Görevi Sil",
                                            "deleteTask",
                                            taskCard.taskId
                                        )
                                    }
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    objectName: "emptyStateBox"
                    anchors.centerIn: parent
                    visible: !fullRoot.taskModel || fullRoot.taskModel.filteredCount === 0
                    spacing: 8

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.taskModel && fullRoot.taskModel.totalCount > 0
                            ? "Bu filtre veya arama ile eşleşen görev yok"
                            : "Henüz görev eklenmedi"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 14
                        font.bold: true
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.taskModel && fullRoot.taskModel.totalCount > 0
                            ? "Filtreyi 'Tümü' yapın veya arama metnini temizleyin."
                            : "Yukarıdaki hızlı ekleme çubuğunu veya '+ Yeni Görev' butonunu kullanın."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }
                }
            }
        }
    }

    // Create / Edit Task Dialog
    Dialog {
        id: taskEditorDialog
        objectName: "taskEditorDialog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(440, fullRoot.width - 36)
        padding: 18

        background: Rectangle {
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#2979FF"
        }

        header: Item {
            implicitHeight: 42
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: fullRoot.editMode ? "Görevi Düzenle" : "Yeni Görev Ekle"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 15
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
            spacing: 10

            Label {
                text: "Görev Başlığı *"
                color: "#B8D8FF"
                font.pixelSize: 12
                font.bold: true
            }

            TextField {
                id: editorTitleInput
                objectName: "editorTitleInput"
                Layout.fillWidth: true
                placeholderText: "Görev başlığı..."
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: 13
                padding: 8
                background: Rectangle {
                    radius: 8
                    color: "#050818"
                    border.width: 1
                    border.color: editorTitleInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Açıklama / Not"
                color: "#B8D8FF"
                font.pixelSize: 12
                font.bold: true
            }

            TextArea {
                id: editorNotesInput
                objectName: "editorNotesInput"
                Layout.fillWidth: true
                Layout.preferredHeight: 68
                placeholderText: "Kısa notlar..."
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: 12
                wrapMode: TextArea.Wrap
                padding: 8
                background: Rectangle {
                    radius: 8
                    color: "#050818"
                    border.width: 1
                    border.color: editorNotesInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                ZethropolButton {
                    objectName: "editorPriorityLow"
                    Layout.fillWidth: true
                    text: "Düşük"
                    checkable: true
                    checked: fullRoot.selectedPriority === "low"
                    onClicked: fullRoot.selectedPriority = "low"
                }
                ZethropolButton {
                    objectName: "editorPriorityNormal"
                    Layout.fillWidth: true
                    text: "Normal"
                    checkable: true
                    checked: fullRoot.selectedPriority === "normal"
                    onClicked: fullRoot.selectedPriority = "normal"
                }
                ZethropolButton {
                    objectName: "editorPriorityHigh"
                    Layout.fillWidth: true
                    text: "Yüksek"
                    checkable: true
                    checked: fullRoot.selectedPriority === "high"
                    onClicked: fullRoot.selectedPriority = "high"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField {
                    id: editorDueDateInput
                    objectName: "editorDueDateInput"
                    Layout.fillWidth: true
                    placeholderText: "Son tarih (YYYY-AA-GG)"
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    padding: 8
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: editorDueDateInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
                TextField {
                    id: editorTagInput
                    objectName: "editorTagInput"
                    Layout.fillWidth: true
                    placeholderText: "Etiket (örn. İş)"
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    padding: 8
                    background: Rectangle {
                        radius: 8
                        color: "#050818"
                        border.width: 1
                        border.color: editorTagInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }

            Text {
                id: editorErrorText
                visible: text.length > 0
                color: "#FF6B9D"
                font.pixelSize: 11
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    objectName: "editorCancelButton"
                    text: "Vazgeç"
                    tone: "secondary"
                    onClicked: taskEditorDialog.close()
                }

                ZethropolButton {
                    objectName: "editorSaveButton"
                    text: fullRoot.editMode ? "Kaydet" : "Görevi Ekle"
                    tone: "primary"
                    onClicked: {
                        const titleStr = editorTitleInput.text.trim()
                        if (titleStr.length === 0) {
                            editorErrorText.text = "Lütfen bir görev başlığı girin."
                            return
                        }
                        if (fullRoot.taskModel) {
                            if (fullRoot.editMode) {
                                fullRoot.taskModel.updateTask(
                                    fullRoot.editingTaskId,
                                    titleStr,
                                    editorNotesInput.text.trim(),
                                    fullRoot.selectedPriority,
                                    editorDueDateInput.text.trim(),
                                    editorTagInput.text.trim()
                                )
                            } else {
                                const created = fullRoot.taskModel.addTask(
                                    titleStr,
                                    editorNotesInput.text.trim(),
                                    fullRoot.selectedPriority,
                                    editorDueDateInput.text.trim(),
                                    editorTagInput.text.trim()
                                )
                                if (created.length > 0 && quickAddInput.text.trim() === titleStr) {
                                    quickAddInput.text = ""
                                }
                            }
                        }
                        taskEditorDialog.close()
                    }
                }
            }
        }
    }

    // Confirm Delete / Clear Completed Dialog
    Dialog {
        id: confirmActionDialog
        objectName: "confirmActionDialog"
        modal: true
        anchors.centerIn: parent
        width: Math.min(390, fullRoot.width - 36)
        padding: 18

        background: Rectangle {
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#7C4DFF"
        }

        header: Item {
            implicitHeight: 40
            Text {
                anchors.left: parent.left
                anchors.leftMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                text: fullRoot.confirmTitle
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: 15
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
            spacing: 14

            Text {
                objectName: "confirmActionMessage"
                Layout.fillWidth: true
                text: fullRoot.confirmMessage
                textFormat: Text.PlainText
                color: "#B8D8FF"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    objectName: "confirmCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmActionDialog.close()
                }

                ZethropolButton {
                    objectName: "confirmAcceptButton"
                    text: fullRoot.confirmLabel
                    tone: "danger"
                    onClicked: {
                        const act = fullRoot.confirmActionType
                        const tid = fullRoot.confirmTargetId
                        confirmActionDialog.close()
                        if (fullRoot.taskModel) {
                            if (act === "deleteTask") {
                                fullRoot.taskModel.deleteTask(tid)
                            } else if (act === "clearCompleted") {
                                fullRoot.taskModel.clearCompleted()
                            }
                        }
                    }
                }
            }
        }
    }
}

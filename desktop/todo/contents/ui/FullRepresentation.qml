import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: fullRoot

    required property var taskModel
    property bool isDesktopCard: true
    property real surfaceOpacity: 0.92
    readonly property real clampedOpacity: Math.max(0.45, Math.min(1.0, surfaceOpacity))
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
        radius: scaling.px(16, 3)
        clip: true
        color: Qt.rgba(5 / 255, 8 / 255, 24 / 255, fullRoot.clampedOpacity)
        border.width: 1
        border.color: "#2A448A"


        ColumnLayout {
            anchors.fill: parent
            anchors.margins: scaling.cardPadding
            spacing: scaling.itemSpacing

            // Header bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: headerRow.implicitHeight + scaling.px(16, 4)
                radius: scaling.px(12, 3)
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#0E173D" }
                    GradientStop { position: 1.0; color: "#080E29" }
                }
                border.width: 1
                border.color: "#29458C"

                RowLayout {
                    id: headerRow
                    anchors.fill: parent
                    anchors.margins: scaling.px(8, 2)
                    spacing: scaling.px(10, 2)

                    Rectangle {
                        width: scaling.px(34, 14)
                        height: scaling.px(34, 14)
                        radius: scaling.px(9, 3)
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.45)
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: "#00E5FF" }
                            GradientStop { position: 1.0; color: "#8055D9" }
                        }
                        Text {
                            anchors.centerIn: parent
                            text: "✓"
                            color: "#FFFFFF"
                            font.pixelSize: scaling.sp(18, 7)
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
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                        }
                        Text {
                            objectName: "todoStatsLabel"
                            text: "Aktif: " + (fullRoot.taskModel ? fullRoot.taskModel.activeCount : 0)
                                  + "  •  Tamamlanan: " + (fullRoot.taskModel ? fullRoot.taskModel.completedCount : 0)
                                  + "  •  Yüksek: " + (fullRoot.taskModel ? fullRoot.taskModel.highPriorityCount : 0)
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: scaling.sp(11, 7)
                        }
                    }

                    ZethropolButton {
                        uiScale: scaling.effectiveScale
                        textScale: scaling.effectiveTextScale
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
                        uiScale: scaling.effectiveScale
                        textScale: scaling.effectiveTextScale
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
                spacing: scaling.px(8, 2)

                TextField {
                    id: quickAddInput
                    objectName: "quickAddInput"
                    Layout.fillWidth: true
                    placeholderText: "Hızlı görev ekle ve Enter'a bas..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(13, 7)
                    padding: scaling.px(8, 2)
                    onAccepted: {
                        const t = text.trim()
                        if (t.length > 0 && fullRoot.taskModel) {
                            const id = fullRoot.taskModel.addTask(t, "", "normal", "", "")
                            if (id.length > 0) text = ""
                        }
                    }
                    background: Rectangle {
                        radius: scaling.px(8, 3)
                        color: "#0A1030"
                        border.width: 1
                        border.color: quickAddInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
                spacing: scaling.px(6, 2)

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterAllButton"
                    text: "Tümü"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "all"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "all"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterActiveButton"
                    text: "Aktif"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "active"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "active"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterCompletedButton"
                    text: "Tamamlanan"
                    checkable: true
                    checked: fullRoot.taskModel && fullRoot.taskModel.filterMode === "completed"
                    onClicked: if (fullRoot.taskModel) fullRoot.taskModel.filterMode = "completed"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
                    Layout.preferredWidth: scaling.px(165, 14)
                    placeholderText: "Görev veya etiket ara..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(12, 7)
                    padding: scaling.px(7, 2)
                    text: fullRoot.taskModel ? fullRoot.taskModel.searchQuery : ""
                    onTextChanged: if (fullRoot.taskModel) fullRoot.taskModel.searchQuery = text
                    background: Rectangle {
                        radius: scaling.px(8, 3)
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
                implicitHeight: errTxt.implicitHeight + scaling.px(10, 4)
                radius: scaling.px(8, 3)
                color: "#361233"
                border.width: 1
                border.color: "#FF4D8D"
                Text {
                    id: errTxt
                    anchors.fill: parent
                    anchors.margins: scaling.px(5, 2)
                    text: fullRoot.taskModel ? fullRoot.taskModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(11, 7)
                    wrapMode: Text.WordWrap
                }
            }

            // Task list surface
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: scaling.px(12, 3)
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"
                clip: true

                ListView {
                    id: taskListView
                    objectName: "taskListView"
                    anchors.fill: parent
                    anchors.margins: scaling.px(10, 2)
                    spacing: scaling.px(8, 2)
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
                        implicitHeight: rowLay.implicitHeight + scaling.px(16, 4)
                        radius: scaling.px(10, 3)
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
                            anchors.topMargin: scaling.px(6, 2)
                            anchors.bottomMargin: scaling.px(6, 2)
                            width: 3
                            radius: 2
                            color: taskCard.completed ? "#334785" : taskCard.priorityAccent
                        }

                        RowLayout {
                            id: rowLay
                            anchors.fill: parent
                            anchors.leftMargin: scaling.px(12, 2)
                            anchors.rightMargin: scaling.px(10, 2)
                            anchors.topMargin: scaling.px(8, 2)
                            anchors.bottomMargin: scaling.px(8, 2)
                            spacing: scaling.px(10, 2)

                            // Neon checkbox
                            Rectangle {
                                objectName: "taskCheckbox_" + taskCard.index
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 2
                                width: scaling.px(22, 14)
                                height: scaling.px(22, 14)
                                radius: scaling.px(6, 3)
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
                                    font.pixelSize: scaling.sp(13, 7)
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
                                spacing: scaling.px(4, 2)

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: scaling.px(6, 2)

                                    Text {
                                        objectName: "taskTitle_" + taskCard.index
                                        Layout.fillWidth: true
                                        text: taskCard.title
                                        textFormat: Text.PlainText
                                        color: taskCard.completed ? "#84A3D9" : "#FFFFFF"
                                        font.pixelSize: scaling.sp(13, 7)
                                        font.bold: !taskCard.completed
                                        font.strikeout: taskCard.completed
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        radius: scaling.px(5, 3)
                                        color: taskCard.priority === "high"
                                            ? "#361233"
                                            : (taskCard.priority === "low" ? "#0B2942" : "#112457")
                                        border.width: 1
                                        border.color: taskCard.priorityAccent
                                        implicitWidth: prioLbl.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: prioLbl
                                            anchors.centerIn: parent
                                            text: taskCard.priorityLabel
                                            textFormat: Text.PlainText
                                            color: "#FFFFFF"
                                            font.pixelSize: scaling.sp(10, 7)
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
                                    font.pixelSize: scaling.sp(11, 7)
                                    elide: Text.ElideRight
                                    maximumLineCount: 2
                                    wrapMode: Text.WordWrap
                                }

                                RowLayout {
                                    visible: taskCard.dueDate.length > 0 || taskCard.tag.length > 0
                                    spacing: scaling.px(6, 2)

                                    Rectangle {
                                        visible: taskCard.dueDate.length > 0
                                        radius: scaling.px(5, 3)
                                        color: "#0F1A47"
                                        border.width: 1
                                        border.color: "#284494"
                                        implicitWidth: dueTxt.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: dueTxt
                                            anchors.centerIn: parent
                                            text: taskCard.dueDate
                                            textFormat: Text.PlainText
                                            color: "#B8D8FF"
                                            font.pixelSize: scaling.sp(10, 7)
                                        }
                                    }

                                    Rectangle {
                                        visible: taskCard.tag.length > 0
                                        radius: scaling.px(5, 3)
                                        color: "#1B164F"
                                        border.width: 1
                                        border.color: "#8055D9"
                                        implicitWidth: tagTxt.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: tagTxt
                                            anchors.centerIn: parent
                                            text: "#" + taskCard.tag
                                            textFormat: Text.PlainText
                                            color: "#E0D4FF"
                                            font.pixelSize: scaling.sp(10, 7)
                                            font.bold: true
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                spacing: scaling.px(6, 2)

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "taskEditButton_" + taskCard.index
                                    text: "Düzenle"
                                    tone: "secondary"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(8, 2)
                                    rightPadding: scaling.px(8, 2)
                                    onClicked: fullRoot.openEditDialog(taskCard.taskId)
                                }

                                ZethropolButton {
                                    uiScale: scaling.effectiveScale
                                    textScale: scaling.effectiveTextScale
                                    objectName: "taskDeleteButton_" + taskCard.index
                                    text: "Sil"
                                    tone: "danger"
                                    implicitHeight: scaling.px(28, 14)
                                    leftPadding: scaling.px(8, 2)
                                    rightPadding: scaling.px(8, 2)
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
                    spacing: scaling.px(8, 2)

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.taskModel && fullRoot.taskModel.totalCount > 0
                            ? "Bu filtre veya arama ile eşleşen görev yok"
                            : "Henüz görev eklenmedi"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: scaling.sp(14, 7)
                        font.bold: true
                    }

                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: fullRoot.taskModel && fullRoot.taskModel.totalCount > 0
                            ? "Filtreyi 'Tümü' yapın veya arama metnini temizleyin."
                            : "Yukarıdaki hızlı ekleme çubuğunu veya '+ Yeni Görev' butonunu kullanın."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: scaling.sp(12, 7)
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
        padding: scaling.px(18, 2)

        background: Rectangle {
            radius: scaling.px(14, 3)
            color: "#0A1030"
            border.width: 1
            border.color: "#2979FF"
        }

        header: Item {
            implicitHeight: scaling.px(42, 14)
            Text {
                anchors.left: parent.left
                anchors.leftMargin: scaling.px(18, 2)
                anchors.verticalCenter: parent.verticalCenter
                text: fullRoot.editMode ? "Görevi Düzenle" : "Yeni Görev Ekle"
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(15, 7)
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
            spacing: scaling.px(10, 2)

            Label {
                text: "Görev Başlığı *"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextField {
                id: editorTitleInput
                objectName: "editorTitleInput"
                Layout.fillWidth: true
                placeholderText: "Görev başlığı..."
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(13, 7)
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: editorTitleInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            Label {
                text: "Açıklama / Not"
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(12, 7)
                font.bold: true
            }

            TextArea {
                id: editorNotesInput
                objectName: "editorNotesInput"
                Layout.fillWidth: true
                Layout.preferredHeight: scaling.px(68, 14)
                placeholderText: "Kısa notlar..."
                placeholderTextColor: "#6B86BA"
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(12, 7)
                wrapMode: TextArea.Wrap
                padding: scaling.px(8, 2)
                background: Rectangle {
                    radius: scaling.px(8, 3)
                    color: "#050818"
                    border.width: 1
                    border.color: editorNotesInput.activeFocus ? "#00E5FF" : "#1F3370"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(6, 2)
                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "editorPriorityLow"
                    Layout.fillWidth: true
                    text: "Düşük"
                    checkable: true
                    checked: fullRoot.selectedPriority === "low"
                    onClicked: fullRoot.selectedPriority = "low"
                }
                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "editorPriorityNormal"
                    Layout.fillWidth: true
                    text: "Normal"
                    checkable: true
                    checked: fullRoot.selectedPriority === "normal"
                    onClicked: fullRoot.selectedPriority = "normal"
                }
                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
                spacing: scaling.px(8, 2)
                TextField {
                    id: editorDueDateInput
                    objectName: "editorDueDateInput"
                    Layout.fillWidth: true
                    placeholderText: "Son tarih (YYYY-AA-GG)"
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(12, 7)
                    padding: scaling.px(8, 2)
                    background: Rectangle {
                        radius: scaling.px(8, 3)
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
                    font.pixelSize: scaling.sp(12, 7)
                    padding: scaling.px(8, 2)
                    background: Rectangle {
                        radius: scaling.px(8, 3)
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
                font.pixelSize: scaling.sp(11, 7)
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(8, 2)
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "editorCancelButton"
                    text: "Vazgeç"
                    tone: "secondary"
                    onClicked: taskEditorDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
        padding: scaling.px(18, 2)

        background: Rectangle {
            radius: scaling.px(14, 3)
            color: "#0A1030"
            border.width: 1
            border.color: "#8055D9"
        }

        header: Item {
            implicitHeight: scaling.px(40, 14)
            Text {
                anchors.left: parent.left
                anchors.leftMargin: scaling.px(18, 2)
                anchors.verticalCenter: parent.verticalCenter
                text: fullRoot.confirmTitle
                textFormat: Text.PlainText
                color: "#FFFFFF"
                font.pixelSize: scaling.sp(15, 7)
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
            spacing: scaling.px(14, 2)

            Text {
                objectName: "confirmActionMessage"
                Layout.fillWidth: true
                text: fullRoot.confirmMessage
                textFormat: Text.PlainText
                color: "#B8D8FF"
                font.pixelSize: scaling.sp(13, 7)
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: scaling.px(8, 2)
                Item { Layout.fillWidth: true }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "confirmCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmActionDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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

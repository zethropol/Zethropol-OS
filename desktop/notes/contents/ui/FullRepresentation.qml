import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: fullRoot

    required property var notesModel
    property bool isDesktopCard: true
    property real surfaceOpacity: 0.92
    property bool autoFitScale: true
    property real scaleFactor: 1.0
    property real textScale: 1.0

    WidgetScalingHelper {
        id: scaling
        widgetId: "notes"
        availableWidth: fullRoot.width
        availableHeight: fullRoot.height
        autoFit: fullRoot.autoFitScale
        userScaleMultiplier: fullRoot.scaleFactor
        textScale: fullRoot.textScale
    }

    property bool syncingEditor: false
    property string activeNoteId: ""
    property bool activeNotePinned: false
    property string pendingDeleteId: ""
    property string pendingDeleteTitle: ""

    implicitWidth: scaling.preferredWidth
    implicitHeight: scaling.preferredHeight
    Layout.minimumWidth: scaling.minWidth
    Layout.minimumHeight: scaling.minHeight
    Layout.preferredWidth: scaling.preferredWidth
    Layout.preferredHeight: scaling.preferredHeight

    function loadSelectedNoteIntoEditor() {
        if (!notesModel) {
            return
        }
        const id = notesModel.selectedNoteId || ""
        syncingEditor = true
        activeNoteId = id
        if (id.length === 0) {
            editorTitleField.text = ""
            editorTagField.text = ""
            editorContentArea.text = ""
            activeNotePinned = false
            syncingEditor = false
            return
        }
        const note = notesModel.getNote(id)
        if (note && note.noteId) {
            editorTitleField.text = note.title || ""
            editorTagField.text = note.tag || ""
            editorContentArea.text = note.content || ""
            activeNotePinned = Boolean(note.pinned)
        } else {
            activeNoteId = ""
            editorTitleField.text = ""
            editorTagField.text = ""
            editorContentArea.text = ""
            activeNotePinned = false
        }
        syncingEditor = false
    }

    function flushAutoSave() {
        autoSaveTimer.stop()
        if (!notesModel || syncingEditor || activeNoteId.length === 0) {
            return
        }
        notesModel.updateNote(activeNoteId,
                              editorTitleField.text,
                              editorContentArea.text,
                              editorTagField.text)
    }

    function scheduleAutoSave() {
        if (syncingEditor || activeNoteId.length === 0) {
            return
        }
        autoSaveTimer.restart()
    }

    function requestDeleteNote(noteId, title) {
        flushAutoSave()
        pendingDeleteId = noteId
        pendingDeleteTitle = title || "Başlıksız Not"
        confirmDeleteDialog.open()
    }

    Timer {
        id: autoSaveTimer
        interval: 350
        repeat: false
        onTriggered: fullRoot.flushAutoSave()
    }

    Connections {
        target: fullRoot.notesModel
        ignoreUnknownSignals: true
        function onSelectedNoteIdChanged() {
            fullRoot.loadSelectedNoteIntoEditor()
        }
        function onNotesModified() {
            if (fullRoot.activeNoteId.length > 0 && fullRoot.notesModel) {
                const note = fullRoot.notesModel.getNote(fullRoot.activeNoteId)
                if (note && note.noteId) {
                    fullRoot.activeNotePinned = Boolean(note.pinned)
                }
            }
        }
    }

    Component.onCompleted: loadSelectedNoteIntoEditor()

    Rectangle {
        id: cardBg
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
                            text: "✎"
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: "Zethropol Notlar"
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            objectName: "notesStatsLabel"
                            text: "Toplam: " + (fullRoot.notesModel ? fullRoot.notesModel.totalCount : 0)
                                  + "  •  Sabitli: " + (fullRoot.notesModel ? fullRoot.notesModel.pinnedCount : 0)
                            textFormat: Text.PlainText
                            color: "#B8D8FF"
                            font.pixelSize: 11
                        }
                    }

                    ZethropolButton {
                        objectName: "newNoteButton"
                        text: "+ Yeni Not"
                        tone: "primary"
                        onClicked: {
                            fullRoot.flushAutoSave()
                            if (fullRoot.notesModel) {
                                const created = fullRoot.notesModel.addNote("Yeni Not", "", false, "")
                                if (created.length > 0) {
                                    editorTitleField.forceActiveFocus()
                                    editorTitleField.selectAll()
                                }
                            }
                        }
                    }
                }
            }

            // Quick add + filter + search bar
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: quickNoteInput
                    objectName: "quickNoteInput"
                    Layout.fillWidth: true
                    placeholderText: "Hızlı not başlığı yaz ve Enter'a bas..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    padding: 8
                    onAccepted: {
                        const t = text.trim()
                        if (t.length > 0 && fullRoot.notesModel) {
                            fullRoot.flushAutoSave()
                            const id = fullRoot.notesModel.addNote(t, "", false, "")
                            if (id.length > 0) {
                                text = ""
                            }
                        }
                    }
                    background: Rectangle {
                        radius: 8
                        color: "#0A1030"
                        border.width: 1
                        border.color: quickNoteInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }

                ZethropolButton {
                    objectName: "quickAddNoteButton"
                    text: "Ekle"
                    tone: "primary"
                    enabled: quickNoteInput.text.trim().length > 0
                    onClicked: {
                        const t = quickNoteInput.text.trim()
                        if (t.length > 0 && fullRoot.notesModel) {
                            fullRoot.flushAutoSave()
                            const id = fullRoot.notesModel.addNote(t, "", false, "")
                            if (id.length > 0) {
                                quickNoteInput.text = ""
                            }
                        }
                    }
                }
            }

            // Filter buttons & search input
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                ZethropolButton {
                    objectName: "filterAllNotesButton"
                    text: "Tümü"
                    checkable: true
                    checked: fullRoot.notesModel && fullRoot.notesModel.filterMode === "all"
                    onClicked: if (fullRoot.notesModel) fullRoot.notesModel.filterMode = "all"
                }

                ZethropolButton {
                    objectName: "filterPinnedNotesButton"
                    text: "Sabitlenenler"
                    checkable: true
                    checked: fullRoot.notesModel && fullRoot.notesModel.filterMode === "pinned"
                    onClicked: if (fullRoot.notesModel) fullRoot.notesModel.filterMode = "pinned"
                }

                Item { Layout.fillWidth: true }

                TextField {
                    id: searchNotesInput
                    objectName: "searchNotesInput"
                    Layout.preferredWidth: 200
                    placeholderText: "Not veya etiket ara..."
                    placeholderTextColor: "#6B86BA"
                    color: "#FFFFFF"
                    font.pixelSize: 12
                    padding: 7
                    text: fullRoot.notesModel ? fullRoot.notesModel.searchQuery : ""
                    onTextChanged: if (fullRoot.notesModel) fullRoot.notesModel.searchQuery = text
                    background: Rectangle {
                        radius: 8
                        color: "#0A1030"
                        border.width: 1
                        border.color: searchNotesInput.activeFocus ? "#00E5FF" : "#1F3370"
                    }
                }
            }

            // Error banner
            Rectangle {
                visible: fullRoot.notesModel && fullRoot.notesModel.lastError.length > 0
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
                    text: fullRoot.notesModel ? fullRoot.notesModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
            }

            // Two-pane body: Notes List + Auto-saving Editor
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 10

                // Left pane: Notes List
                Rectangle {
                    Layout.preferredWidth: 235
                    Layout.fillHeight: true
                    radius: 12
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"
                    clip: true

                    ListView {
                        id: notesListView
                        objectName: "notesListView"
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 8
                        clip: true
                        model: fullRoot.notesModel

                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                        }

                        delegate: Rectangle {
                            id: noteRowCard
                            required property int index
                            required property string noteId
                            required property string title
                            required property string preview
                            required property string tag
                            required property bool pinned

                            readonly property bool isSelected: fullRoot.activeNoteId === noteId

                            width: notesListView.width
                            implicitHeight: rowCol.implicitHeight + 16
                            radius: 10
                            color: isSelected ? "#132057" : "#070C24"
                            border.width: 1
                            border.color: isSelected ? "#00E5FF" : (pinned ? "#7C4DFF" : "#1F3370")

                            MouseArea {
                                objectName: "noteRowSelectMouse_" + noteRowCard.index
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    fullRoot.flushAutoSave()
                                    if (fullRoot.notesModel) {
                                        fullRoot.notesModel.selectedNoteId = noteRowCard.noteId
                                    }
                                }
                            }

                            ColumnLayout {
                                id: rowCol
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 4

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    Text {
                                        visible: noteRowCard.pinned
                                        text: "★"
                                        color: "#00E5FF"
                                        font.pixelSize: 12
                                        font.bold: true
                                    }

                                    Text {
                                        objectName: "noteRowTitle_" + noteRowCard.index
                                        Layout.fillWidth: true
                                        text: noteRowCard.title
                                        textFormat: Text.PlainText
                                        color: "#FFFFFF"
                                        font.pixelSize: 13
                                        font.bold: true
                                        elide: Text.ElideRight
                                    }
                                }

                                Text {
                                    visible: noteRowCard.preview.length > 0
                                    Layout.fillWidth: true
                                    text: noteRowCard.preview
                                    textFormat: Text.PlainText
                                    color: "#B8D8FF"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    maximumLineCount: 2
                                    wrapMode: Text.WordWrap
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Rectangle {
                                        visible: noteRowCard.tag.length > 0
                                        radius: 5
                                        color: "#1B164F"
                                        border.width: 1
                                        border.color: "#7C4DFF"
                                        implicitWidth: rowTagLbl.implicitWidth + 10
                                        implicitHeight: 18
                                        Text {
                                            id: rowTagLbl
                                            anchors.centerIn: parent
                                            text: "#" + noteRowCard.tag
                                            textFormat: Text.PlainText
                                            color: "#E0D4FF"
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }

                                    Item { Layout.fillWidth: true }

                                    ZethropolButton {
                                        objectName: "noteRowPinButton_" + noteRowCard.index
                                        text: noteRowCard.pinned ? "Çöz" : "Sabitle"
                                        tone: noteRowCard.pinned ? "primary" : "secondary"
                                        implicitHeight: 24
                                        leftPadding: 8
                                        rightPadding: 8
                                        topPadding: 2
                                        bottomPadding: 2
                                        font.pixelSize: 10
                                        onClicked: {
                                            fullRoot.flushAutoSave()
                                            if (fullRoot.notesModel) {
                                                fullRoot.notesModel.togglePinned(noteRowCard.noteId)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        objectName: "emptyNotesListLabel"
                        anchors.centerIn: parent
                        width: parent.width - 24
                        visible: !fullRoot.notesModel || fullRoot.notesModel.filteredCount === 0
                        text: fullRoot.notesModel && fullRoot.notesModel.totalCount > 0
                            ? "Eşleşen not bulunamadı"
                            : "Henüz not yok.\nYukarıdan hızlıca ekleyin."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                }

                // Right pane: Live Auto-Saving Note Editor
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8
                        visible: fullRoot.activeNoteId.length > 0

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            TextField {
                                id: editorTitleField
                                objectName: "editorNoteTitleField"
                                Layout.fillWidth: true
                                placeholderText: "Not başlığı..."
                                placeholderTextColor: "#6B86BA"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                                font.bold: true
                                padding: 8
                                onTextEdited: fullRoot.scheduleAutoSave()
                                onEditingFinished: fullRoot.flushAutoSave()
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: editorTitleField.activeFocus ? "#00E5FF" : "#1F3370"
                                }
                            }

                            ZethropolButton {
                                objectName: "editorPinButton"
                                text: fullRoot.activeNotePinned ? "Sabitli" : "Sabitle"
                                tone: fullRoot.activeNotePinned ? "primary" : "secondary"
                                onClicked: {
                                    fullRoot.flushAutoSave()
                                    if (fullRoot.notesModel && fullRoot.activeNoteId.length > 0) {
                                        fullRoot.notesModel.togglePinned(fullRoot.activeNoteId)
                                    }
                                }
                            }

                            ZethropolButton {
                                objectName: "editorDeleteButton"
                                text: "Sil"
                                tone: "danger"
                                onClicked: {
                                    if (fullRoot.activeNoteId.length > 0) {
                                        fullRoot.requestDeleteNote(fullRoot.activeNoteId, editorTitleField.text.trim())
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            TextField {
                                id: editorTagField
                                objectName: "editorNoteTagField"
                                Layout.preferredWidth: 160
                                placeholderText: "Etiket (isteğe bağlı)"
                                placeholderTextColor: "#6B86BA"
                                color: "#FFFFFF"
                                font.pixelSize: 12
                                padding: 6
                                onTextEdited: fullRoot.scheduleAutoSave()
                                onEditingFinished: fullRoot.flushAutoSave()
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: editorTagField.activeFocus ? "#00E5FF" : "#1F3370"
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                objectName: "autoSaveStatusLabel"
                                text: autoSaveTimer.running
                                    ? "Kaydediliyor..."
                                    : (fullRoot.notesModel && fullRoot.notesModel.lastSavedAt.length > 0
                                        ? "Otomatik kaydedildi: " + fullRoot.notesModel.lastSavedAt
                                        : "Anlık kayıt etkin")
                                textFormat: Text.PlainText
                                color: "#00E5FF"
                                font.pixelSize: 11
                            }
                        }

                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true

                            TextArea {
                                id: editorContentArea
                                objectName: "editorNoteContentArea"
                                placeholderText: "Notunuzu buraya yazın; değişiklikler otomatik olarak atomik JSON dosyasına kaydedilir..."
                                placeholderTextColor: "#6B86BA"
                                color: "#FFFFFF"
                                font.pixelSize: 13
                                wrapMode: TextArea.Wrap
                                padding: 10
                                onTextChanged: fullRoot.scheduleAutoSave()
                                onActiveFocusChanged: if (!activeFocus) fullRoot.flushAutoSave()
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: editorContentArea.activeFocus ? "#00E5FF" : "#1F3370"
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: fullRoot.activeNoteId.length === 0
                        text: "Düzenlemek için soldan bir not seçin\nveya '+ Yeni Not' butonuna tıklayın."
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmDeleteDialog
        objectName: "confirmDeleteNoteDialog"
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
                text: "Notu Sil"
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
                objectName: "confirmDeleteNoteMessage"
                Layout.fillWidth: true
                text: "\"" + fullRoot.pendingDeleteTitle + "\" notu kalıcı olarak silinecek. Emin misiniz?"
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
                    objectName: "confirmDeleteNoteCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmDeleteDialog.close()
                }

                ZethropolButton {
                    objectName: "confirmDeleteNoteAcceptButton"
                    text: "Notu Sil"
                    tone: "danger"
                    onClicked: {
                        const targetId = fullRoot.pendingDeleteId
                        confirmDeleteDialog.close()
                        if (fullRoot.notesModel && targetId.length > 0) {
                            fullRoot.notesModel.deleteNote(targetId)
                        }
                    }
                }
            }
        }
    }
}

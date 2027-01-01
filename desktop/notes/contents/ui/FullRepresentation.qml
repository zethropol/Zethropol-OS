import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: fullRoot

    required property var notesModel
    property bool isDesktopCard: true
    property real surfaceOpacity: 0.92
    readonly property real clampedOpacity: Math.max(0.45, Math.min(1.0, surfaceOpacity))
    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor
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
        radius: scaling.px(16, 3)
        clip: true
        color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, fullRoot.clampedOpacity)
        border.width: 1
        border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.45)
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.68
            shadowVerticalOffset: 4
            shadowColor: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.28)
        }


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
                    GradientStop { position: 0.0; color: fullRoot.themeBgSurface }
                    GradientStop { position: 1.0; color: fullRoot.themeBgBase }
                }
                border.width: 1
                border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.40)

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
                        border.color: Qt.rgba(1, 1, 1, 0.35)
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: fullRoot.themeAccent }
                            GradientStop { position: 1.0; color: Qt.darker(fullRoot.themeAccent, 1.3) }
                        }
                        Text {
                            anchors.centerIn: parent
                            text: "✎"
                            color: Kirigami.Theme.highlightedTextColor
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Text {
                            text: "Zethropol Notlar"
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMain
                            font.pixelSize: scaling.sp(16, 7)
                            font.bold: true
                        }
                        Text {
                            objectName: "notesStatsLabel"
                            text: "Toplam: " + (fullRoot.notesModel ? fullRoot.notesModel.totalCount : 0)
                                  + "  •  Sabitli: " + (fullRoot.notesModel ? fullRoot.notesModel.pinnedCount : 0)
                            textFormat: Text.PlainText
                            color: fullRoot.themeTextMuted
                            font.pixelSize: scaling.sp(11, 7)
                        }
                    }

                    ZethropolButton {
                        uiScale: scaling.effectiveScale
                        textScale: scaling.effectiveTextScale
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
                spacing: scaling.px(8, 2)

                TextField {
                    id: quickNoteInput
                    objectName: "quickNoteInput"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    placeholderText: "Hızlı not başlığı yaz ve Enter'a bas..."
                    placeholderTextColor: fullRoot.themeTextMuted
                    color: fullRoot.themeTextMain
                    font.pixelSize: scaling.sp(13, 7)
                    padding: scaling.px(8, 2)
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
                        radius: scaling.px(8, 3)
                        color: fullRoot.themeBgBase
                        border.width: 1
                        border.color: quickNoteInput.activeFocus ? fullRoot.themeAccent : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)
                    }
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
                spacing: scaling.px(8, 2)

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
                    objectName: "filterAllNotesButton"
                    text: "Tümü"
                    checkable: true
                    checked: fullRoot.notesModel && fullRoot.notesModel.filterMode === "all"
                    onClicked: if (fullRoot.notesModel) fullRoot.notesModel.filterMode = "all"
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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
                    Layout.fillWidth: true
                    Layout.minimumWidth: 60
                    Layout.maximumWidth: scaling.px(220, 80)
                    placeholderText: "Not veya etiket ara..."
                    placeholderTextColor: fullRoot.themeTextMuted
                    color: fullRoot.themeTextMain
                    font.pixelSize: scaling.sp(12, 7)
                    padding: scaling.px(7, 2)
                    text: fullRoot.notesModel ? fullRoot.notesModel.searchQuery : ""
                    onTextChanged: if (fullRoot.notesModel) fullRoot.notesModel.searchQuery = text
                    background: Rectangle {
                        radius: scaling.px(8, 3)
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
                implicitHeight: errTxt.implicitHeight + scaling.px(10, 4)
                radius: scaling.px(8, 3)
                color: "#361233"
                border.width: 1
                border.color: "#FF4D8D"
                Text {
                    id: errTxt
                    anchors.fill: parent
                    anchors.margins: scaling.px(5, 2)
                    text: fullRoot.notesModel ? fullRoot.notesModel.lastError : ""
                    textFormat: Text.PlainText
                    color: "#FFFFFF"
                    font.pixelSize: scaling.sp(11, 7)
                    wrapMode: Text.WordWrap
                }
            }

            // Two-pane body: Notes List + Auto-saving Editor
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: scaling.px(10, 2)

                // Left pane: Notes List
                Rectangle {
                    Layout.preferredWidth: scaling.px(235, 14)
                    Layout.fillHeight: true
                    radius: scaling.px(12, 3)
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"
                    clip: true

                    ListView {
                        id: notesListView
                        objectName: "notesListView"
                        anchors.fill: parent
                        anchors.margins: scaling.px(8, 2)
                        spacing: scaling.px(8, 2)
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
                            implicitHeight: rowCol.implicitHeight + scaling.px(16, 4)
                            radius: scaling.px(10, 3)
                            color: isSelected ? "#132057" : "#070C24"
                            border.width: 1
                            border.color: isSelected ? "#00E5FF" : (pinned ? "#8055D9" : "#1F3370")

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
                                anchors.margins: scaling.px(8, 2)
                                spacing: scaling.px(4, 2)

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: scaling.px(4, 2)

                                    Text {
                                        visible: noteRowCard.pinned
                                        text: "★"
                                        color: "#00E5FF"
                                        font.pixelSize: scaling.sp(12, 7)
                                        font.bold: true
                                    }

                                    Text {
                                        objectName: "noteRowTitle_" + noteRowCard.index
                                        Layout.fillWidth: true
                                        text: noteRowCard.title
                                        textFormat: Text.PlainText
                                        color: "#FFFFFF"
                                        font.pixelSize: scaling.sp(13, 7)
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
                                    font.pixelSize: scaling.sp(11, 7)
                                    elide: Text.ElideRight
                                    maximumLineCount: 2
                                    wrapMode: Text.WordWrap
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: scaling.px(6, 2)

                                    Rectangle {
                                        visible: noteRowCard.tag.length > 0
                                        radius: scaling.px(5, 3)
                                        color: "#1B164F"
                                        border.width: 1
                                        border.color: "#8055D9"
                                        implicitWidth: rowTagLbl.implicitWidth + scaling.px(10, 4)
                                        implicitHeight: scaling.px(18, 4)
                                        Text {
                                            id: rowTagLbl
                                            anchors.centerIn: parent
                                            text: "#" + noteRowCard.tag
                                            textFormat: Text.PlainText
                                            color: "#E0D4FF"
                                            font.pixelSize: scaling.sp(10, 7)
                                            font.bold: true
                                        }
                                    }

                                    Item { Layout.fillWidth: true }

                                    ZethropolButton {
                                        uiScale: scaling.effectiveScale
                                        textScale: scaling.effectiveTextScale
                                        objectName: "noteRowPinButton_" + noteRowCard.index
                                        text: noteRowCard.pinned ? "Çöz" : "Sabitle"
                                        tone: noteRowCard.pinned ? "primary" : "secondary"
                                        implicitHeight: scaling.px(24, 14)
                                        leftPadding: scaling.px(8, 2)
                                        rightPadding: scaling.px(8, 2)
                                        topPadding: scaling.px(2, 2)
                                        bottomPadding: scaling.px(2, 2)
                                        font.pixelSize: scaling.sp(10, 7)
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
                        font.pixelSize: scaling.sp(12, 7)
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                    }
                }

                // Right pane: Live Auto-Saving Note Editor
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    clip: true
                    radius: scaling.px(12, 3)
                    color: fullRoot.themeBgSurface
                    border.width: 1
                    border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: scaling.px(10, 2)
                        spacing: scaling.px(8, 2)
                        visible: fullRoot.activeNoteId.length > 0

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: scaling.px(6, 2)

                            TextField {
                                id: editorTitleField
                                objectName: "editorNoteTitleField"
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                placeholderText: "Not başlığı..."
                                placeholderTextColor: fullRoot.themeTextMuted
                                color: fullRoot.themeTextMain
                                font.pixelSize: scaling.sp(14, 7)
                                font.bold: true
                                padding: scaling.px(8, 2)
                                onTextEdited: fullRoot.scheduleAutoSave()
                                onEditingFinished: fullRoot.flushAutoSave()
                                background: Rectangle {
                                    radius: scaling.px(8, 3)
                                    color: fullRoot.themeBgBase
                                    border.width: 1
                                    border.color: editorTitleField.activeFocus ? fullRoot.themeAccent : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)
                                }
                            }

                            ZethropolButton {
                                uiScale: scaling.effectiveScale
                                textScale: scaling.effectiveTextScale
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
                                uiScale: scaling.effectiveScale
                                textScale: scaling.effectiveTextScale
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
                            spacing: scaling.px(8, 2)

                            TextField {
                                id: editorTagField
                                objectName: "editorNoteTagField"
                                Layout.fillWidth: true
                                Layout.minimumWidth: 60
                                Layout.maximumWidth: scaling.px(160, 80)
                                placeholderText: "Etiket (isteğe bağlı)"
                                placeholderTextColor: fullRoot.themeTextMuted
                                color: fullRoot.themeTextMain
                                font.pixelSize: scaling.sp(12, 7)
                                padding: scaling.px(6, 2)
                                onTextEdited: fullRoot.scheduleAutoSave()
                                onEditingFinished: fullRoot.flushAutoSave()
                                background: Rectangle {
                                    radius: scaling.px(8, 3)
                                    color: fullRoot.themeBgBase
                                    border.width: 1
                                    border.color: editorTagField.activeFocus ? fullRoot.themeAccent : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)
                                }
                            }

                            Text {
                                objectName: "autoSaveStatusLabel"
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                horizontalAlignment: Text.AlignRight
                                elide: Text.ElideRight
                                text: autoSaveTimer.running
                                    ? "Kaydediliyor..."
                                    : (fullRoot.notesModel && fullRoot.notesModel.lastSavedAt.length > 0
                                        ? "Otomatik kaydedildi: " + fullRoot.notesModel.lastSavedAt
                                        : "Anlık kayıt etkin")
                                textFormat: Text.PlainText
                                color: fullRoot.themeAccent
                                font.pixelSize: scaling.sp(11, 7)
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
                                font.pixelSize: scaling.sp(13, 7)
                                wrapMode: TextArea.Wrap
                                padding: scaling.px(10, 2)
                                onTextChanged: fullRoot.scheduleAutoSave()
                                onActiveFocusChanged: if (!activeFocus) fullRoot.flushAutoSave()
                                background: Rectangle {
                                    radius: scaling.px(8, 3)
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
                        font.pixelSize: scaling.sp(13, 7)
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
                text: "Notu Sil"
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
                objectName: "confirmDeleteNoteMessage"
                Layout.fillWidth: true
                text: "\"" + fullRoot.pendingDeleteTitle + "\" notu kalıcı olarak silinecek. Emin misiniz?"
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
                    objectName: "confirmDeleteNoteCancelButton"
                    text: "İptal"
                    tone: "secondary"
                    onClicked: confirmDeleteDialog.close()
                }

                ZethropolButton {
                    uiScale: scaling.effectiveScale
                    textScale: scaling.effectiveTextScale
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

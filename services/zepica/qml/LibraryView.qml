import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: library
    objectName: "zepicaLibraryView"

    property string searchQuery: ""
    property string modeFilter: "all"
    property string modelFilter: "all"
    property string backendFilter: "all"
    property string evidenceFilter: "all"
    property string dateFilter: ""
    property var records: []
    property var selectedRecord: null
    property var integrityResult: null
    property bool confirmDeletePending: false
    property string diagnosticText: ""

    function refreshDiagnostics() {
        diagnosticText = selectedRecord && selectedRecord.diagnosticsPath
                         ? ZepicaBridge.diagnosticLog(selectedRecord.recordId)
                         : ""
    }

    onSelectedRecordChanged: refreshDiagnostics()

    readonly property bool compactLayout: width < 880
    readonly property bool hasActiveFilters: searchQuery.length > 0
                                             || modeFilter !== "all"
                                             || modelFilter !== "all"
                                             || backendFilter !== "all"
                                             || evidenceFilter !== "all"
                                             || dateFilter.length > 0

    function clearFilters() {
        searchQuery = ""
        modeFilter = "all"
        modelFilter = "all"
        backendFilter = "all"
        evidenceFilter = "all"
        dateFilter = ""
        searchInput.text = ""
        modelFilterInput.text = ""
        dateFilterInput.text = ""
        refreshRecords()
    }

    function refreshRecords() {
        records = ZepicaBridge.libraryRecords(
            searchQuery, modeFilter, modelFilter, backendFilter, evidenceFilter, dateFilter)
        if (selectedRecord) {
            let found = null
            for (let i = 0; i < records.length; ++i) {
                if (records[i].recordId === selectedRecord.recordId) {
                    found = records[i]
                    break
                }
            }
            selectedRecord = found
            if (!found) integrityResult = null
        }
        confirmDeletePending = false
    }

    Component.onCompleted: refreshRecords()

    Connections {
        target: ZepicaBridge
        function onCountsChanged() {
            library.refreshRecords()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: ZepicaTheme.spacingMd

        // Filter & Search Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: filterCol.implicitHeight + ZepicaTheme.spacingMd * 2
            radius: ZepicaTheme.radiusLg
            color: ZepicaTheme.bgSurface
            border.width: 1
            border.color: ZepicaTheme.borderSubtle

            ColumnLayout {
                id: filterCol
                anchors.fill: parent
                anchors.margins: ZepicaTheme.spacingMd
                spacing: ZepicaTheme.spacingSm

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ZepicaTheme.spacingSm

                    Text {
                        text: "Görsel Kütüphanesi (" + library.records.length + ")"
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                    }

                    ZepicaField {
                        id: searchInput
                        objectName: "librarySearchInput"
                        Layout.fillWidth: true
                        placeholderText: "Prompt veya model kimliği ara..."
                        onTextChanged: {
                            library.searchQuery = text
                            library.refreshRecords()
                        }
                    }

                    ZethropolButton {
                        text: "Yenile"
                        tone: "tertiary"
                        implicitHeight: 32
                        onClicked: {
                            ZepicaBridge.reload()
                            library.refreshRecords()
                        }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: ZepicaTheme.spacingXs

                    ZethropolButton {
                        text: "Tümü"
                        checkable: true
                        checked: library.modeFilter === "all"
                        implicitHeight: 26
                        onClicked: { library.modeFilter = "all"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "Anime"
                        checkable: true
                        checked: library.modeFilter === "anime"
                        implicitHeight: 26
                        onClicked: { library.modeFilter = "anime"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "Fotogerçekçi"
                        checkable: true
                        checked: library.modeFilter === "photorealistic"
                        implicitHeight: 26
                        onClicked: { library.modeFilter = "photorealistic"; library.refreshRecords() }
                    }

                    Rectangle { width: 1; height: 22; color: ZepicaTheme.borderSubtle }

                    ZethropolButton {
                        text: "Tüm Kanıtlar"
                        checkable: true
                        checked: library.evidenceFilter === "all"
                        implicitHeight: 26
                        onClicked: { library.evidenceFilter = "all"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "local-verified"
                        checkable: true
                        checked: library.evidenceFilter === "local-verified"
                        implicitHeight: 26
                        onClicked: { library.evidenceFilter = "local-verified"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "remote-self-attested"
                        checkable: true
                        checked: library.evidenceFilter === "remote-self-attested"
                        implicitHeight: 26
                        onClicked: { library.evidenceFilter = "remote-self-attested"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "local-preview"
                        checkable: true
                        checked: library.evidenceFilter === "local-preview"
                        implicitHeight: 26
                        onClicked: { library.evidenceFilter = "local-preview"; library.refreshRecords() }
                    }

                    Rectangle { width: 1; height: 22; color: ZepicaTheme.borderSubtle }

                    ZethropolButton {
                        text: "Tüm Arka Uçlar"
                        checkable: true
                        checked: library.backendFilter === "all"
                        implicitHeight: 26
                        onClicked: { library.backendFilter = "all"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "sdcpp"
                        checkable: true
                        checked: library.backendFilter === "sdcpp"
                        implicitHeight: 26
                        onClicked: { library.backendFilter = "sdcpp"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "http-worker"
                        checkable: true
                        checked: library.backendFilter === "http-worker"
                        implicitHeight: 26
                        onClicked: { library.backendFilter = "http-worker"; library.refreshRecords() }
                    }
                    ZethropolButton {
                        text: "local-dev"
                        checkable: true
                        checked: library.backendFilter === "local-dev"
                        implicitHeight: 26
                        onClicked: { library.backendFilter = "local-dev"; library.refreshRecords() }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ZepicaTheme.spacingSm

                    ZepicaField {
                        id: modelFilterInput
                        objectName: "libraryModelFilterInput"
                        Layout.fillWidth: true
                        placeholderText: "Model ID filtresi (boş = tümü)"
                        onTextChanged: {
                            library.modelFilter = text.trim().length > 0 ? text.trim() : "all"
                            library.refreshRecords()
                        }
                    }

                    ZepicaField {
                        id: dateFilterInput
                        objectName: "libraryDateFilterInput"
                        Layout.preferredWidth: 160
                        placeholderText: "Tarih (YYYY-AA-GG)"
                        onTextChanged: {
                            library.dateFilter = text.trim()
                            library.refreshRecords()
                        }
                    }
                }
            }
        }

        // Error / Partial Completion Notification Banner
        Rectangle {
            objectName: "libraryErrorBanner"
            visible: ZepicaBridge.lastError.length > 0
            readonly property bool isPartialWarning: ZepicaBridge.lastError.indexOf("Kısmi tamamlanma:") === 0
            Layout.fillWidth: true
            implicitHeight: libErrText.implicitHeight + 14
            radius: ZepicaTheme.radiusSm
            color: isPartialWarning ? ZepicaTheme.bgSurfaceSecondary : ZepicaTheme.dangerBg
            border.width: 1
            border.color: isPartialWarning ? ZepicaTheme.accentSecondary : ZepicaTheme.dangerBorder

            Text {
                id: libErrText
                objectName: "libraryErrorText"
                anchors.fill: parent
                anchors.margins: 7
                text: ZepicaBridge.lastError
                textFormat: Text.PlainText
                color: ZepicaTheme.textPrimary
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
        }

        // Main Grid + Detail Split
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: ZepicaTheme.spacingMd

            // Thumbnail Grid
            Rectangle {
                visible: !library.compactLayout || library.selectedRecord === null
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: ZepicaTheme.radiusLg
                color: ZepicaTheme.bgSurface
                border.width: 1
                border.color: ZepicaTheme.borderSubtle
                clip: true

                ColumnLayout {
                    anchors.centerIn: parent
                    z: 2
                    visible: library.records.length === 0
                    spacing: ZepicaTheme.spacingSm

                    Text {
                        objectName: "libraryEmptyStateLabel"
                        Layout.alignment: Qt.AlignHCenter
                        text: (ZepicaBridge.totalCount > 0 && library.hasActiveFilters)
                              ? "Aktif filtrelere uyan görsel bulunamadı."
                              : "Kayıtlı tamamlanmış görsel bulunamadı."
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textSecondary
                        font.pixelSize: 13
                    }

                    ZethropolButton {
                        objectName: "libraryClearFiltersButton"
                        Layout.alignment: Qt.AlignHCenter
                        visible: ZepicaBridge.totalCount > 0 && library.hasActiveFilters
                        text: "Filtreleri Temizle"
                        tone: "tertiary"
                        onClicked: library.clearFilters()
                    }
                }

                GridView {
                    id: libraryGrid
                    objectName: "zepicaLibraryGrid"
                    anchors.fill: parent
                    anchors.margins: ZepicaTheme.spacingMd
                    clip: true
                    cellWidth: Math.max(180, Math.floor(width / Math.max(1, Math.floor(width / 200))))
                    cellHeight: 210
                    model: library.records

                    delegate: Item {
                        required property var modelData
                        width: libraryGrid.cellWidth
                        height: libraryGrid.cellHeight

                        readonly property bool isSelected: library.selectedRecord !== null
                            && library.selectedRecord.recordId === modelData.recordId

                        Rectangle {
                            objectName: "libraryCard_" + modelData.recordId
                            anchors.fill: parent
                            anchors.margins: 5
                            radius: ZepicaTheme.radiusMd
                            color: ZepicaTheme.bgSurfaceSecondary
                            border.width: 1
                            border.color: isSelected ? ZepicaTheme.accentPrimary : ZepicaTheme.borderSubtle
                            clip: true

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    library.selectedRecord = modelData
                                    library.integrityResult = null
                                    library.confirmDeletePending = false
                                }
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 6

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    radius: ZepicaTheme.radiusSm
                                    color: ZepicaTheme.bgInput
                                    clip: true

                                    Image {
                                        anchors.fill: parent
                                        anchors.margins: 2
                                        fillMode: Image.PreserveAspectFit
                                        asynchronous: true
                                        cache: false
                                        source: modelData.imageExists ? ("file://" + modelData.imagePath) : ""
                                    }

                                    Text {
                                        anchors.centerIn: parent
                                        visible: !modelData.imageExists
                                        text: "Dosya eksik"
                                        textFormat: Text.PlainText
                                        color: ZepicaTheme.danger
                                        font.pixelSize: 11
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.prompt
                                    textFormat: Text.PlainText
                                    color: ZepicaTheme.textPrimary
                                    font.pixelSize: 11
                                    font.bold: true
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.outputKind + " • " + modelData.imgWidth + "x" + modelData.imgHeight
                                    textFormat: Text.PlainText
                                    color: ZepicaTheme.textSecondary
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }
            }

            // Detail Inspector Panel
            Rectangle {
                visible: library.selectedRecord !== null
                Layout.preferredWidth: library.compactLayout ? library.width : 370
                Layout.fillWidth: library.compactLayout
                Layout.fillHeight: true
                radius: ZepicaTheme.radiusLg
                color: ZepicaTheme.bgSurface
                border.width: 1
                border.color: ZepicaTheme.borderSubtle
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: ZepicaTheme.spacingMd
                    spacing: ZepicaTheme.spacingSm

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: "Görsel Detayı"
                            textFormat: Text.PlainText
                            color: ZepicaTheme.textPrimary
                            font.pixelSize: 14
                            font.bold: true
                        }
                        ZethropolButton {
                            text: "Kapat"
                            tone: "tertiary"
                            implicitHeight: 26
                            onClicked: {
                                library.selectedRecord = null
                                library.confirmDeletePending = false
                            }
                        }
                    }

                    // Large uncropped image viewer (adaptive height so footer actions never overflow)
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.max(120, Math.min(220, library.height * 0.24))
                        radius: ZepicaTheme.radiusSm
                        color: ZepicaTheme.bgInput
                        border.width: 1
                        border.color: ZepicaTheme.borderSubtle
                        clip: true

                        Image {
                            id: detailImg
                            objectName: "libraryDetailImage"
                            anchors.fill: parent
                            anchors.margins: 4
                            fillMode: Image.PreserveAspectFit
                            cache: false
                            source: (library.selectedRecord && library.selectedRecord.imageExists)
                                ? ("file://" + library.selectedRecord.imagePath)
                                : ""
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: library.selectedRecord !== null
                                     && (!library.selectedRecord.imageExists || detailImg.status === Image.Error)
                            text: "Görsel dosyası eksik veya açılamıyor."
                            textFormat: Text.PlainText
                            color: ZepicaTheme.danger
                            font.pixelSize: 12
                        }
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 0
                        clip: true
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        ColumnLayout {
                            width: parent.width
                            spacing: 4

                            Text {
                                Layout.fillWidth: true
                                text: "Prompt: " + (library.selectedRecord ? library.selectedRecord.prompt : "")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textPrimary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: library.selectedRecord !== null && library.selectedRecord.negativePrompt.length > 0
                                text: "Negatif: " + (library.selectedRecord ? library.selectedRecord.negativePrompt : "")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Model: " + (library.selectedRecord ? (library.selectedRecord.modelId + " (" + library.selectedRecord.modelVersion + ")") : "Unknown")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Mod / Profil: " + (library.selectedRecord ? (library.selectedRecord.modeLabel + " • " + library.selectedRecord.profileName) : "")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Çözünürlük / Seed: " + (library.selectedRecord ? (library.selectedRecord.imgWidth + "x" + library.selectedRecord.imgHeight + " • Seed " + library.selectedRecord.seed) : "")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Backend: " + (library.selectedRecord ? library.selectedRecord.backendMode : "unknown")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 11
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Çıktı / Kanıt: " + (library.selectedRecord ? (library.selectedRecord.outputKind + " • " + library.selectedRecord.evidenceSource) : "unknown")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.accentPrimary
                                font.pixelSize: 11
                                font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                text: "Tarih: " + (library.selectedRecord ? library.selectedRecord.createdAt : "")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textMuted
                                font.pixelSize: 10
                            }
                            Text {
                                objectName: "libraryDetailShaLabel"
                                Layout.fillWidth: true
                                text: "SHA-256: " + (library.selectedRecord && library.selectedRecord.sha256 && library.selectedRecord.sha256.length >= 12
                                      ? (library.selectedRecord.sha256.slice(0, 12) + "...")
                                      : "Belirlenmedi")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textSecondary
                                font.pixelSize: 10
                            }
                            Text {
                                objectName: "libraryDetailPathLabel"
                                Layout.fillWidth: true
                                text: "Dosya: " + (library.selectedRecord && library.selectedRecord.imagePath && library.selectedRecord.imagePath.length > 0
                                      ? library.selectedRecord.imagePath
                                      : "Belirlenmedi")
                                textFormat: Text.PlainText
                                color: ZepicaTheme.textMuted
                                font.pixelSize: 10
                                wrapMode: Text.WrapAnywhere
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: diagnosticsColumn.implicitHeight + ZepicaTheme.spacingSm * 2
                                color: ZepicaTheme.bgInput
                                radius: ZepicaTheme.radiusSm
                                border.width: 1
                                border.color: ZepicaTheme.borderSubtle

                                ColumnLayout {
                                    id: diagnosticsColumn
                                    anchors.fill: parent
                                    anchors.margins: ZepicaTheme.spacingSm
                                    spacing: ZepicaTheme.spacingXs
                                    Text {
                                        text: "Diagnostics"
                                        color: ZepicaTheme.textPrimary
                                        font.bold: true
                                        font.pixelSize: 12
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Durum: " + (library.selectedRecord && library.selectedRecord.diagnosticsPersisted ? "kaydedildi" : "kaydedilmedi")
                                        color: library.selectedRecord && library.selectedRecord.diagnosticsPersisted ? ZepicaTheme.accentPrimary : ZepicaTheme.danger
                                        font.pixelSize: 10
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        text: "Yol: " + (library.selectedRecord && library.selectedRecord.diagnosticsPath ? library.selectedRecord.diagnosticsPath : "Belirlenmedi")
                                        color: ZepicaTheme.textMuted
                                        font.pixelSize: 10
                                        wrapMode: Text.WrapAnywhere
                                    }
                                    ScrollView {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 120
                                        TextArea {
                                            width: parent.width
                                            text: library.diagnosticText
                                            readOnly: true
                                            wrapMode: TextArea.Wrap
                                            selectByMouse: true
                                            color: ZepicaTheme.textSecondary
                                            font.pixelSize: 9
                                        }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        ZethropolButton {
                                            text: "Yenile"
                                            implicitHeight: 24
                                            onClicked: library.refreshDiagnostics()
                                        }
                                        ZethropolButton {
                                            text: "Diagnostics Sil"
                                            tone: "danger"
                                            implicitHeight: 24
                                            onClicked: {
                                                if (library.selectedRecord && ZepicaBridge.deleteDiagnostic(library.selectedRecord.recordId)) {
                                                    library.diagnosticText = ""
                                                    library.refreshRecords()
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Integrity verification action bar (pinned below ScrollView so it stays within window bounds)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: ZepicaTheme.spacingXs
                        ZethropolButton {
                            objectName: "libraryVerifyIntegrityButton"
                            text: "Bütünlüğü Doğrula (SHA-256)"
                            implicitHeight: 26
                            onClicked: {
                                if (library.selectedRecord) {
                                    library.integrityResult = ZepicaBridge.verifyRecordIntegrity(library.selectedRecord.recordId)
                                }
                            }
                        }
                        Text {
                            objectName: "libraryIntegrityStatusLabel"
                            Layout.fillWidth: true
                            visible: library.integrityResult !== null
                            text: library.integrityResult
                                  ? ("Bütünlük: " + library.integrityResult.status + " — " + library.integrityResult.detail)
                                  : ""
                            textFormat: Text.PlainText
                            color: (library.integrityResult && library.integrityResult.status === "verified")
                                   ? ZepicaTheme.accentPrimary
                                   : ZepicaTheme.danger
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                        }
                    }

                    // Explicit-confirmation delete (only clears selection when deleteRecord succeeds)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: ZepicaTheme.spacingXs

                        ZethropolButton {
                            visible: !library.confirmDeletePending
                            Layout.fillWidth: true
                            text: "Kaydı Sil"
                            tone: "danger"
                            onClicked: library.confirmDeletePending = true
                        }

                        ZethropolButton {
                            visible: library.confirmDeletePending
                            Layout.fillWidth: true
                            text: "Silmeyi Onayla"
                            tone: "danger"
                            onClicked: {
                                if (library.selectedRecord) {
                                    const deleted = ZepicaBridge.deleteRecord(library.selectedRecord.recordId)
                                    library.confirmDeletePending = false
                                    if (deleted) {
                                        library.selectedRecord = null
                                        library.integrityResult = null
                                        library.refreshRecords()
                                    }
                                }
                            }
                        }

                        ZethropolButton {
                            visible: library.confirmDeletePending
                            tone: "tertiary"
                            text: "Vazgeç"
                            onClicked: library.confirmDeletePending = false
                        }
                    }
                }
            }
        }
    }
}

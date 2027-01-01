import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    width: 1120
    height: 740
    minimumWidth: 840
    minimumHeight: 560
    visible: true
    title: "Zethropol RecipeBook v0.2.0 — Tarif, Porsiyon & Alışveriş Listesi"
    color: root.bgCanvas

    Settings {
        id: uiSettings
        category: "Appearance"
        property string themeName: "Neon Navy"
    }

    readonly property var themes: ({
        "Neon Navy": {
            gradTop: "#070C18", gradMid: "#0B1326", gradBot: "#070D1B",
            bgHeader: "#0E172A", bgCard: "#0E172A", bgCardAlt: "#101D38", bgInput: "#091020",
            borderSubtle: "#2B38BDF8", borderStrong: "#4838BDF8",
            textPrimary: "#F8FAFC", textSecondary: "#94A3B8", textMuted: "#64748B",
            accent: "#38BDF8", accentHover: "#7DD3FC", accentText: "#06101D", shadowColor: "#4838BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgHeader: "#20170E", bgCard: "#231910", bgCardAlt: "#2B1F14", bgInput: "#19120B",
            borderSubtle: "#33F59E0B", borderStrong: "#55F59E0B",
            textPrimary: "#FEF3C7", textSecondary: "#D6B892", textMuted: "#9A7E5C",
            accent: "#F59E0B", accentHover: "#FBBF24", accentText: "#1A1106", shadowColor: "#48F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgHeader: "#323C4A", bgCard: "#36404E", bgCardAlt: "#2E3744", bgInput: "#252C36",
            borderSubtle: "#485466", borderStrong: "#5BA8B8",
            textPrimary: "#E2E7EE", textSecondary: "#A5B2C4", textMuted: "#78869B",
            accent: "#5BA8B8", accentHover: "#6FB8C7", accentText: "#142029", shadowColor: "#485BA8B8"
        }
    })
    readonly property var activeTheme: themes[uiSettings.themeName] || themes["Neon Navy"]
    readonly property color bgCanvas: activeTheme.gradMid
    readonly property color bgHeader: activeTheme.bgHeader
    readonly property color bgCard: activeTheme.bgCard
    readonly property color bgCardAlt: activeTheme.bgCardAlt
    readonly property color bgInput: activeTheme.bgInput
    readonly property color borderSubtle: activeTheme.borderSubtle
    readonly property color borderStrong: activeTheme.borderStrong
    readonly property color textPrimary: activeTheme.textPrimary
    readonly property color textSecondary: activeTheme.textSecondary
    readonly property color textMuted: activeTheme.textMuted
    readonly property color accent: activeTheme.accent
    readonly property color accentHover: activeTheme.accentHover
    readonly property color accentText: activeTheme.accentText
    readonly property color shadowColor: activeTheme.shadowColor
    readonly property color accentEmerald: "#10B981"
    readonly property color accentAmber: "#F59E0B"
    readonly property color accentDanger: "#EF4444"

    property int rightTab: 0
    property bool focusMode: false
    property var scannedDuplicates: []
    property var checkedIngredients: ({})

    function categoryColor(cat) {
        switch (cat) {
        case "Çorba": return "#F59E0B"
        case "Ana Yemek": return "#38BDF8"
        case "Pilav & Makarna": return "#FACC15"
        case "Hamur İşi & Börek": return "#FB923C"
        case "Salata": return "#10B981"
        case "Kahvaltı": return "#F472B6"
        case "Tatlı": return "#C084FC"
        case "Atıştırmalık": return "#2DD4BF"
        case "Kahve & İçecek": return "#D97706"
        default: return "#38BDF8"
        }
    }

    function recipeStepLines() {
        var raw = (RecipeBook.selectedRecipe.steps || "").trim()
        if (!raw) return []
        var lines = raw.split(/\n+/)
        var out = []
        for (var i = 0; i < lines.length; ++i) {
            var s = lines[i].trim()
            if (s.length > 0) out.push(s)
        }
        return out
    }

    Rectangle {
        anchors.fill: parent
        z: -1
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.activeTheme.gradTop }
            GradientStop { position: 0.5; color: root.activeTheme.gradMid }
            GradientStop { position: 1.0; color: root.activeTheme.gradBot }
        }
    }

    Connections {
        target: RecipeBook
        function onPendingDuplicateChanged() {
            if (RecipeBook.hasPendingDuplicate) {
                duplicateConflictDialog.open()
            }
        }
        function onSelectionChanged() {
            root.checkedIngredients = ({})
        }
    }

    Dialog {
        id: duplicateConflictDialog
        title: "Benzer veya Tekrar Tarif Tespit Edildi"
        modal: true
        anchors.centerIn: parent
        width: 540

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            Text {
                Layout.fillWidth: true
                text: "Eklemek istediğin \"" + (RecipeBook.pendingDuplicateCandidate.title || "") + "\" tarifi, defterindeki mevcut tarif(ler)le yüksek benzerlik taşıyor:"
                wrapMode: Text.Wrap
                font.bold: true
            }

            Repeater {
                model: RecipeBook.pendingDuplicates
                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: dupCol.implicitHeight + 14
                    radius: 8
                    color: root.bgCardAlt
                    border.color: modelData.score >= 85 ? root.accentAmber : root.accent

                    ColumnLayout {
                        id: dupCol
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: modelData.existingTitle + " (" + modelData.existingCategory + ")"
                                color: root.textPrimary
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "%" + modelData.score + " Benzer"
                                color: modelData.score >= 85 ? root.accentAmber : root.accent
                                font.bold: true
                            }
                        }
                        Text {
                            text: "Neden: " + modelData.reason
                            color: root.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Text {
                            visible: modelData.sharedIngredients.length > 0
                            text: "Ortak ana malzemeler: " + modelData.sharedIngredients
                            color: root.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Text {
                            visible: modelData.diffSummary.length > 0
                            text: "Farklar: " + modelData.diffSummary
                            color: root.accent
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Button {
                    text: "Vazgeç (Mevcutu Aç)"
                    onClicked: {
                        duplicateConflictDialog.close()
                        RecipeBook.resolvePendingDuplicate("cancel")
                    }
                }
                Button {
                    text: "Mevcutla Birleştir"
                    onClicked: {
                        duplicateConflictDialog.close()
                        RecipeBook.resolvePendingDuplicate("merge")
                    }
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: "Yine de Ayrı Ekle"
                    onClicked: {
                        duplicateConflictDialog.close()
                        RecipeBook.resolvePendingDuplicate("add_anyway")
                    }
                }
            }
        }
    }

    Dialog {
        id: duplicateScanDialog
        title: "Defterdeki Benzer / Yöresel Eşleşen Tarifler"
        modal: true
        anchors.centerIn: parent
        width: 540
        standardButtons: Dialog.Close

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            Text {
                visible: root.scannedDuplicates.length === 0
                text: "Harika! Defterinde yüksek benzerlik taşıyan tekrar tarif bulunamadı."
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }

            Repeater {
                model: root.scannedDuplicates
                delegate: Rectangle {
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: scCol.implicitHeight + 14
                    radius: 8
                    color: root.bgCardAlt
                    border.color: root.borderSubtle

                    ColumnLayout {
                        id: scCol
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 3
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: modelData.firstTitle + "  ↔  " + modelData.secondTitle
                                color: root.textPrimary
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "%" + modelData.score
                                color: root.accentAmber
                                font.bold: true
                            }
                            Button {
                                text: "Aç"
                                onClicked: {
                                    RecipeBook.selectRecipeById(modelData.secondId)
                                    duplicateScanDialog.close()
                                }
                            }
                        }
                        Text {
                            text: modelData.reason + (modelData.diffSummary.length > 0 ? (" • " + modelData.diffSummary) : "")
                            color: root.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: importBookDialog
        title: "Tarif Kitabı / PDF / JSON İçe Aktar"
        nameFilters: ["Tarif Kitapları (*.pdf *.json *.md *.txt)", "Tüm Dosyalar (*)"]
        onAccepted: RecipeBook.importRecipesFromFile(selectedFile)
    }

    FileDialog {
        id: exportAllDialog
        fileMode: FileDialog.SaveFile
        title: "Tüm Tarifleri Dışa Aktar (JSON)"
        onAccepted: RecipeBook.exportAllRecipes("json", selectedFile)
    }

    Dialog {
        id: webImportDialog
        title: "İnternetten Tarif Ara veya URL Yapıştır"
        modal: true
        anchors.centerIn: parent
        width: 480
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            RecipeBook.searchAndImportRecipe(webQueryField.text)
            webQueryField.text = ""
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Text {
                text: "Yemek/içecek adı (örn. San Sebastian Cheesecake) veya doğrudan tarif linki girin:"
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            TextField {
                id: webQueryField
                Layout.fillWidth: true
                placeholderText: "örn. Iced Caramel Macchiato veya https://..."
            }
        }
    }

    Dialog {
        id: addDialog
        title: "Yeni Tarif Ekle"
        modal: true
        anchors.centerIn: parent
        width: 480
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            RecipeBook.addRecipe(titleField.text, catField.currentText, servingsSpin.value, ingArea.text, stepsArea.text, videoUrlField.text)
            titleField.text = ""
            ingArea.text = ""
            stepsArea.text = ""
            videoUrlField.text = ""
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: titleField; Layout.fillWidth: true; placeholderText: "Tarif adı" }
            RowLayout {
                Layout.fillWidth: true
                ComboBox { id: catField; model: RecipeBook.categories; Layout.fillWidth: true }
                SpinBox { id: servingsSpin; from: 1; to: 24; value: 4 }
            }
            TextField { id: videoUrlField; Layout.fillWidth: true; placeholderText: "Video bağlantısı (isteğe bağlı, örn. https://youtube.com/...)" }
            TextArea { id: ingArea; Layout.fillWidth: true; Layout.preferredHeight: 90; placeholderText: "Malzemeler (her satır: Ad | Miktar | Birim)" }
            TextArea { id: stepsArea; Layout.fillWidth: true; Layout.preferredHeight: 90; placeholderText: "Hazırlanış adımları..." }
        }
    }

    Dialog {
        id: editDialog
        title: "Tarifi Düzenle"
        modal: true
        anchors.centerIn: parent
        width: 500
        standardButtons: Dialog.Save | Dialog.Cancel
        onAccepted: {
            RecipeBook.updateSelectedRecipe(editTitleField.text, editCatField.currentText, editServingsSpin.value, editIngArea.text, editStepsArea.text, editVideoUrlField.text)
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: editTitleField; Layout.fillWidth: true; placeholderText: "Tarif adı" }
            RowLayout {
                Layout.fillWidth: true
                ComboBox { id: editCatField; model: RecipeBook.categories; Layout.fillWidth: true }
                SpinBox { id: editServingsSpin; from: 1; to: 24; value: 4 }
            }
            TextField { id: editVideoUrlField; Layout.fillWidth: true; placeholderText: "Video bağlantısı (isteğe bağlı)" }
            TextArea { id: editIngArea; Layout.fillWidth: true; Layout.preferredHeight: 100; placeholderText: "Malzemeler (her satır: Ad | Miktar | Birim)" }
            TextArea { id: editStepsArea; Layout.fillWidth: true; Layout.preferredHeight: 110; placeholderText: "Hazırlanış adımları..." }
        }
    }

    Dialog {
        id: deleteConfirmDialog
        title: "Tarifi Sil"
        modal: true
        anchors.centerIn: parent
        width: 380
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: RecipeBook.deleteSelectedRecipe()

        Text {
            text: "\"" + (RecipeBook.selectedRecipe.title || "") + "\" tarifini kalıcı olarak silmek istiyor musunuz?"
            wrapMode: Text.Wrap
            width: parent.width
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Futuristic Glass + Neon Drop-Shadow Header
        Item {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 24

            Rectangle {
                id: headerBg
                anchors.fill: parent
                radius: 14
                color: root.bgHeader
                border.color: root.borderSubtle
                border.width: 1
            }

            MultiEffect {
                source: headerBg
                anchors.fill: headerBg
                shadowEnabled: true
                shadowColor: root.shadowColor
                shadowBlur: 0.75
                shadowVerticalOffset: 5
                shadowHorizontalOffset: 0
                z: -1
            }

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Image {
                        source: "qrc:/icons/zethropol-recipe-book.png"
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            spacing: 8
                            Text {
                                text: "Zethropol RecipeBook"
                                color: root.textPrimary
                                font.pixelSize: 19
                                font.bold: true
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                radius: 10
                                color: root.bgCardAlt
                                border.color: root.accent
                                implicitHeight: 20
                                implicitWidth: verText.implicitWidth + 14
                                Text {
                                    id: verText
                                    anchors.centerIn: parent
                                    text: "v0.2.0"
                                    color: root.accentHover
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                            Rectangle {
                                radius: 10
                                color: root.bgCardAlt
                                border.color: root.accentEmerald
                                implicitHeight: 20
                                implicitWidth: countText.implicitWidth + 14
                                Text {
                                    id: countText
                                    anchors.centerIn: parent
                                    text: RecipeBook.totalRecipeCount + " tarif"
                                    color: root.accentEmerald
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }

                        Text {
                            text: "Akıllı Tarif Defteri · Otomatik Porsiyon Ölçekleme · Alışveriş Listesi"
                            color: root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ComboBox {
                        id: recipeThemeCombo
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                        implicitWidth: 124
                        font.pixelSize: 11
                        onActivated: uiSettings.themeName = currentText
                    }

                    Button {
                        text: RecipeBook.busy ? "Aranıyor..." : "İnternetten Ara & Ekle"
                        enabled: !RecipeBook.busy
                        leftPadding: 14; rightPadding: 14; topPadding: 7; bottomPadding: 7
                        onClicked: webImportDialog.open()
                        background: Rectangle {
                            radius: 10
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: root.accentEmerald }
                                GradientStop { position: 1.0; color: root.accentEmerald }
                            }
                            border.color: root.accentEmerald
                            border.width: 1
                        }
                        contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "+ Yeni Tarif"
                        leftPadding: 14; rightPadding: 14; topPadding: 7; bottomPadding: 7
                        onClicked: addDialog.open()
                        background: Rectangle {
                            radius: 10
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: root.accent }
                                GradientStop { position: 1.0; color: root.accent }
                            }
                            border.color: root.accent
                            border.width: 1
                        }
                        contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    Button {
                        text: "Kategorize Et"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: RecipeBook.recategorizeAllRecipes()
                        background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.accentAmber; border.width: 1 }
                        contentItem: Text { text: parent.text; color: root.accentAmber; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "Benzerleri Tara"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: {
                            root.scannedDuplicates = RecipeBook.scanExistingDuplicates(65)
                            duplicateScanDialog.open()
                        }
                        background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.borderStrong; border.width: 1 }
                        contentItem: Text { text: parent.text; color: root.textPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "PDF / Kitap Al"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: importBookDialog.open()
                        background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.accent; border.width: 1 }
                        contentItem: Text { text: parent.text; color: root.textPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "Toplu Yedekle"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: exportAllDialog.open()
                        background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.borderStrong; border.width: 1 }
                        contentItem: Text { text: parent.text; color: root.accentHover; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: root.focusMode ? "Pişirme Modundan Çık" : "Pişirme Modu"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: root.focusMode = !root.focusMode
                        background: Rectangle {
                            radius: 8
                            color: root.focusMode ? root.bgCardAlt : root.bgCardAlt
                            border.color: root.focusMode ? root.accent : root.borderSubtle
                            border.width: 1
                        }
                        contentItem: Text {
                            text: parent.text
                            color: root.focusMode ? root.textPrimary : root.accent
                            font.bold: root.focusMode
                            font.pixelSize: 12
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }

        // Main Split
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left: Recipe List (hidden in Focus / Cooking Mode)
            Item {
                visible: !root.focusMode
                Layout.preferredWidth: 330
                Layout.fillHeight: true

                Rectangle {
                    id: leftPanelBg
                    anchors.fill: parent
                    radius: 14
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                }

                MultiEffect {
                    source: leftPanelBg
                    anchors.fill: leftPanelBg
                    shadowEnabled: true
                    shadowColor: root.shadowColor
                    shadowBlur: 0.75
                    shadowVerticalOffset: 5
                    shadowHorizontalOffset: 0
                    z: -1
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10

                    TextField {
                        id: searchInput
                        Layout.fillWidth: true
                        placeholderText: "Tarif veya malzeme ara..."
                        text: RecipeBook.searchQuery
                        onTextChanged: RecipeBook.searchQuery = text
                        color: root.textPrimary
                        placeholderTextColor: root.textMuted
                        leftPadding: 12
                        rightPadding: 12
                        background: Rectangle {
                            radius: 10
                            color: root.bgInput
                            border.color: searchInput.activeFocus ? root.accent : root.borderSubtle
                            border.width: searchInput.activeFocus ? 1.5 : 1
                        }
                    }

                    // Futuristic Neon Category Dropdown
                    ComboBox {
                        id: categoryFilterCombo
                        Layout.fillWidth: true
                        implicitHeight: 36
                        model: RecipeBook.filterCategories
                        currentIndex: Math.max(0, RecipeBook.filterCategories.indexOf(RecipeBook.categoryFilter))
                        onActivated: RecipeBook.categoryFilter = currentText

                        displayText: {
                            var cat = currentText || "Tümü"
                            var cnt = RecipeBook.categoryCounts[cat] !== undefined ? RecipeBook.categoryCounts[cat] : 0
                            return cat + "  (" + cnt + ")"
                        }

                        background: Rectangle {
                            radius: 10
                            color: root.bgInput
                            border.color: categoryFilterCombo.popup.visible || categoryFilterCombo.hovered ? root.accent : root.borderSubtle
                            border.width: categoryFilterCombo.popup.visible ? 1.5 : 1
                        }

                        contentItem: RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 28
                            spacing: 8

                            Rectangle {
                                width: 8; height: 8; radius: 4
                                color: root.categoryColor(categoryFilterCombo.currentText || "Tümü")
                            }
                            Text {
                                text: categoryFilterCombo.displayText
                                color: root.textPrimary
                                font.pixelSize: 12
                                font.bold: true
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        indicator: Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            text: "▾"
                            color: root.accentHover
                            font.pixelSize: 13
                        }

                        delegate: ItemDelegate {
                            required property string modelData
                            required property int index
                            width: categoryFilterCombo.width
                            highlighted: categoryFilterCombo.highlightedIndex === index

                            contentItem: RowLayout {
                                spacing: 8
                                Rectangle {
                                    width: 7; height: 7; radius: 4
                                    color: root.categoryColor(modelData)
                                }
                                Text {
                                    text: modelData
                                    color: highlighted ? root.textPrimary : root.textSecondary
                                    font.pixelSize: 12
                                    font.bold: highlighted
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: "(" + (RecipeBook.categoryCounts[modelData] !== undefined ? RecipeBook.categoryCounts[modelData] : 0) + ")"
                                    color: highlighted ? root.accentHover : root.textMuted
                                    font.pixelSize: 11
                                }
                            }

                            background: Rectangle {
                                radius: 6
                                color: highlighted ? root.bgCardAlt : "transparent"
                            }
                        }

                        popup: Popup {
                            y: categoryFilterCombo.height + 4
                            width: categoryFilterCombo.width
                            padding: 4
                            contentItem: ListView {
                                clip: true
                                implicitHeight: contentHeight
                                model: categoryFilterCombo.popup.visible ? categoryFilterCombo.delegateModel : null
                                currentIndex: categoryFilterCombo.highlightedIndex
                            }
                            background: Rectangle {
                                radius: 10
                                color: root.bgInput
                                border.color: root.borderStrong
                                border.width: 1
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 7
                        clip: true
                        model: RecipeBook.recipes
                        delegate: Rectangle {
                            property bool isSelected: index === RecipeBook.selectedIndex
                            property string accent: root.categoryColor(modelData.category)

                            width: ListView.view.width
                            height: 62
                            radius: 10
                            color: isSelected ? root.bgCardAlt : root.bgInput
                            border.color: isSelected ? root.accent : root.borderSubtle
                            border.width: isSelected ? 1.5 : 1

                            Behavior on color { ColorAnimation { duration: 130 } }
                            Behavior on border.color { ColorAnimation { duration: 130 } }

                            // Left neon category accent strip
                            Rectangle {
                                width: 3
                                height: parent.height - 16
                                anchors.left: parent.left
                                anchors.leftMargin: 5
                                anchors.verticalCenter: parent.verticalCenter
                                radius: 2
                                color: accent
                                opacity: isSelected ? 1.0 : 0.65
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: RecipeBook.selectedIndex = index
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 15
                                anchors.rightMargin: 10
                                anchors.topMargin: 8
                                anchors.bottomMargin: 8
                                spacing: 4

                                Text {
                                    text: modelData.title
                                    color: root.textPrimary
                                    font.bold: true
                                    font.pixelSize: 13
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Rectangle {
                                        radius: 6
                                        color: "#14FFFFFF"
                                        border.color: accent
                                        border.width: 0.8
                                        implicitHeight: 18
                                        implicitWidth: catLbl.implicitWidth + 10
                                        Text {
                                            id: catLbl
                                            anchors.centerIn: parent
                                            text: modelData.category
                                            color: accent
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }

                                    Text {
                                        text: modelData.servings + " kişilik"
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                    }

                                    Text {
                                        visible: Boolean(modelData.videoUrl)
                                        text: "▶ Video"
                                        color: root.accent
                                        font.pixelSize: 10
                                        font.bold: true
                                    }

                                    Item { Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }
            }

            // Right: Recipe Details & Shopping List
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Rectangle {
                    id: rightPanelBg
                    anchors.fill: parent
                    radius: 14
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                }

                MultiEffect {
                    source: rightPanelBg
                    anchors.fill: rightPanelBg
                    shadowEnabled: true
                    shadowColor: root.shadowColor
                    shadowBlur: 0.75
                    shadowVerticalOffset: 5
                    shadowHorizontalOffset: 0
                    z: -1
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        // Segmented Control
                        Rectangle {
                            radius: 10
                            color: root.bgInput
                            border.color: root.borderSubtle
                            implicitHeight: 36
                            implicitWidth: segRow.implicitWidth + 8

                            Row {
                                id: segRow
                                anchors.centerIn: parent
                                spacing: 4

                                Button {
                                    text: "Tarif Detayı"
                                    leftPadding: 14; rightPadding: 14; topPadding: 5; bottomPadding: 5
                                    onClicked: root.rightTab = 0
                                    background: Rectangle {
                                        radius: 8
                                        color: root.rightTab === 0 ? root.accent : "transparent"
                                        border.color: root.rightTab === 0 ? root.accent : "transparent"
                                    }
                                    contentItem: Text { text: parent.text; color: root.rightTab === 0 ? root.textPrimary : root.textSecondary; font.bold: root.rightTab === 0; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }

                                Button {
                                    text: "Alışveriş Listesi (" + RecipeBook.shoppingList.length + ")"
                                    leftPadding: 14; rightPadding: 14; topPadding: 5; bottomPadding: 5
                                    onClicked: root.rightTab = 1
                                    background: Rectangle {
                                        radius: 8
                                        color: root.rightTab === 1 ? root.accent : "transparent"
                                        border.color: root.rightTab === 1 ? root.accent : "transparent"
                                    }
                                    contentItem: Text { text: parent.text; color: root.rightTab === 1 ? root.textPrimary : root.textSecondary; font.bold: root.rightTab === 1; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: root.rightTab === 0 && RecipeBook.selectedRecipe.title !== undefined
                            text: "Düzenle"
                            leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                            onClicked: {
                                var rec = RecipeBook.selectedRecipe
                                editTitleField.text = rec.title || ""
                                var idx = editCatField.find(rec.category || "Ana Yemek")
                                editCatField.currentIndex = idx >= 0 ? idx : 1
                                editServingsSpin.value = rec.servings || 4
                                editVideoUrlField.text = rec.videoUrl || ""
                                editIngArea.text = RecipeBook.formatSelectedIngredientsForEdit()
                                editStepsArea.text = rec.steps || ""
                                editDialog.open()
                            }
                            background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.accent }
                            contentItem: Text { text: parent.text; color: root.accentHover; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            visible: root.rightTab === 0 && RecipeBook.selectedRecipe.title !== undefined
                            text: "Sil"
                            leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                            onClicked: deleteConfirmDialog.open()
                            background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.accentDanger }
                            contentItem: Text { text: parent.text; color: root.accentDanger; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            visible: root.rightTab === 0 && RecipeBook.selectedRecipe.title !== undefined
                            text: "Alışverişe Ekle"
                            leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                            onClicked: RecipeBook.addSelectedToShoppingList()
                            background: Rectangle { radius: 8; color: root.accentEmerald; border.color: root.accentEmerald }
                            contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    // Tab 0: Recipe Detail
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.rightTab === 0
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Text {
                                    text: RecipeBook.selectedRecipe.title || "Tarif Seçin"
                                    color: root.textPrimary
                                    font.pixelSize: root.focusMode ? 24 : 20
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Rectangle {
                                    visible: Boolean(RecipeBook.selectedRecipe.category)
                                    property string accent: root.categoryColor(RecipeBook.selectedRecipe.category || "")
                                    radius: 8
                                    color: "#14FFFFFF"
                                    border.color: accent
                                    implicitHeight: 20
                                    implicitWidth: detailCatLbl.implicitWidth + 14
                                    Text {
                                        id: detailCatLbl
                                        anchors.centerIn: parent
                                        text: RecipeBook.selectedRecipe.category || ""
                                        color: parent.accent
                                        font.pixelSize: 11
                                        font.bold: true
                                    }
                                }
                            }

                            // Capsule Portion Scaler
                            Rectangle {
                                radius: 18
                                color: root.bgInput
                                border.color: root.borderStrong
                                implicitHeight: 36
                                implicitWidth: portionRow.implicitWidth + 12

                                Row {
                                    id: portionRow
                                    anchors.centerIn: parent
                                    spacing: 8

                                    Button {
                                        text: "−"
                                        implicitWidth: 28; implicitHeight: 26
                                        onClicked: RecipeBook.targetServings = RecipeBook.targetServings - 1
                                        background: Rectangle { radius: 13; color: root.borderSubtle; border.color: root.borderStrong }
                                        contentItem: Text { text: parent.text; color: root.accentHover; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                    Text {
                                        text: RecipeBook.targetServings + " Kişilik"
                                        color: root.accent
                                        font.bold: true
                                        font.pixelSize: 13
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Button {
                                        text: "+"
                                        implicitWidth: 28; implicitHeight: 26
                                        onClicked: RecipeBook.targetServings = RecipeBook.targetServings + 1
                                        background: Rectangle { radius: 13; color: root.borderSubtle; border.color: root.borderStrong }
                                        contentItem: Text { text: parent.text; color: root.accentHover; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }

                        // Video Banner
                        Rectangle {
                            visible: Boolean(RecipeBook.selectedRecipe.videoUrl)
                            Layout.fillWidth: true
                            implicitHeight: 46
                            radius: 10
                            color: root.bgCardAlt
                            border.color: root.borderStrong

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10

                                Text { text: "▶ Videolu Tarif"; color: root.accent; font.bold: true; font.pixelSize: 12 }
                                Text {
                                    text: RecipeBook.selectedRecipe.videoUrl || ""
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Button {
                                    text: "Videoyu İzle"
                                    leftPadding: 10; rightPadding: 10; topPadding: 4; bottomPadding: 4
                                    onClicked: Qt.openUrlExternally(RecipeBook.selectedRecipe.videoUrl)
                                    background: Rectangle { radius: 6; color: root.accentDanger; border.color: root.accentDanger }
                                    contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "MALZEMELER (ÖLÇEKLENMİŞ)"; color: root.accentHover; font.bold: true; font.pixelSize: 11; font.letterSpacing: 0.8 }
                            Item { Layout.fillWidth: true }
                            Text { text: "Hazırladıklarına tıkla"; color: root.textMuted; font.pixelSize: 10 }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.focusMode ? 220 : 185
                            spacing: 5
                            clip: true
                            model: RecipeBook.scaledIngredients
                            delegate: Rectangle {
                                property bool done: Boolean(root.checkedIngredients[index])
                                width: ListView.view.width
                                height: root.focusMode ? 40 : 34
                                radius: 8
                                color: done ? root.bgCardAlt : root.bgInput
                                border.color: done ? root.accentEmerald : root.borderSubtle

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        var copy = Object.assign({}, root.checkedIngredients)
                                        copy[index] = !done
                                        root.checkedIngredients = copy
                                    }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 10

                                    Rectangle {
                                        width: 16; height: 16; radius: 4
                                        color: done ? root.accentEmerald : "transparent"
                                        border.color: done ? root.accentEmerald : root.borderStrong
                                        Text {
                                            anchors.centerIn: parent
                                            visible: done
                                            text: "✓"
                                            color: root.bgCanvas
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                    }

                                    Text {
                                        text: modelData.displayText
                                        color: done ? root.textMuted : root.textPrimary
                                        font.strikeout: done
                                        font.pixelSize: root.focusMode ? 15 : 13
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }

                        Text { text: "HAZIRLANIŞ ADIMLARI"; color: root.accentHover; font.bold: true; font.pixelSize: 11; font.letterSpacing: 0.8 }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 8
                            clip: true
                            model: root.recipeStepLines()
                            delegate: Rectangle {
                                required property string modelData
                                required property int index
                                width: ListView.view.width
                                implicitHeight: stepRow.implicitHeight + 18
                                radius: 10
                                color: root.bgInput
                                border.color: root.borderSubtle

                                RowLayout {
                                    id: stepRow
                                    anchors.fill: parent
                                    anchors.margins: 9
                                    spacing: 12

                                    Rectangle {
                                        Layout.alignment: Qt.AlignTop
                                        width: 26; height: 26; radius: 8
                                        color: root.bgCardAlt
                                        border.color: root.accent
                                        Text {
                                            anchors.centerIn: parent
                                            text: (index + 1 < 10 ? "0" : "") + (index + 1)
                                            color: root.accentHover
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData
                                        color: root.textPrimary
                                        font.pixelSize: root.focusMode ? 15 : 13
                                        lineHeight: 1.35
                                        wrapMode: Text.Wrap
                                    }
                                }
                            }
                        }
                    }

                    // Tab 1: Shopping List
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.rightTab === 1
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "ALIŞVERİŞ LİSTESİ"; color: root.accentHover; font.bold: true; font.pixelSize: 11; font.letterSpacing: 0.8 }
                            Item { Layout.fillWidth: true }
                            Button {
                                text: "Listeyi Temizle"
                                leftPadding: 10; rightPadding: 10; topPadding: 5; bottomPadding: 5
                                onClicked: RecipeBook.clearShoppingList()
                                background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.accentDanger }
                                contentItem: Text { text: parent.text; color: root.accentDanger; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 6
                            clip: true
                            model: RecipeBook.shoppingList
                            delegate: Rectangle {
                                width: ListView.view.width
                                height: 42
                                radius: 10
                                color: root.bgInput
                                border.color: modelData.checked ? root.accentEmerald : root.borderSubtle
                                CheckBox {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 8
                                    checked: modelData.checked
                                    text: modelData.text
                                    onToggled: RecipeBook.toggleShoppingItem(index)
                                    contentItem: Text {
                                        text: parent.text
                                        color: modelData.checked ? root.textMuted : root.textPrimary
                                        font.strikeout: modelData.checked
                                        font.pixelSize: 13
                                        leftPadding: parent.indicator.width + 8
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Futuristic Status Pill Footer
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 30
            radius: 10
            color: root.bgCard
            border.color: root.borderSubtle

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Rectangle {
                    width: 7; height: 7; radius: 4
                    color: RecipeBook.busy ? root.accentAmber : root.accent
                }
                Text {
                    text: RecipeBook.statusMessage
                    color: root.accentHover
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }
    }

    // Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 9999
        color: root.bgCanvas
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                id: splashLogo
                source: "qrc:/icons/zethropol-recipe-book.png"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 260
                Layout.preferredHeight: 260
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                scale: 0.90
                opacity: 0.0
            }

            Text {
                id: splashTitle
                text: "Zethropol Yemek Tarifleri"
                color: root.textPrimary
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Tarifler · Porsiyon Ölçekleme · Alışveriş Listesi"
                color: root.textSecondary
                font.pixelSize: 13
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: {
                splashSequence.stop()
                splashOverlay.opacity = 0.0
            }
        }

        SequentialAnimation {
            id: splashSequence
            running: true
            ParallelAnimation {
                NumberAnimation { target: splashLogo; property: "opacity"; from: 0.0; to: 1.0; duration: 320; easing.type: Easing.OutCubic }
                NumberAnimation { target: splashLogo; property: "scale"; from: 0.90; to: 1.0; duration: 360; easing.type: Easing.OutCubic }
                NumberAnimation { target: splashTitle; property: "opacity"; from: 0.0; to: 1.0; duration: 360; easing.type: Easing.OutCubic }
                NumberAnimation { target: splashSubtitle; property: "opacity"; from: 0.0; to: 1.0; duration: 400; easing.type: Easing.OutCubic }
            }
            PauseAnimation { duration: 1000 }
            NumberAnimation { target: splashOverlay; property: "opacity"; from: 1.0; to: 0.0; duration: 380; easing.type: Easing.InOutQuad }
        }
    }
}

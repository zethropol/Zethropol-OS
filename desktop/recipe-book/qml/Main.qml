import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1020
    height: 680
    minimumWidth: 800
    minimumHeight: 540
    visible: true
    title: "Zethropol RecipeBook — Tarif, Porsiyon & Alışveriş Listesi"
    color: "#0B1020"

    property int rightTab: 0
    property var scannedDuplicates: []

    Connections {
        target: RecipeBook
        function onPendingDuplicateChanged() {
            if (RecipeBook.hasPendingDuplicate) {
                duplicateConflictDialog.open()
            }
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
                    color: "#172036"
                    border.color: modelData.score >= 85 ? "#F59E0B" : "#38BDF8"

                    ColumnLayout {
                        id: dupCol
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: modelData.existingTitle + " (" + modelData.existingCategory + ")"
                                color: "#F8FAFC"
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "%" + modelData.score + " Benzer"
                                color: modelData.score >= 85 ? "#FBBF24" : "#38BDF8"
                                font.bold: true
                            }
                        }
                        Text {
                            text: "Neden: " + modelData.reason
                            color: "#CBD5E1"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Text {
                            visible: modelData.sharedIngredients.length > 0
                            text: "Ortak ana malzemeler: " + modelData.sharedIngredients
                            color: "#94A3B8"
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                        Text {
                            visible: modelData.diffSummary.length > 0
                            text: "Farklar: " + modelData.diffSummary
                            color: "#A78BFA"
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
                    color: "#172036"
                    border.color: "#334155"

                    ColumnLayout {
                        id: scCol
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 3
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: modelData.firstTitle + "  ↔  " + modelData.secondTitle
                                color: "#F8FAFC"
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "%" + modelData.score
                                color: "#FBBF24"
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
                            color: "#94A3B8"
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
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 24
            radius: 12
            color: "#131B2E"
            border.color: "#1E293B"

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 12
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: "Zethropol RecipeBook"
                            color: "#F8FAFC"
                            font.pixelSize: 20
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Text {
                            text: "Tarif Defteri · Otomatik Porsiyon Ölçekleme · Alışveriş Listesi"
                            color: "#94A3B8"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    Button {
                        text: RecipeBook.busy ? "Aranıyor..." : "İnternetten Ara & Ekle"
                        enabled: !RecipeBook.busy
                        leftPadding: 12; rightPadding: 12; topPadding: 7; bottomPadding: 7
                        onClicked: webImportDialog.open()
                        background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                        contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "+ Yeni Tarif"
                        leftPadding: 12; rightPadding: 12; topPadding: 7; bottomPadding: 7
                        onClicked: addDialog.open()
                        background: Rectangle { radius: 8; color: "#0284C7"; border.color: "#38BDF8" }
                        contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    Button {
                        text: "Kategorize Et"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: RecipeBook.recategorizeAllRecipes()
                        background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#F59E0B" }
                        contentItem: Text { text: parent.text; color: "#FCD34D"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "Benzerleri Tara"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: {
                            root.scannedDuplicates = RecipeBook.scanExistingDuplicates(65)
                            duplicateScanDialog.open()
                        }
                        background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                        contentItem: Text { text: parent.text; color: "#E2E8F0"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "PDF / Kitap Al"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: importBookDialog.open()
                        background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                        contentItem: Text { text: parent.text; color: "#A78BFA"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }

                    Button {
                        text: "Toplu Yedekle"
                        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
                        onClicked: exportAllDialog.open()
                        background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                        contentItem: Text { text: parent.text; color: "#38BDF8"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }
        }

        // Main Split
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left: Recipe List
            Rectangle {
                Layout.preferredWidth: 300
                Layout.fillHeight: true
                radius: 12
                color: "#131B2E"
                border.color: "#1E293B"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    TextField {
                        Layout.fillWidth: true
                        placeholderText: "Tarif ara..."
                        text: RecipeBook.searchQuery
                        onTextChanged: RecipeBook.searchQuery = text
                        color: "#F8FAFC"
                        placeholderTextColor: "#64748B"
                        background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#334155" }
                    }

                    ComboBox {
                        Layout.fillWidth: true
                        model: RecipeBook.filterCategories
                        onActivated: RecipeBook.categoryFilter = currentText
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 6
                        clip: true
                        model: RecipeBook.recipes
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 54
                            radius: 8
                            color: index === RecipeBook.selectedIndex ? "#1E3A8A" : "#0F172A"
                            border.color: index === RecipeBook.selectedIndex ? "#38BDF8" : "#1E293B"

                            MouseArea {
                                anchors.fill: parent
                                onClicked: RecipeBook.selectedIndex = index
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 2
                                Text { text: modelData.title; color: "#F8FAFC"; font.bold: true; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text {
                                    text: modelData.category + " · " + modelData.servings + " kişilik" + (modelData.videoUrl ? " · ▶ Video" : "")
                                    color: modelData.videoUrl ? "#38BDF8" : "#94A3B8"
                                    font.pixelSize: 11
                                }
                            }
                        }
                    }
                }
            }

            // Right: Recipe Details & Shopping List
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: "#131B2E"
                border.color: "#1E293B"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Button {
                            text: "Tarif Detayı"
                            onClicked: root.rightTab = 0
                            background: Rectangle { radius: 8; color: root.rightTab === 0 ? "#1D4ED8" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            text: "Alışveriş Listesi (" + RecipeBook.shoppingList.length + ")"
                            onClicked: root.rightTab = 1
                            background: Rectangle { radius: 8; color: root.rightTab === 1 ? "#1D4ED8" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            visible: root.rightTab === 0 && RecipeBook.selectedRecipe.title !== undefined
                            text: "Düzenle"
                            onClicked: {
                                var rec = RecipeBook.selectedRecipe
                                editTitleField.text = rec.title || ""
                                var idx = editCatField.find(rec.category || "Ana Yemek")
                                editCatField.currentIndex = idx >= 0 ? idx : 4
                                editServingsSpin.value = rec.servings || 4
                                editVideoUrlField.text = rec.videoUrl || ""
                                editIngArea.text = RecipeBook.formatSelectedIngredientsForEdit()
                                editStepsArea.text = rec.steps || ""
                                editDialog.open()
                            }
                            background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#38BDF8" }
                            contentItem: Text { text: parent.text; color: "#38BDF8"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            visible: root.rightTab === 0 && RecipeBook.selectedRecipe.title !== undefined
                            text: "Sil"
                            onClicked: deleteConfirmDialog.open()
                            background: Rectangle { radius: 8; color: "#450A0A"; border.color: "#EF4444" }
                            contentItem: Text { text: parent.text; color: "#FCA5A5"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            visible: root.rightTab === 0 && RecipeBook.selectedRecipe.title !== undefined
                            text: "Alışveriş Listesine Ekle"
                            onClicked: RecipeBook.addSelectedToShoppingList()
                            background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                            contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    // Tab 0: Recipe Detail
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.rightTab === 0
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: RecipeBook.selectedRecipe.title || "Tarif Seçin"
                                color: "#F8FAFC"
                                font.pixelSize: 18
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            Text { text: "Porsiyon:"; color: "#94A3B8"; font.pixelSize: 12 }
                            Button {
                                text: "-"
                                implicitWidth: 30
                                onClicked: RecipeBook.targetServings = RecipeBook.targetServings - 1
                            }
                            Text {
                                text: RecipeBook.targetServings + " kişi"
                                color: "#38BDF8"
                                font.bold: true
                                font.pixelSize: 13
                            }
                            Button {
                                text: "+"
                                implicitWidth: 30
                                onClicked: RecipeBook.targetServings = RecipeBook.targetServings + 1
                            }
                        }

                        // Video Banner (shown when recipe has an associated video)
                        Rectangle {
                            visible: Boolean(RecipeBook.selectedRecipe.videoUrl)
                            Layout.fillWidth: true
                            implicitHeight: 48
                            radius: 8
                            color: "#0F1E3A"
                            border.color: "#2563EB"

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10

                                Text {
                                    text: "▶ Videolu Tarif"
                                    color: "#38BDF8"
                                    font.bold: true
                                    font.pixelSize: 12
                                }
                                Text {
                                    text: RecipeBook.selectedRecipe.videoUrl || ""
                                    color: "#94A3B8"
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                                Button {
                                    text: "Videoyu İzle"
                                    onClicked: Qt.openUrlExternally(RecipeBook.selectedRecipe.videoUrl)
                                    background: Rectangle { radius: 6; color: "#DC2626"; border.color: "#F87171" }
                                    contentItem: Text { text: parent.text; color: "#FFFFFF"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                }
                            }
                        }

                        Text { text: "Malzemeler (Ölçeklenmiş)"; color: "#94A3B8"; font.bold: true; font.pixelSize: 12 }

                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 180
                            spacing: 4
                            clip: true
                            model: RecipeBook.scaledIngredients
                            delegate: Rectangle {
                                width: ListView.view.width
                                height: 34
                                radius: 6
                                color: "#0F172A"
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 10
                                    text: "• " + modelData.displayText
                                    color: "#E2E8F0"
                                    font.pixelSize: 13
                                }
                            }
                        }

                        Text { text: "Hazırlanışı"; color: "#94A3B8"; font.bold: true; font.pixelSize: 12 }

                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            TextArea {
                                readOnly: true
                                wrapMode: TextArea.Wrap
                                text: RecipeBook.selectedRecipe.steps || ""
                                color: "#CBD5E1"
                                font.pixelSize: 13
                                background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#1E293B" }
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
                            Item { Layout.fillWidth: true }
                            Button {
                                text: "Listeyi Temizle"
                                onClicked: RecipeBook.clearShoppingList()
                                background: Rectangle { radius: 6; color: "#1E293B"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#FCA5A5"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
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
                                height: 40
                                radius: 8
                                color: "#0F172A"
                                border.color: modelData.checked ? "#10B981" : "#1E293B"
                                CheckBox {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.leftMargin: 8
                                    checked: modelData.checked
                                    text: modelData.text
                                    onToggled: RecipeBook.toggleShoppingItem(index)
                                    contentItem: Text {
                                        text: parent.text
                                        color: modelData.checked ? "#64748B" : "#F8FAFC"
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

        // Footer
        Text { text: RecipeBook.statusMessage; color: "#38BDF8"; font.pixelSize: 12 }
    }

    // Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 9999
        color: "#0B1020"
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
                color: "#F8FAFC"
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Tarifler · Porsiyon Ölçekleme · Alışveriş Listesi"
                color: "#94A3B8"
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

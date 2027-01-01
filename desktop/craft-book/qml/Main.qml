import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "craftBookMainWindow"
    width: 1180
    height: 790
    minimumWidth: 940
    minimumHeight: 650
    visible: true
    title: "Zethropol CraftBook v0.2.0 — El İşi ve Üretim Rehberi"

    // 0 = Neon Navy (default), 1 = Amber Night, 2 = Slate Mist
    property int themeMode: 0
    readonly property bool amberMode: themeMode === 1
    readonly property bool slateMode: themeMode === 2
    Settings {
        category: "Appearance"
        property alias themeMode: root.themeMode
    }

    readonly property color bgBase: slateMode ? "#2C3440" : (amberMode ? "#070606" : "#070C18")
    readonly property color bgGradMid: slateMode ? "#313A47" : (amberMode ? "#120D0B" : "#0B1326")
    readonly property color bgCard: slateMode ? "#36404E" : (amberMode ? "#140F0D" : "#0E172A")
    readonly property color bgInput: slateMode ? "#252C36" : (amberMode ? "#1E1613" : "#101D38")
    readonly property color borderSubtle: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color accentPrimary: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color accentSecondary: slateMode ? "#6FB8C7" : (amberMode ? "#FBBF24" : "#72F1FF")
    readonly property color neonShadow: slateMode ? "#47141A22" : (amberMode ? "#50D97706" : "#4538BDF8")
    readonly property color textPrimary: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#F0F4FF")
    readonly property color textMuted: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#8DA2C8")
    readonly property color successColor: slateMode ? "#63B08D" : "#10B981"
    readonly property color warningColor: slateMode ? "#D6AE68" : "#F59E0B"
    readonly property color dangerColor: slateMode ? "#CF7474" : "#EF4444"

    color: bgBase
    property int currentTab: 0
    property string pendingDeleteKind: ""
    property string pendingDeleteId: ""
    property string pendingDeleteLabel: ""

    function requestDelete(kind, id, label) {
        pendingDeleteKind = kind
        pendingDeleteId = id
        pendingDeleteLabel = label
        confirmDeleteDialog.open()
    }

    function fileUrlToLocalPath(url) {
        var s = url.toString()
        if (s.startsWith("file://")) return decodeURIComponent(s.slice(7))
        return s
    }

    // Deep gradient background (v0.2.0 standard)
    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.bgBase }
            GradientStop { position: 0.5; color: root.bgGradMid }
            GradientStop { position: 1.0; color: root.bgBase }
        }
    }

    Dialog {
        id: confirmDeleteDialog
        title: "Silme Onayı"
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: {
            if (root.pendingDeleteKind === "project") CraftBook.deleteProject(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "inventory") CraftBook.deleteInventoryItem(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "shopping") CraftBook.deleteShoppingItem(root.pendingDeleteId)
        }
        Label {
            text: "\"" + root.pendingDeleteLabel + "\" kaydını silmek istediğinize emin misiniz?"
            wrapMode: Text.WordWrap
        }
    }

    FileDialog {
        id: photoFileDialog
        title: "Proje Fotoğrafı Seç"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: detPhotoPath.text = root.fileUrlToLocalPath(selectedFile)
    }

    FileDialog {
        id: htmlExportDialog
        title: "HTML Proje Kartı Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["HTML (*.html)"]
        onAccepted: CraftBook.exportProjectCardHtml(root.fileUrlToLocalPath(selectedFile))
    }

    FileDialog {
        id: backupSaveDialog
        title: "Yedek Dosyası Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CraftBook Yedeği (*.zcb-backup *.json)"]
        onAccepted: {
            var p = root.fileUrlToLocalPath(selectedFile)
            backupField.text = p
            CraftBook.exportBackupJson(p)
        }
    }

    FileDialog {
        id: backupLoadDialog
        title: "Yedek Dosyası Seç"
        fileMode: FileDialog.OpenFile
        nameFilters: ["CraftBook Yedeği (*.zcb-backup *.json)"]
        onAccepted: {
            var p = root.fileUrlToLocalPath(selectedFile)
            backupField.text = p
            CraftBook.importBackupJson(p)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header
        Rectangle {
            id: headerCard
            Layout.fillWidth: true
            Layout.preferredHeight: 68
            radius: 14
            color: root.bgCard
            border.color: root.borderSubtle
            border.width: 1
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.70
                shadowVerticalOffset: 4
                shadowColor: root.neonShadow
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-craft-book.png"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }

                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    Text {
                        text: "Zethropol CraftBook · " + (CraftBook.activeProject.title || "Atölye")
                        color: root.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: (CraftBook.activeProject.category || "El Sanatları")
                              + "  •  İlerleme: %" + (CraftBook.activeProject.progressPct || 0)
                              + "  •  Çalışma Süresi: " + (CraftBook.activeProject.workedLabel || "0 dk")
                        color: root.accentPrimary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                // Live Work Timer in Header
                Text {
                    text: CraftBook.workTimerRunning ? ("⏱ " + CraftBook.workTimerElapsedText) : "Atölye Sayacı"
                    color: CraftBook.workTimerRunning ? root.accentPrimary : root.textMuted
                    font.pixelSize: 13
                    font.bold: CraftBook.workTimerRunning
                }
                Button {
                    text: CraftBook.workTimerRunning ? "Durdur & Kaydet" : "▶ Çalışmaya Başla"
                    highlighted: CraftBook.workTimerRunning
                    onClicked: {
                        if (CraftBook.workTimerRunning) CraftBook.stopAndSaveWorkTimer()
                        else CraftBook.startWorkTimer()
                    }
                }
                Button {
                    visible: CraftBook.workTimerRunning
                    text: "İptal"
                    onClicked: CraftBook.cancelWorkTimer()
                }
                ComboBox {
                    id: themeSelectorCombo
                    Layout.preferredWidth: 128
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: root.themeMode
                    onActivated: root.themeMode = currentIndex
                }
            }
        }

        // Navigation Tabs
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [
                    "Atölye & Projeler",
                    "Proje Detay & Araçlar",
                    "Öğrenme Rehberi",
                    "Envanter & Alışveriş",
                    "Teknikler & Hesap",
                    "Tamamlananlar & Yedek"
                ]
                delegate: Button {
                    required property int index
                    required property string modelData
                    text: modelData
                    Layout.fillWidth: true
                    highlighted: root.currentTab === index
                    onClicked: root.currentTab = index
                }
            }
        }

        // Main Tab Stack
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentTab

            // ================= TAB 0: STUDIO & PROJECTS =================
            ColumnLayout {
                id: studioTabColumn
                objectName: "studioTabColumn"
                spacing: 12

                // KPI Cards
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Repeater {
                        model: [
                            { title: "Toplam Proje", val: String(CraftBook.studioSummary.totalProjects || 0), sub: "Devam eden: " + (CraftBook.studioSummary.activeCount || 0) },
                            { title: "Tamamlanan", val: String(CraftBook.studioSummary.completedCount || 0), sub: "Vitrin kaydı hazır" },
                            { title: "Toplam Atölye Süresi", val: CraftBook.studioSummary.totalWorkedLabel || "0 dk", sub: "Tüm projeler" },
                            { title: "Envanter & Alışveriş", val: (CraftBook.studioSummary.inventoryCount || 0) + " stok", sub: "Alınacak: " + (CraftBook.studioSummary.pendingShopping || 0) }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 82
                            radius: 12
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.65
                                shadowVerticalOffset: 3
                                shadowColor: root.neonShadow
                            }
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 3
                                Text { text: modelData.title; color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: modelData.val; color: root.accentPrimary; font.pixelSize: 16; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: modelData.sub; color: root.textPrimary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }
                    }
                }

                // Quick Create Project Bar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 90
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6
                        Text { text: "Yeni El İşi Projesi Oluştur"; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            TextField { id: newProjTitle; placeholderText: "Proje adı (ör. El Yapımı Seramik Kupa, Bebek Battaniyesi)"; Layout.fillWidth: true }
                            ComboBox {
                                id: newProjCat
                                model: ["Örgü / Tığ İşi", "Dikiş / Terzilik", "Nakış", "Seramik", "Ahşap İşleri", "Deri / Takı", "Diğer"]
                                Layout.preferredWidth: 160
                            }
                            TextField { id: newProjRecipient; placeholderText: "Kime (ör. Kendim, Hediye)"; Layout.preferredWidth: 160 }
                            Button {
                                text: "+ Proje Ekle"
                                highlighted: true
                                onClicked: {
                                    if (CraftBook.createProject(newProjTitle.text, newProjCat.currentText, "", newProjRecipient.text, "", "").length > 0) {
                                        newProjTitle.text = ""
                                        newProjRecipient.text = ""
                                        root.currentTab = 1
                                    }
                                }
                            }
                        }
                    }
                }

                // Filter & Project List
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    TextField {
                        placeholderText: "Projelerde ara..."
                        Layout.fillWidth: true
                        text: CraftBook.searchQuery
                        onTextChanged: CraftBook.searchQuery = text
                    }
                    ComboBox {
                        model: CraftBook.craftCategories
                        Layout.preferredWidth: 160
                        onActivated: CraftBook.filterCategory = currentText
                    }
                    ComboBox {
                        model: CraftBook.projectStatuses
                        Layout.preferredWidth: 160
                        onActivated: CraftBook.filterStatus = currentText
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: CraftBook.projects
                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width
                        height: 76
                        radius: 10
                        color: modelData.id === CraftBook.activeProjectId ? root.bgInput : root.bgCard
                        border.color: modelData.id === CraftBook.activeProjectId ? root.accentPrimary : root.borderSubtle
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 12

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Text { text: modelData.title; color: root.textPrimary; font.pixelSize: 14; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text {
                                    text: modelData.category + "  •  " + modelData.status + "  •  Süre: " + modelData.workedLabel + "  •  Malzeme: " + Number(modelData.materialTotal).toFixed(0) + " ₺"
                                    color: root.textMuted
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                ProgressBar {
                                    from: 0; to: 100; value: modelData.progressPct
                                    Layout.fillWidth: true
                                }
                            }

                            Text { text: "%" + modelData.progressPct; color: root.accentPrimary; font.pixelSize: 14; font.bold: true; Layout.preferredWidth: 44 }
                            Button {
                                text: "Aç"
                                highlighted: modelData.id === CraftBook.activeProjectId
                                onClicked: {
                                    CraftBook.selectProject(modelData.id)
                                    root.currentTab = 1
                                }
                            }
                            Button {
                                text: "Sil"
                                onClicked: root.requestDelete("project", modelData.id, modelData.title)
                            }
                        }
                    }
                }
            }

            // ================= TAB 1: PROJECT DETAIL & CRAFT TOOLS =================
            ScrollView {
                id: detailScroll
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    width: Math.max(0, detailScroll.availableWidth - 8)
                    spacing: 12

                    // Project Metadata Editor
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: detPhotoPath.text.length > 0 ? 184 : 164
                        radius: 12
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 12

                            Image {
                                visible: detPhotoPath.text.length > 0
                                source: detPhotoPath.text.length > 0 ? ("file://" + detPhotoPath.text) : ""
                                Layout.preferredWidth: 120
                                Layout.preferredHeight: 140
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                cache: false
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                spacing: 8
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    TextField { id: detTitle; text: CraftBook.activeProject.title || ""; Layout.fillWidth: true }
                                    ComboBox {
                                        id: detStatus
                                        model: ["Fikir", "Malzeme Bekliyor", "Devam Ediyor", "Beklemede", "Tamamlandı"]
                                        currentIndex: Math.max(0, model.indexOf(CraftBook.activeProject.status || "Devam Ediyor"))
                                        Layout.preferredWidth: 160
                                    }
                                    Button {
                                        text: "Kaydet"
                                        highlighted: true
                                        onClicked: CraftBook.updateActiveProjectMeta(
                                            detTitle.text,
                                            CraftBook.activeProject.category || "Diğer",
                                            detStatus.currentText,
                                            CraftBook.activeProject.recipient || "",
                                            CraftBook.activeProject.dueDate || "",
                                            detTechNotes.text,
                                            detPhotoPath.text,
                                            detNextNotes.text)
                                    }
                                    Button {
                                        text: "HTML Kart Dışa Aktar"
                                        onClicked: htmlExportDialog.open()
                                    }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    TextField { id: detTechNotes; text: CraftBook.activeProject.techNotes || ""; placeholderText: "Teknik notlar (şiş/tığ no, iğne no, seramik sır/pişirim °C, ahşap zımpara)"; Layout.fillWidth: true }
                                    TextField { id: detPhotoPath; text: CraftBook.activeProject.photoPath || ""; placeholderText: "Fotoğraf yolu (isteğe bağlı)"; Layout.preferredWidth: 200 }
                                    Button { text: "Gözat"; onClicked: photoFileDialog.open() }
                                }
                                TextField { id: detNextNotes; text: CraftBook.activeProject.nextTimeNotes || ""; placeholderText: "Bir dahaki sefere notlar (ne iyi gitti, neyi değiştirirdim?)"; Layout.fillWidth: true }
                            }
                        }
                    }

                    // Row 1: Steps + Row/Stitch Counters
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        // Steps Checklist
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 260
                            radius: 12
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.65
                                shadowVerticalOffset: 3
                                shadowColor: root.neonShadow
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                Text { text: "Yapım Aşamaları (%" + (CraftBook.activeProject.progressPct || 0) + ")"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    TextField { id: newStepField; placeholderText: "Yeni aşama ekle..."; Layout.fillWidth: true }
                                    Button {
                                        text: "Ekle"
                                        onClicked: { if (CraftBook.addStep(newStepField.text)) newStepField.text = "" }
                                    }
                                }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 4
                                    model: CraftBook.activeProject.steps || []
                                    delegate: Rectangle {
                                        required property var modelData
                                        width: ListView.view.width
                                        height: 36
                                        radius: 6
                                        color: root.bgInput
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 6
                                            CheckBox { checked: modelData.done; onClicked: CraftBook.toggleStep(modelData.id) }
                                            Text { text: modelData.title; color: modelData.done ? root.textMuted : root.textPrimary; font.strikeout: modelData.done; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Button { text: "×"; Layout.preferredWidth: 30; onClicked: CraftBook.deleteStep(modelData.id) }
                                        }
                                    }
                                }
                            }
                        }

                        // Knitting/Crochet Row & Stitch Counters
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 260
                            radius: 12
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.65
                                shadowVerticalOffset: 3
                                shadowColor: root.neonShadow
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                Text { text: "Sıra & İlmek Sayaçları"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    TextField { id: newCntLabel; placeholderText: "Sayaç adı (ör. Ana Sıra, Artırma)"; Layout.fillWidth: true }
                                    SpinBox { id: newCntTarget; from: 0; to: 1000; value: 50 }
                                    Button {
                                        text: "Ekle"
                                        onClicked: { if (CraftBook.addCounter(newCntLabel.text, newCntTarget.value)) newCntLabel.text = "" }
                                    }
                                }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 6
                                    model: CraftBook.activeProject.counters || []
                                    delegate: Rectangle {
                                        required property var modelData
                                        width: ListView.view.width
                                        height: 44
                                        radius: 6
                                        color: root.bgInput
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 6
                                            spacing: 6
                                            Text { text: modelData.label; color: root.textPrimary; font.pixelSize: 12; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Text {
                                                text: modelData.target > 0 ? (modelData.value + " / " + modelData.target) : String(modelData.value)
                                                color: root.accentPrimary
                                                font.pixelSize: 14
                                                font.bold: true
                                            }
                                            Button { text: "-1"; Layout.preferredWidth: 38; onClicked: CraftBook.adjustCounter(modelData.id, -1) }
                                            Button { text: "+1"; Layout.preferredWidth: 42; highlighted: true; onClicked: CraftBook.adjustCounter(modelData.id, 1) }
                                            Button { text: "0"; Layout.preferredWidth: 32; onClicked: CraftBook.resetCounter(modelData.id) }
                                            Button { text: "×"; Layout.preferredWidth: 30; onClicked: CraftBook.deleteCounter(modelData.id) }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Row 2: Cut/Measurement List + Project Materials (BOM)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        // Cut & Measurement List
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 240
                            radius: 12
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.65
                                shadowVerticalOffset: 3
                                shadowColor: root.neonShadow
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                Text { text: "Ölçü & Kesim Listesi (Dikiş / Ahşap / Deri)"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    TextField { id: measPart; placeholderText: "Parça adı"; Layout.fillWidth: true }
                                    TextField { id: measDim; placeholderText: "Ölçü (ör. 30×40 cm)"; Layout.preferredWidth: 130 }
                                    SpinBox { id: measQty; from: 1; to: 100; value: 1 }
                                    Button {
                                        text: "Ekle"
                                        onClicked: {
                                            if (CraftBook.addMeasurement(measPart.text, measDim.text, measQty.value, "")) {
                                                measPart.text = ""; measDim.text = ""
                                            }
                                        }
                                    }
                                }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 4
                                    model: CraftBook.activeProject.measurements || []
                                    delegate: Rectangle {
                                        required property var modelData
                                        width: ListView.view.width
                                        height: 36
                                        radius: 6
                                        color: root.bgInput
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 6
                                            CheckBox { checked: modelData.done; onClicked: CraftBook.toggleMeasurementDone(modelData.id) }
                                            Text { text: modelData.partName + " (" + modelData.dimensions + ") ×" + modelData.qty; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Button { text: "×"; Layout.preferredWidth: 30; onClicked: CraftBook.deleteMeasurement(modelData.id) }
                                        }
                                    }
                                }
                            }
                        }

                        // Project Materials (BOM)
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 240
                            radius: 12
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.65
                                shadowVerticalOffset: 3
                                shadowColor: root.neonShadow
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: "Proje Malzemeleri (" + Number(CraftBook.activeProject.materialTotal || 0).toFixed(0) + " ₺)"; color: root.textPrimary; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                    Button { text: "Eksikleri Alışverişe Aktar"; onClicked: CraftBook.sendMissingMaterialsToShoppingList() }
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    TextField { id: matName; placeholderText: "Malzeme adı"; Layout.fillWidth: true }
                                    TextField { id: matQty; placeholderText: "Miktar"; Layout.preferredWidth: 90 }
                                    TextField { id: matCost; placeholderText: "₺"; Layout.preferredWidth: 70 }
                                    Button {
                                        text: "Ekle"
                                        onClicked: {
                                            if (CraftBook.addProjectMaterial(matName.text, matQty.text, parseFloat(matCost.text.replace(",", ".")) || 0, false)) {
                                                matName.text = ""; matQty.text = ""; matCost.text = ""
                                            }
                                        }
                                    }
                                }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 4
                                    model: CraftBook.activeProject.materials || []
                                    delegate: Rectangle {
                                        required property var modelData
                                        width: ListView.view.width
                                        height: 36
                                        radius: 6
                                        color: root.bgInput
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 6
                                            CheckBox { checked: modelData.inStock; onClicked: CraftBook.toggleProjectMaterialStock(modelData.id) }
                                            Text { text: modelData.name + " · " + modelData.qtySpec; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Text { text: Number(modelData.unitCost).toFixed(0) + " ₺"; color: root.accentPrimary; font.pixelSize: 12 }
                                            Button { text: "×"; Layout.preferredWidth: 30; onClicked: CraftBook.deleteProjectMaterial(modelData.id) }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 2: 2-LEVEL CRAFT LEARNING GUIDE =================
            ColumnLayout {
                spacing: 10

                // Level 1 Top Bar: Main Craft Categories + Search
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: CraftBook.learnMainCategories
                        delegate: Button {
                            required property string modelData
                            text: modelData
                            highlighted: CraftBook.selectedLearnMainCategory === modelData
                            onClicked: CraftBook.selectedLearnMainCategory = modelData
                        }
                    }
                    TextField {
                        placeholderText: "El sanatı ara (ör. amigurumi, seramik, ebru, deri)..."
                        Layout.fillWidth: true
                        text: CraftBook.learnSearchQuery
                        onTextChanged: CraftBook.learnSearchQuery = text
                    }
                }

                // Split View: Level 1 Subcraft List (Left) + Level 2 Detailed Learning Page (Right)
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 12

                    // Level 1: Subcrafts under selected main category
                    Rectangle {
                        Layout.preferredWidth: 340
                        Layout.fillHeight: true
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8
                            Text {
                                text: "1. Kademe: Alt El Sanatı Çeşitleri (" + CraftBook.learnSubcrafts.length + ")"
                                color: root.textPrimary
                                font.pixelSize: 14
                                font.bold: true
                            }
                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: CraftBook.learnSubcrafts
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: subCol.implicitHeight + 16
                                    radius: 8
                                    color: modelData.id === CraftBook.selectedSubcraftId ? root.bgInput : "transparent"
                                    border.color: modelData.id === CraftBook.selectedSubcraftId ? root.accentPrimary : root.borderSubtle
                                    border.width: 1

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: CraftBook.selectedSubcraftId = modelData.id
                                    }

                                    ColumnLayout {
                                        id: subCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 3
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text { text: modelData.name; color: root.accentPrimary; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                            Text { text: modelData.difficulty; color: root.warningColor; font.pixelSize: 10; font.bold: true }
                                        }
                                        Text { text: modelData.shortSummary; color: root.textMuted; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    }
                                }
                            }
                        }
                    }

                    // Level 2: Selected Subcraft Detailed Learning Card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1

                        ScrollView {
                            id: learnDetailScroll
                            anchors.fill: parent
                            anchors.margins: 14
                            clip: true
                            contentWidth: availableWidth
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                            ColumnLayout {
                                width: Math.max(0, learnDetailScroll.availableWidth - 8)
                                spacing: 12

                                RowLayout {
                                    Layout.fillWidth: true
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            text: CraftBook.selectedSubcraftDetail.name || "Bir el sanatı seçin"
                                            color: root.accentPrimary
                                            font.pixelSize: 20
                                            font.bold: true
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: (CraftBook.selectedSubcraftDetail.mainCategory || "") + "  •  Seviye: " + (CraftBook.selectedSubcraftDetail.difficulty || "")
                                            color: root.textMuted
                                            font.pixelSize: 12
                                        }
                                    }
                                    Button {
                                        text: "✦ Bu Sanatla Yeni Proje Başlat"
                                        highlighted: true
                                        onClicked: {
                                            if (CraftBook.startProjectFromGuide(CraftBook.selectedSubcraftId).length > 0) {
                                                root.currentTab = 1
                                            }
                                        }
                                    }
                                }

                                Repeater {
                                    model: [
                                        { hdr: "Genel Bakış & Kullanım Alanları", body: CraftBook.selectedSubcraftDetail.overview || "", col: root.textPrimary },
                                        { hdr: "Başlangıç İçin Gerekli Malzeme & Araçlar", body: CraftBook.selectedSubcraftDetail.starterTools || "", col: root.accentSecondary },
                                        { hdr: "Temel Teknikler & Adım Adım Başlangıç", body: CraftBook.selectedSubcraftDetail.coreTechniques || "", col: "#A7F3D0" },
                                        { hdr: "Sık Yapılan Hatalar & Usta İpuçları", body: CraftBook.selectedSubcraftDetail.commonMistakes || "", col: "#FDE68A" },
                                        { hdr: "Önerilen İlk Başlangıç Projesi", body: CraftBook.selectedSubcraftDetail.firstProject || "", col: root.accentPrimary }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: secCol.implicitHeight + 18
                                        radius: 8
                                        color: root.bgInput
                                        border.color: root.borderSubtle
                                        border.width: 1
                                        ColumnLayout {
                                            id: secCol
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            anchors.margins: 9
                                            spacing: 4
                                            Text { text: modelData.hdr; color: root.textMuted; font.pixelSize: 11; font.bold: true }
                                            Text { text: modelData.body; color: modelData.col; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 3: INVENTORY & SHOPPING =================
            RowLayout {
                spacing: 12

                // Studio Inventory (Stash)
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Atölye Envanteri (Malzeme Stoğu)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            TextField { id: invName; placeholderText: "Malzeme (ör. Koton İp)"; Layout.fillWidth: true }
                            TextField { id: invLot; placeholderText: "Renk / Lot No"; Layout.preferredWidth: 110 }
                            TextField { id: invQty; placeholderText: "Miktar"; Layout.preferredWidth: 85 }
                            Button {
                                text: "Ekle"
                                highlighted: true
                                onClicked: {
                                    if (CraftBook.addInventoryItem(invName.text, "Atölye", invLot.text, invQty.text, "")) {
                                        invName.text = ""; invLot.text = ""; invQty.text = ""
                                    }
                                }
                            }
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: CraftBook.inventory
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 42
                                radius: 6
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    Text { text: modelData.name + (modelData.colorLot ? (" · " + modelData.colorLot) : ""); color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.quantity; color: root.accentPrimary; font.pixelSize: 12 }
                                    Button { text: "×"; Layout.preferredWidth: 30; onClicked: root.requestDelete("inventory", modelData.id, modelData.name) }
                                }
                            }
                        }
                    }
                }

                // Shopping List
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Alışveriş Listesi"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            TextField { id: shopName; placeholderText: "Alınacak malzeme"; Layout.fillWidth: true }
                            TextField { id: shopQty; placeholderText: "Miktar"; Layout.preferredWidth: 90 }
                            Button {
                                text: "Ekle"
                                highlighted: true
                                onClicked: {
                                    if (CraftBook.addShoppingItem(shopName.text, shopQty.text, "Genel")) {
                                        shopName.text = ""; shopQty.text = ""
                                    }
                                }
                            }
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: CraftBook.shoppingList
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 42
                                radius: 6
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    CheckBox { checked: modelData.bought; onClicked: CraftBook.toggleShoppingItem(modelData.id) }
                                    Text { text: modelData.name + " · " + modelData.qtySpec; color: modelData.bought ? root.textMuted : root.textPrimary; font.strikeout: modelData.bought; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Button { text: "×"; Layout.preferredWidth: 30; onClicked: root.requestDelete("shopping", modelData.id, modelData.name) }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 4: TECHNIQUES, GLOSSARY & CALCULATORS =================
            RowLayout {
                spacing: 12

                // Left: Calculators + Needle Table
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    spacing: 10

                    // Gauge Calculator
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 132
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            Text { text: "Örgü Örnek (Gauge) İlmek & Sıra Ölçekleyici"; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                            RowLayout {
                                spacing: 6
                                TextField { id: gSt; text: "20"; placeholderText: "İlmek/10cm"; Layout.fillWidth: true }
                                TextField { id: gRow; text: "26"; placeholderText: "Sıra/10cm"; Layout.fillWidth: true }
                                TextField { id: gW; text: "45"; placeholderText: "Hedef En (cm)"; Layout.fillWidth: true }
                                TextField { id: gH; text: "60"; placeholderText: "Hedef Boy (cm)"; Layout.fillWidth: true }
                            }
                            Text {
                                readonly property var res: CraftBook.calculateGaugeStitches(parseFloat(gSt.text) || 0, parseFloat(gRow.text) || 0, parseFloat(gW.text) || 0, parseFloat(gH.text) || 0)
                                text: "Gereken: " + res.stitches + " ilmek  ×  " + res.rows + " sıra"
                                color: root.accentPrimary
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                    }

                    // Price / Labor Calculator
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 132
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            Text { text: "El Emeği Maliyet & Fiyat Hesaplayıcı"; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                            RowLayout {
                                spacing: 6
                                TextField { id: pMat; text: "250"; placeholderText: "Malzeme ₺"; Layout.fillWidth: true }
                                TextField { id: pHrs; text: "4"; placeholderText: "Saat"; Layout.fillWidth: true }
                                TextField { id: pRate; text: "150"; placeholderText: "Saatlik ₺"; Layout.fillWidth: true }
                                TextField { id: pMargin; text: "25"; placeholderText: "Kâr %"; Layout.fillWidth: true }
                            }
                            Text {
                                readonly property var pres: CraftBook.calculateCraftPrice(parseFloat(pMat.text) || 0, parseFloat(pHrs.text) || 0, parseFloat(pRate.text) || 0, parseFloat(pMargin.text) || 0)
                                text: "Emek: " + Number(pres.laborCost).toFixed(0) + " ₺  ·  Maliyet: " + Number(pres.baseCost).toFixed(0) + " ₺  ·  Önerilen: " + Number(pres.suggestedPrice).toFixed(0) + " ₺"
                                color: root.successColor
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                    }

                    // Needle/Hook Table
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6
                            Text { text: "Şiş / Tığ Numarası Dönüştürücü (mm ↔ US ↔ UK)"; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 4
                                model: CraftBook.needleSizeTable
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 28
                                    radius: 4
                                    color: root.bgInput
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 8; anchors.rightMargin: 8
                                        Text { text: modelData.mm; color: root.accentPrimary; font.pixelSize: 11; font.bold: true; Layout.preferredWidth: 64 }
                                        Text { text: modelData.us; color: root.textPrimary; font.pixelSize: 11; Layout.preferredWidth: 74 }
                                        Text { text: modelData.uk; color: root.textMuted; font.pixelSize: 11; Layout.preferredWidth: 56 }
                                        Text { text: modelData.yarn; color: root.textPrimary; font.pixelSize: 11; Layout.fillWidth: true; elide: Text.ElideRight }
                                    }
                                }
                            }
                        }
                    }
                }

                // Right: Offline TR <-> EN Technique Glossary
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Teknik & Terim Sözlüğü (TR ↔ EN)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        TextField {
                            placeholderText: "Terim ara (ör. sık iğne, sc, gauge, kerf, bisküvi)..."
                            Layout.fillWidth: true
                            text: CraftBook.glossaryQuery
                            onTextChanged: CraftBook.glossaryQuery = text
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: CraftBook.techniqueGlossary
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                implicitHeight: gCol.implicitHeight + 14
                                radius: 6
                                color: root.bgInput
                                ColumnLayout {
                                    id: gCol
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 7
                                    spacing: 2
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.termTr + "  ↔  " + modelData.termEn; color: root.accentPrimary; font.pixelSize: 12; font.bold: true; Layout.fillWidth: true }
                                        Text { text: modelData.category; color: root.textMuted; font.pixelSize: 10 }
                                    }
                                    Text { text: modelData.meaning; color: root.textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 5: COMPLETED GALLERY & BACKUP =================
            ColumnLayout {
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Tamamlanan Ürünler Vitrini (" + CraftBook.completedProjects.length + ")"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: CraftBook.completedProjects
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 74
                                radius: 8
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text { text: modelData.title + " (" + modelData.category + ")"; color: root.successColor; font.pixelSize: 14; font.bold: true }
                                        Text { text: "Bitiş: " + (modelData.completedDate || "—") + "  ·  Süre: " + modelData.workedLabel + "  ·  Malzeme: " + Number(modelData.materialTotal).toFixed(0) + " ₺"; color: root.textPrimary; font.pixelSize: 11 }
                                        Text { text: "Not: " + (modelData.nextTimeNotes || modelData.techNotes || "—"); color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button {
                                        text: "Detayı Aç"
                                        onClicked: { CraftBook.selectProject(modelData.id); root.currentTab = 1 }
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 96
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Atölye Verisi Yedekleme (.zcb-backup)"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            TextField { id: backupField; text: CraftBook.defaultExportDirectory() + "/craftbook-yedek.zcb-backup"; Layout.fillWidth: true }
                            Button { text: "Yedek Al"; onClicked: backupSaveDialog.open() }
                            Button { text: "Yedekten Geri Yükle"; highlighted: true; onClicked: backupLoadDialog.open() }
                        }
                    }
                }
            }
        }

        // Footer status
        Text {
            text: CraftBook.statusMessage
            color: root.accentPrimary
            font.pixelSize: 12
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    // Animated Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 9999
        color: "#060B18"
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                id: splashLogo
                source: "qrc:/icons/zethropol-craft-book.png"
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
                text: "Zethropol CraftBook"
                color: "#F0F4FF"
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "El Sanatları Proje Yönetimi · Öğrenme Rehberi · Atölye Envanteri"
                color: "#8DA2C8"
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

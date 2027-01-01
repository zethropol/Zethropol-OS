import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1080
    height: 710
    minimumWidth: 840
    minimumHeight: 560
    visible: true
    title: "Zethropol DocLens v0.2.0 — Evrensel Belge & İçerik Tanıma"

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
    readonly property color bgInput: slateMode ? "#252C36" : (amberMode ? "#1B1412" : "#101D38")
    readonly property color borderSubtle: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color accentPrimary: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color accentBtn: slateMode ? "#5BA8B8" : (amberMode ? "#D97706" : "#0284C7")
    readonly property color neonShadow: slateMode ? "#47141A22" : (amberMode ? "#4AD97706" : "#4538BDF8")
    readonly property color textPrimary: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#F8FAFC")
    readonly property color textMuted: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#94A3B8")

    color: bgBase
    property int activeTab: 0
    property string pendingExportFormat: "txt"

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.bgBase }
            GradientStop { position: 0.5; color: root.bgGradMid }
            GradientStop { position: 1.0; color: root.bgBase }
        }
    }

    FileDialog {
        id: openDialog
        title: "Belge veya Fotoğraf Seç"
        nameFilters: ["Belgeler (*.pdf *.png *.jpg *.jpeg *.webp *.bmp *.tif *.tiff *.txt *.md)", "Tüm Dosyalar (*)"]
        onAccepted: DocLens.openDocument(selectedFile)
    }

    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        title: "Dışa Aktar"
        nameFilters: {
            if (root.pendingExportFormat === "searchable_pdf") return ["PDF (*.pdf)"]
            if (root.pendingExportFormat === "md") return ["Markdown (*.md)"]
            if (root.pendingExportFormat === "json") return ["JSON (*.json)"]
            if (root.pendingExportFormat === "csv") return ["CSV (*.csv)"]
            return ["Metin (*.txt)"]
        }
        onAccepted: {
            if (root.pendingExportFormat === "searchable_pdf") {
                DocLens.exportSearchablePdf(selectedFile)
            } else {
                DocLens.exportAs(root.pendingExportFormat, selectedFile)
            }
        }
    }

    FolderDialog {
        id: batchFolderDialog
        title: "Toplu İşlenecek Belge Klasörünü Seç"
        onAccepted: {
            DocLens.processFolderBatch(selectedFolder, selectedFolder + "/doclens-cikti", "json")
        }
    }

    DropArea {
        anchors.fill: parent
        onDropped: (drop) => {
            if (drop.hasUrls && drop.urls.length > 0) {
                DocLens.openDocument(drop.urls[0])
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Top Toolbar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 72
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
                anchors.margins: 14
                spacing: 10

                Image {
                    source: "qrc:/icons/zethropol-doclens.png"
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 42
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "Zethropol DocLens"
                        color: root.textPrimary
                        font.pixelSize: 20
                        font.bold: true
                    }
                    Text {
                        text: "Çevrimdışı OCR · Alan & Tablo Çıkarımı · SANE Tarayıcı · Toplu İşlem"
                        color: root.textMuted
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                ComboBox {
                    id: themeSelectorCombo
                    Layout.preferredWidth: 124
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: root.themeMode
                    onActivated: root.themeMode = currentIndex
                }

                ComboBox {
                    id: langBox
                    model: ["tur+eng", "tur", "eng"]
                    onActivated: DocLens.ocrLanguage = currentText
                }

                Button {
                    text: "Belge Aç"
                    onClicked: openDialog.open()
                    background: Rectangle { radius: 8; color: root.accentBtn; border.color: root.accentPrimary }
                    contentItem: Text { text: parent.text; color: "#FFFFFF"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Tarayıcı (SANE)"
                    enabled: !DocLens.busy
                    onClicked: DocLens.scanFromScanner()
                    background: Rectangle { radius: 8; color: root.bgInput; border.color: root.borderSubtle }
                    contentItem: Text { text: parent.text; color: "#A78BFA"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Toplu Klasör"
                    enabled: !DocLens.busy
                    onClicked: batchFolderDialog.open()
                    background: Rectangle { radius: 8; color: root.bgInput; border.color: root.borderSubtle }
                    contentItem: Text { text: parent.text; color: "#34D399"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Yeniden Tara"
                    enabled: DocLens.sourcePath.length > 0 && !DocLens.busy
                    onClicked: DocLens.runOcr()
                    background: Rectangle { radius: 8; color: root.bgInput; border.color: root.borderSubtle }
                    contentItem: Text { text: parent.text; color: root.accentPrimary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Main Split Content
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left: Source Preview & Export Actions
            Rectangle {
                Layout.preferredWidth: 310
                Layout.fillHeight: true
                radius: 14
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
                    anchors.margins: 14
                    spacing: 12

                    Text {
                        text: DocLens.sourceFileName.length > 0 ? DocLens.sourceFileName : "Belge Seçilmedi"
                        color: "#F8FAFC"
                        font.bold: true
                        font.pixelSize: 14
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 10
                        color: "#0F172A"
                        border.color: "#1E293B"
                        clip: true

                        Image {
                            anchors.fill: parent
                            anchors.margins: 8
                            visible: DocLens.previewImageUrl.length > 0
                            source: DocLens.previewImageUrl
                            fillMode: Image.PreserveAspectFit
                        }

                        ColumnLayout {
                            anchors.centerIn: parent
                            visible: DocLens.previewImageUrl.length === 0
                            spacing: 6
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: DocLens.documentType.length > 0 ? DocLens.documentType : "Sürükle & Bırak"
                                color: "#38BDF8"
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Text {
                                Layout.alignment: Qt.AlignHCenter
                                text: "PDF, PNG, JPG, WebP veya TXT"
                                color: "#64748B"
                                font.pixelSize: 11
                            }
                        }
                    }

                    Text {
                        text: "Dışa Aktar & Dönüştür"
                        color: "#94A3B8"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 8
                        rowSpacing: 8

                        Repeater {
                            model: [
                                { fmt: "txt", label: "TXT" },
                                { fmt: "md", label: "Markdown" },
                                { fmt: "json", label: "JSON" },
                                { fmt: "csv", label: "CSV Tablo" }
                            ]
                            delegate: Button {
                                Layout.fillWidth: true
                                text: modelData.label
                                onClicked: {
                                    root.pendingExportFormat = modelData.fmt
                                    saveDialog.open()
                                }
                                background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#E2E8F0"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        text: "Aranabilir PDF Oluştur"
                        onClicked: {
                            root.pendingExportFormat = "searchable_pdf"
                            saveDialog.open()
                        }
                        background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                        contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }
            }

            // Right: OCR Text, Fields & Tables
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 14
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
                    anchors.margins: 14
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Button {
                            text: "Metin (OCR)"
                            onClicked: root.activeTab = 0
                            background: Rectangle { radius: 8; color: root.activeTab === 0 ? "#1D4ED8" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            text: "Alanlar (" + DocLens.detectedFields.length + ")"
                            onClicked: root.activeTab = 1
                            background: Rectangle { radius: 8; color: root.activeTab === 1 ? "#1D4ED8" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Button {
                            text: "Tablolar (" + DocLens.detectedTableRows.length + ")"
                            onClicked: root.activeTab = 2
                            background: Rectangle { radius: 8; color: root.activeTab === 2 ? "#1D4ED8" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }

                        Item { Layout.fillWidth: true }

                        Button {
                            text: "Metni Kopyala"
                            onClicked: DocLens.copyTextToClipboard()
                            background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#38BDF8"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    // Tab 0: Extracted Text
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.activeTab === 0
                        TextArea {
                            text: DocLens.extractedText
                            wrapMode: TextArea.Wrap
                            color: "#E2E8F0"
                            font.pixelSize: 13
                            onEditingFinished: DocLens.analyzeText(text)
                            background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#1E293B" }
                        }
                    }

                    // Tab 1: Detected Fields
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.activeTab === 1
                        spacing: 8
                        clip: true
                        model: DocLens.detectedFields
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 44
                            radius: 8
                            color: "#0F172A"
                            border.color: "#1E293B"
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 12
                                Rectangle {
                                    radius: 6
                                    color: "#1E3A8A"
                                    implicitWidth: catLbl.implicitWidth + 14
                                    implicitHeight: 24
                                    Text { id: catLbl; anchors.centerIn: parent; text: modelData.category; color: "#93C5FD"; font.pixelSize: 11; font.bold: true }
                                }
                                Text {
                                    text: modelData.value
                                    color: "#F8FAFC"
                                    font.pixelSize: 13
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }

                    // Tab 2: Detected Table Rows
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.activeTab === 2
                        spacing: 6
                        clip: true
                        model: DocLens.detectedTableRows
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 40
                            radius: 8
                            color: "#0F172A"
                            border.color: "#1E293B"
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.margins: 10
                                text: modelData.summary
                                color: "#CBD5E1"
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        // Status Bar
        Text {
            text: DocLens.statusMessage
            color: root.accentPrimary
            font.pixelSize: 12
        }
    }
}

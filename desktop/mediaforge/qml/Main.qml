import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    width: 1020
    height: 700
    minimumWidth: 800
    minimumHeight: 560
    visible: true
    title: "Zethropol MediaForge — Evrensel Medya Dönüştürme & Düzenleme"
    color: root.bgCanvas

    Settings {
        id: uiSettings
        category: "Appearance"
        property string themeName: "Neon Navy"
    }

    readonly property var themes: ({
        "Neon Navy": {
            gradTop: "#070C18", gradMid: "#0B1326", gradBot: "#070D1B",
            bgHeader: "#0D162B", bgCard: "#0E172A", bgCardAlt: "#101D38",
            borderSubtle: "#1F3256", textPrimary: "#F1F5F9", textSecondary: "#94A3B8",
            accent: "#38BDF8", accentText: "#06101D", shadowColor: "#5938BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgHeader: "#20170E", bgCard: "#231910", bgCardAlt: "#2B1F14",
            borderSubtle: "#4A3522", textPrimary: "#FEF3C7", textSecondary: "#D6B892",
            accent: "#F59E0B", accentText: "#1A1106", shadowColor: "#59F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgHeader: "#323C4A", bgCard: "#36404E", bgCardAlt: "#252C36",
            borderSubtle: "#485466", textPrimary: "#E2E7EE", textSecondary: "#A5B2C4",
            accent: "#5BA8B8", accentText: "#142029", shadowColor: "#595BA8B8"
        }
    })
    readonly property var activeTheme: themes[uiSettings.themeName] || themes["Neon Navy"]
    readonly property color bgCanvas: activeTheme.gradMid
    readonly property color bgHeader: activeTheme.bgHeader
    readonly property color bgCard: activeTheme.bgCard
    readonly property color bgCardAlt: activeTheme.bgCardAlt
    readonly property color borderSubtle: activeTheme.borderSubtle
    readonly property color textPrimary: activeTheme.textPrimary
    readonly property color textSecondary: activeTheme.textSecondary
    readonly property color accent: activeTheme.accent
    readonly property color accentText: activeTheme.accentText
    readonly property color shadowColor: activeTheme.shadowColor
    readonly property color accentEmerald: "#10B981"

    property string muxAudioPath: ""

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.activeTheme.gradTop }
            GradientStop { position: 0.5; color: root.activeTheme.gradMid }
            GradientStop { position: 1.0; color: root.activeTheme.gradBot }
        }
    }

    FileDialog {
        id: muxAudioDialog
        title: "Birleştirilecek Ses Dosyasını Seç"
        nameFilters: ["Ses (*.mp3 *.flac *.wav *.ogg *.m4a)", "Tüm Dosyalar (*)"]
        onAccepted: {
            root.muxAudioPath = selectedFile
            muxSaveDialog.open()
        }
    }

    FileDialog {
        id: muxSaveDialog
        fileMode: FileDialog.SaveFile
        title: "Birleştirilmiş Videoyu Kaydet"
        nameFilters: ["Video (*.mp4 *.mkv *.webm *.mov)", "Tüm Dosyalar (*)"]
        onAccepted: MediaForge.mergeVideoAndAudio(MediaForge.sourcePath, root.muxAudioPath, selectedFile)
    }

    FolderDialog {
        id: batchFolderDialog
        title: "Toplu Dönüştürülecek Klasörü Seç"
        onAccepted: MediaForge.convertFolderBatch(selectedFolder, selectedFolder + "/mediaforge-cikti", formatBox.currentText, qualityBox.currentText)
    }

    FileDialog {
        id: openDialog
        title: "Medya Dosyası Seç"
        nameFilters: ["Medya (*.mp4 *.mkv *.webm *.mov *.mp3 *.flac *.wav *.ogg *.png *.jpg *.jpeg *.webp *.avif)", "Tüm Dosyalar (*)"]
        onAccepted: MediaForge.openMedia(selectedFile)
    }

    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        title: "Çıktı Dosyasını Kaydet"
        nameFilters: ["Medya (*.mp4 *.mkv *.webm *.mp3 *.flac *.wav *.ogg *.webp *.png *.jpg *.avif)", "Tüm Dosyalar (*)"]
        onAccepted: {
            MediaForge.convertMedia(
                formatBox.currentText,
                qualityBox.currentText,
                trimStartField.text,
                trimEndField.text,
                resBox.currentText,
                extractAudioCheck.checked,
                selectedFile
            )
        }
    }

    DropArea {
        anchors.fill: parent
        onDropped: (drop) => {
            if (drop.hasUrls && drop.urls.length > 0) {
                MediaForge.openMedia(drop.urls[0])
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header (2-row layout to guarantee zero overflow at 800px)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 22
            radius: 12
            color: root.bgHeader
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.72
                shadowVerticalOffset: 4
                shadowColor: root.shadowColor
            }

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 11
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Image {
                        source: "qrc:/icons/zethropol-mediaforge.png"
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        RowLayout {
                            spacing: 8
                            Text { text: "Zethropol MediaForge"; color: root.textPrimary; font.pixelSize: 18; font.bold: true }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: root.borderSubtle
                                implicitWidth: mfVerLbl.implicitWidth + 12
                                implicitHeight: 20
                                Text { id: mfVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accent; font.pixelSize: 10; font.bold: true }
                            }
                        }
                        Text {
                            text: "Video · Ses · Görsel Dönüştürme · Birleştirme (Mux) · Toplu İşlem"
                            color: root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                        }
                    }

                    ComboBox {
                        id: themeCombo
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                        implicitWidth: 124
                        font.pixelSize: 11
                        onActivated: uiSettings.themeName = currentText
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Button { text: "Medya Aç"; enabled: !MediaForge.busy; onClicked: openDialog.open() }
                    Button { text: "Video + Ses Birleştir"; enabled: !MediaForge.busy && MediaForge.sourcePath.length > 0; onClicked: muxAudioDialog.open() }
                    Button { text: "Klasörü Toplu Dönüştür"; enabled: !MediaForge.busy; onClicked: batchFolderDialog.open() }
                }
            }
        }

        // Source Media Info + Image Preview Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Math.max(infoCol.implicitHeight, imgPreview.visible ? 78 : 0) + 24
            radius: 12
            color: root.bgCard
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.72
                shadowVerticalOffset: 4
                shadowColor: root.shadowColor
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 14

                Image {
                    id: imgPreview
                    visible: MediaForge.mediaType === "Görsel" && MediaForge.sourcePath.length > 0
                    source: visible ? ("file://" + MediaForge.sourcePath) : ""
                    Layout.preferredWidth: 78
                    Layout.preferredHeight: 78
                    fillMode: Image.PreserveAspectCrop
                    clip: true
                }

                ColumnLayout {
                    id: infoCol
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 4
                    Text {
                        text: MediaForge.sourceFileName.length > 0 ? MediaForge.sourceFileName : "Dosya seçilmedi (Sürükle-Bırak destekli)"
                        color: root.textPrimary
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "Tür: " + (MediaForge.mediaType || "-") + " · Kodek: " + MediaForge.codecInfo + " · Çözünürlük: " + MediaForge.resolutionInfo + " · Süre: " + MediaForge.durationInfo
                        color: root.textSecondary
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "Orijinal Boyut: " + MediaForge.originalSizeFormatted
                              + (MediaForge.comparisonSummary.length > 0 ? ("  →  " + MediaForge.comparisonSummary) : "")
                        color: root.accent
                        font.pixelSize: 12
                        font.bold: true
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Quick Presets Card
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: presetCol.implicitHeight + 20
            radius: 12
            color: root.bgCard
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.72
                shadowVerticalOffset: 4
                shadowColor: root.shadowColor
            }

            ColumnLayout {
                id: presetCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 6
                Text { text: "Hızlı Hazır Profiller"; color: root.accent; font.pixelSize: 12; font.bold: true }
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Button {
                        text: "Web / WhatsApp (720p MP4)"
                        onClicked: {
                            formatBox.currentIndex = formatBox.find("mp4")
                            qualityBox.currentIndex = qualityBox.find("Dengeli")
                            resBox.currentIndex = resBox.find("720p")
                            extractAudioCheck.checked = false
                        }
                    }
                    Button {
                        text: "Yüksek Kalite Arşiv (MKV)"
                        onClicked: {
                            formatBox.currentIndex = formatBox.find("mkv")
                            qualityBox.currentIndex = qualityBox.find("Yüksek")
                            resBox.currentIndex = resBox.find("Orijinal")
                            extractAudioCheck.checked = false
                        }
                    }
                    Button {
                        text: "Sadece MP3 Ses Çıkar"
                        onClicked: {
                            formatBox.currentIndex = formatBox.find("mp3")
                            qualityBox.currentIndex = qualityBox.find("Yüksek")
                            extractAudioCheck.checked = true
                        }
                    }
                    Button {
                        text: "WebP Görsel Sıkıştır"
                        onClicked: {
                            formatBox.currentIndex = formatBox.find("webp")
                            qualityBox.currentIndex = qualityBox.find("Dengeli")
                            resBox.currentIndex = resBox.find("Orijinal")
                            extractAudioCheck.checked = false
                        }
                    }
                }
            }
        }

        // Conversion Options Card
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 12
            color: root.bgCard
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.72
                shadowVerticalOffset: 4
                shadowColor: root.shadowColor
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                GridLayout {
                    Layout.fillWidth: true
                    columns: 4
                    columnSpacing: 10
                    rowSpacing: 10

                    Text { text: "Hedef Format:"; color: root.textSecondary; font.pixelSize: 12 }
                    ComboBox { id: formatBox; Layout.fillWidth: true; model: ["mp4", "mkv", "webm", "mp3", "flac", "wav", "ogg", "webp", "png", "jpg", "avif"] }

                    Text { text: "Kalite:"; color: root.textSecondary; font.pixelSize: 12 }
                    ComboBox { id: qualityBox; Layout.fillWidth: true; model: ["Dengeli", "Yüksek", "Küçük Boyut"] }

                    Text { text: "Çözünürlük:"; color: root.textSecondary; font.pixelSize: 12 }
                    ComboBox { id: resBox; Layout.fillWidth: true; model: ["Orijinal", "1080p", "720p", "480p"] }

                    Text { text: "Kırpma (Başl. / Bitiş):"; color: root.textSecondary; font.pixelSize: 12 }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        TextField { id: trimStartField; Layout.fillWidth: true; placeholderText: "00:00:00" }
                        TextField { id: trimEndField; Layout.fillWidth: true; placeholderText: "00:01:00" }
                    }
                }

                CheckBox {
                    id: extractAudioCheck
                    text: "Yalnızca ses akışını çıkar (videoyu atla)"
                    contentItem: Text {
                        leftPadding: extractAudioCheck.indicator.width + 6
                        text: extractAudioCheck.text
                        color: root.textPrimary
                        font.pixelSize: 12
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Item { Layout.fillHeight: true }

                Flow {
                    Layout.fillWidth: true
                    spacing: 10
                    Button {
                        text: MediaForge.busy ? "Dönüştürülüyor..." : "Dönüştür ve Kaydet"
                        enabled: !MediaForge.busy && MediaForge.sourcePath.length > 0
                        onClicked: saveDialog.open()
                    }
                    Button {
                        visible: MediaForge.lastOutputPath.length > 0
                        text: "Çıktıyı Aç"
                        onClicked: MediaForge.openLastOutput()
                    }
                    Button {
                        visible: MediaForge.lastOutputPath.length > 0
                        text: "Çıktı Klasörünü Aç"
                        onClicked: MediaForge.openLastOutputFolder()
                    }
                }
            }
        }

        Text {
            text: MediaForge.statusMessage
            color: root.accentEmerald
            font.pixelSize: 12
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
}

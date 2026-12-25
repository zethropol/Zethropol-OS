import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 980
    height: 660
    minimumWidth: 780
    minimumHeight: 520
    visible: true
    title: "Zethropol MediaForge — Evrensel Medya Dönüştürme & Düzenleme"
    color: "#0B1020"

    property string muxAudioPath: ""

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
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 72
            radius: 12
            color: "#131B2E"
            border.color: "#1E293B"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-mediaforge.png"
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 42
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "Zethropol MediaForge"
                        color: "#F8FAFC"
                        font.pixelSize: 20
                        font.bold: true
                    }
                    Text {
                        text: "Video · Ses · Görsel Dönüştürme · Birleştirme (Mux) · Toplu İşlem"
                        color: "#94A3B8"
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "Medya Aç"
                    onClicked: openDialog.open()
                    background: Rectangle { radius: 8; color: "#0284C7"; border.color: "#38BDF8" }
                    contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Ses + Video Birleştir"
                    enabled: MediaForge.sourcePath.length > 0 && !MediaForge.busy
                    onClicked: muxAudioDialog.open()
                    background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                    contentItem: Text { text: parent.text; color: "#A78BFA"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Toplu Klasör"
                    enabled: !MediaForge.busy
                    onClicked: batchFolderDialog.open()
                    background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                    contentItem: Text { text: parent.text; color: "#34D399"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Split Body
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left: Media Info & Size Comparison
            Rectangle {
                Layout.preferredWidth: 320
                Layout.fillHeight: true
                radius: 12
                color: "#131B2E"
                border.color: "#1E293B"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    Text {
                        text: MediaForge.sourceFileName.length > 0 ? MediaForge.sourceFileName : "Dosya Seçilmedi"
                        color: "#F8FAFC"
                        font.bold: true
                        font.pixelSize: 15
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }

                    Repeater {
                        model: [
                            { k: "Medya Türü", v: MediaForge.mediaType.length > 0 ? MediaForge.mediaType : "-" },
                            { k: "Codec", v: MediaForge.codecInfo },
                            { k: "Çözünürlük", v: MediaForge.resolutionInfo },
                            { k: "Süre", v: MediaForge.durationInfo },
                            { k: "Orijinal Boyut", v: MediaForge.originalSizeFormatted }
                        ]
                        delegate: RowLayout {
                            Layout.fillWidth: true
                            Text { text: modelData.k; color: "#94A3B8"; font.pixelSize: 12; Layout.fillWidth: true }
                            Text { text: modelData.v; color: "#E2E8F0"; font.pixelSize: 12; font.bold: true }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 84
                        radius: 10
                        color: "#0F172A"
                        border.color: MediaForge.comparisonSummary.length > 0 ? "#10B981" : "#1E293B"

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 4
                            Text { text: "Boyut & Kalite Karşılaştırması"; color: "#94A3B8"; font.pixelSize: 11; font.bold: true }
                            Text {
                                text: MediaForge.comparisonSummary.length > 0 ? MediaForge.comparisonSummary : "Dönüştürme sonrası burada görünür"
                                color: MediaForge.comparisonSummary.length > 0 ? "#6EE7B7" : "#64748B"
                                font.pixelSize: 13
                                font.bold: true
                                wrapMode: Text.Wrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }
                }
            }

            // Right: Conversion & Editing Controls
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: "#131B2E"
                border.color: "#1E293B"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 14

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 14
                        rowSpacing: 12

                        Text { text: "Hedef Format"; color: "#CBD5E1"; font.pixelSize: 13 }
                        ComboBox {
                            id: formatBox
                            Layout.fillWidth: true
                            model: ["mp4", "mkv", "webm", "mp3", "flac", "wav", "ogg", "png", "jpg", "webp", "avif"]
                        }

                        Text { text: "Kalite Profili"; color: "#CBD5E1"; font.pixelSize: 13 }
                        ComboBox {
                            id: qualityBox
                            Layout.fillWidth: true
                            model: ["balanced", "high", "small"]
                        }

                        Text { text: "Yeniden Boyutlandır"; color: "#CBD5E1"; font.pixelSize: 13 }
                        ComboBox {
                            id: resBox
                            Layout.fillWidth: true
                            model: ["Orijinal", "1080p", "720p", "480p"]
                        }

                        Text { text: "Kırpma Başlangıç (ss)"; color: "#CBD5E1"; font.pixelSize: 13 }
                        TextField {
                            id: trimStartField
                            Layout.fillWidth: true
                            placeholderText: "örn. 00:00:05 (isteğe bağlı)"
                            color: "#F8FAFC"
                            placeholderTextColor: "#64748B"
                            background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#334155" }
                        }

                        Text { text: "Kırpma Bitiş (to)"; color: "#CBD5E1"; font.pixelSize: 13 }
                        TextField {
                            id: trimEndField
                            Layout.fillWidth: true
                            placeholderText: "örn. 00:00:25 (isteğe bağlı)"
                            color: "#F8FAFC"
                            placeholderTextColor: "#64748B"
                            background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#334155" }
                        }
                    }

                    CheckBox {
                        id: extractAudioCheck
                        text: "Videodan yalnızca sesi çıkar"
                        contentItem: Text {
                            text: parent.text
                            color: "#E2E8F0"
                            font.pixelSize: 13
                            leftPadding: parent.indicator.width + 8
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Item { Layout.fillHeight: true }

                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 44
                        text: MediaForge.busy ? "Dönüştürülüyor..." : "Dönüştür ve Kaydet"
                        enabled: MediaForge.sourcePath.length > 0 && !MediaForge.busy
                        onClicked: saveDialog.open()
                        background: Rectangle {
                            radius: 10
                            color: parent.enabled ? "#065F46" : "#1E293B"
                            border.color: parent.enabled ? "#10B981" : "#334155"
                        }
                        contentItem: Text {
                            text: parent.text
                            color: "#ECFDF5"
                            font.bold: true
                            font.pixelSize: 14
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
        }

        // Footer
        Text {
            text: MediaForge.statusMessage
            color: "#38BDF8"
            font.pixelSize: 12
        }
    }
}

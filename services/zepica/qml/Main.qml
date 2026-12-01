import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "zepicaMainWindow"

    visible: true
    width: 1060
    height: 740
    minimumWidth: 820
    minimumHeight: 580
    title: "Zethropol ZEPICA — Görsel Üretim Stüdyosu"
    color: "#050818"

    property var currentProfiles: ZepicaBridge.profilesForMode(ZepicaBridge.activeMode)
    property string selectedProfileId: currentProfiles.length > 0 ? currentProfiles[0].id : "anime-cel"
    property string selectedBackend: "local-dev"

    function syncModeProfiles(modeStr) {
        ZepicaBridge.activeMode = modeStr
        currentProfiles = ZepicaBridge.profilesForMode(modeStr)
        if (currentProfiles.length > 0) {
            selectedProfileId = currentProfiles[0].id
            stepsSpin.value = currentProfiles[0].recommendedSteps
            widthSpin.value = currentProfiles[0].defaultWidth
            heightSpin.value = currentProfiles[0].defaultHeight
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + 20
            radius: 14
            color: "#0A1030"
            border.width: 1
            border.color: "#1F3370"

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Rectangle {
                    width: 42
                    height: 42
                    radius: 11
                    border.width: 1
                    border.color: Qt.rgba(1, 1, 1, 0.45)
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#00E5FF" }
                        GradientStop { position: 0.55; color: "#2979FF" }
                        GradientStop { position: 1.0; color: "#7C4DFF" }
                    }
                    Text {
                        anchors.centerIn: parent
                        text: "Z"
                        color: "#FFFFFF"
                        font.pixelSize: 20
                        font.bold: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "ZEPICA Görsel Üretim Alt Sistemi"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 19
                        font.bold: true
                    }
                    Text {
                        text: "Anime & Fotogerçekçi Üretim Motoru  •  Yerel Geliştirme (dev-pc) & ANCHA Hazır"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }
                }

                ZethropolButton {
                    objectName: "modeAnimeButton"
                    text: "Anime Modu"
                    checkable: true
                    checked: ZepicaBridge.activeMode === "anime"
                    onClicked: root.syncModeProfiles("anime")
                }

                ZethropolButton {
                    objectName: "modePhotoButton"
                    text: "Fotogerçekçi Mod"
                    checkable: true
                    checked: ZepicaBridge.activeMode === "photorealistic"
                    onClicked: root.syncModeProfiles("photorealistic")
                }
            }
        }

        // Main Split Content
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left Controls Panel
            Rectangle {
                Layout.preferredWidth: 410
                Layout.fillHeight: true
                radius: 14
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    Label {
                        text: "Alt Stil Profili"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: root.currentProfiles
                            delegate: ZethropolButton {
                                required property var modelData
                                Layout.fillWidth: true
                                text: modelData.displayName.replace("Anime — ", "").replace("Fotogerçekçi — ", "")
                                checkable: true
                                checked: root.selectedProfileId === modelData.id
                                onClicked: {
                                    root.selectedProfileId = modelData.id
                                    stepsSpin.value = modelData.recommendedSteps
                                    widthSpin.value = modelData.defaultWidth
                                    heightSpin.value = modelData.defaultHeight
                                }
                            }
                        }
                    }

                    Label {
                        text: "Görsel İstemi (Prompt) *"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    TextArea {
                        id: promptInput
                        objectName: "zepicaPromptInput"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 92
                        placeholderText: ZepicaBridge.activeMode === "anime"
                            ? "Örn: Neon lacivert gökyüzü altında fütüristik şehirde anime kahramanı..."
                            : "Örn: 85mm lens ile doğal gün ışığında stüdyo portresi..."
                        placeholderTextColor: "#6B86BA"
                        color: "#FFFFFF"
                        font.pixelSize: 13
                        wrapMode: TextArea.Wrap
                        padding: 9
                        background: Rectangle {
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: promptInput.activeFocus ? "#00E5FF" : "#1F3370"
                        }
                    }

                    Label {
                        text: "Negatif İstem (İsteğe Bağlı)"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    TextField {
                        id: negativeInput
                        objectName: "zepicaNegativeInput"
                        Layout.fillWidth: true
                        placeholderText: "Örn: bulanık, düşük çözünürlük, filigran..."
                        placeholderTextColor: "#6B86BA"
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        padding: 8
                        background: Rectangle {
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: negativeInput.activeFocus ? "#00E5FF" : "#1F3370"
                        }
                    }

                    // Dimensions & Steps Grid
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 8

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Label { text: "Genişlik (px)"; color: "#B8D8FF"; font.pixelSize: 11 }
                            SpinBox {
                                id: widthSpin
                                objectName: "zepicaWidthSpin"
                                Layout.fillWidth: true
                                from: 256; to: 2048; stepSize: 64; value: 768
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Label { text: "Yükseklik (px)"; color: "#B8D8FF"; font.pixelSize: 11 }
                            SpinBox {
                                id: heightSpin
                                objectName: "zepicaHeightSpin"
                                Layout.fillWidth: true
                                from: 256; to: 2048; stepSize: 64; value: 512
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Label { text: "Adım Sayısı"; color: "#B8D8FF"; font.pixelSize: 11 }
                            SpinBox {
                                id: stepsSpin
                                objectName: "zepicaStepsSpin"
                                Layout.fillWidth: true
                                from: 1; to: 150; stepSize: 2; value: 28
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            Label { text: "Seed (-1 = Otomatik)"; color: "#B8D8FF"; font.pixelSize: 11 }
                            TextField {
                                id: seedInput
                                objectName: "zepicaSeedInput"
                                Layout.fillWidth: true
                                text: "-1"
                                color: "#FFFFFF"
                                font.pixelSize: 12
                                padding: 7
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: seedInput.activeFocus ? "#00E5FF" : "#1F3370"
                                }
                            }
                        }
                    }

                    // Backend Selection (Local dev-pc vs ANCHA Remote)
                    Label {
                        text: "Çalıştırma Arka Ucu"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        ZethropolButton {
                            Layout.fillWidth: true
                            text: "Yerel (dev-pc)"
                            checkable: true
                            checked: root.selectedBackend === "local-dev"
                            onClicked: root.selectedBackend = "local-dev"
                        }
                        ZethropolButton {
                            Layout.fillWidth: true
                            text: "ANCHA Uzak"
                            checkable: true
                            checked: root.selectedBackend === "ancha-remote"
                            onClicked: root.selectedBackend = "ancha-remote"
                        }
                    }

                    TextField {
                        id: anchaUrlInput
                        visible: root.selectedBackend === "ancha-remote"
                        Layout.fillWidth: true
                        placeholderText: "ANCHA Uç Noktası (örn. http://192.168.1.50:8420)"
                        placeholderTextColor: "#6B86BA"
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        padding: 8
                        background: Rectangle {
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: anchaUrlInput.activeFocus ? "#00E5FF" : "#1F3370"
                        }
                    }

                    Rectangle {
                        visible: ZepicaBridge.lastError.length > 0
                        Layout.fillWidth: true
                        implicitHeight: errLbl.implicitHeight + 10
                        radius: 8
                        color: "#361233"
                        border.width: 1
                        border.color: "#FF4D8D"
                        Text {
                            id: errLbl
                            anchors.fill: parent
                            anchors.margins: 5
                            text: ZepicaBridge.lastError
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    Item { Layout.fillHeight: true }

                    ZethropolButton {
                        objectName: "zepicaGenerateButton"
                        Layout.fillWidth: true
                        implicitHeight: 40
                        text: "Görsel Üret"
                        tone: "primary"
                        onClicked: {
                            const parsedSeed = parseInt(seedInput.text.trim(), 10)
                            const finalSeed = isNaN(parsedSeed) ? -1 : parsedSeed
                            ZepicaBridge.generateImage(
                                promptInput.text,
                                negativeInput.text,
                                ZepicaBridge.activeMode,
                                root.selectedProfileId,
                                widthSpin.value,
                                heightSpin.value,
                                stepsSpin.value,
                                ZepicaBridge.activeMode === "photorealistic" ? 5.5 : 7.0,
                                finalSeed,
                                root.selectedBackend,
                                anchaUrlInput.text
                            )
                        }
                    }
                }
            }

            // Right Preview & History Panel
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 12

                // Preview Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 330
                    radius: 14
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"
                    clip: true

                    Image {
                        id: previewImg
                        objectName: "zepicaPreviewImage"
                        anchors.fill: parent
                        anchors.margins: 12
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        source: ZepicaBridge.lastGeneratedImagePath.length > 0
                            ? ("file://" + ZepicaBridge.lastGeneratedImagePath)
                            : ""
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: ZepicaBridge.lastGeneratedImagePath.length === 0
                        text: "Üretilen görsel burada görüntülenecek"
                        color: "#B8D8FF"
                        font.pixelSize: 14
                    }

                    Text {
                        objectName: "zepicaPreviewSummary"
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 10
                        visible: ZepicaBridge.lastGeneratedSummary.length > 0
                        text: ZepicaBridge.lastGeneratedSummary
                        color: "#00E5FF"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                // History Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 14
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                text: "Üretim Geçmişi (" + ZepicaBridge.totalCount + ")"
                                color: "#FFFFFF"
                                font.pixelSize: 14
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            ZethropolButton {
                                text: "Tümü"
                                checkable: true
                                checked: ZepicaBridge.filterMode === "all"
                                implicitHeight: 28
                                onClicked: ZepicaBridge.filterMode = "all"
                            }
                            ZethropolButton {
                                text: "Anime"
                                checkable: true
                                checked: ZepicaBridge.filterMode === "anime"
                                implicitHeight: 28
                                onClicked: ZepicaBridge.filterMode = "anime"
                            }
                            ZethropolButton {
                                text: "Fotogerçekçi"
                                checkable: true
                                checked: ZepicaBridge.filterMode === "photorealistic"
                                implicitHeight: 28
                                onClicked: ZepicaBridge.filterMode = "photorealistic"
                            }
                        }

                        ListView {
                            id: historyListView
                            objectName: "zepicaHistoryListView"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 6
                            clip: true
                            model: ZepicaBridge

                            delegate: Rectangle {
                                required property string recordId
                                required property string prompt
                                required property string profileName
                                required property int imgWidth
                                required property int imgHeight
                                required property var seed
                                required property string status

                                width: historyListView.width
                                implicitHeight: 48
                                radius: 8
                                color: "#070C24"
                                border.width: 1
                                border.color: "#1F3370"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 8

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text {
                                            Layout.fillWidth: true
                                            text: prompt
                                            textFormat: Text.PlainText
                                            color: "#FFFFFF"
                                            font.pixelSize: 12
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: profileName + " • " + imgWidth + "x" + imgHeight + " • Seed " + seed + " • " + status
                                            textFormat: Text.PlainText
                                            color: "#B8D8FF"
                                            font.pixelSize: 10
                                            elide: Text.ElideRight
                                        }
                                    }

                                    ZethropolButton {
                                        text: "Sil"
                                        tone: "danger"
                                        implicitHeight: 26
                                        leftPadding: 8
                                        rightPadding: 8
                                        onClicked: ZepicaBridge.deleteRecord(recordId)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "zetoneMainWindow"

    visible: true
    width: 1060
    height: 740
    minimumWidth: 820
    minimumHeight: 580
    title: "Zethropol ZETONE — Türkçe Ses ve Müzik Stüdyosu"
    color: "#050818"

    property var genres: ZetoneBridge.musicProfiles()
    property var vocals: ZetoneBridge.vocalProfiles()
    property string selectedGenreId: genres.length > 0 ? genres[0].id : "anatolian-synth"
    property string selectedVocalId: vocals.length > 0 ? vocals[0].id : "tr-female-clear"
    property string selectedBackend: "local-dev"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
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
                        text: "♪"
                        color: "#FFFFFF"
                        font.pixelSize: 22
                        font.bold: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "ZETONE Ses ve Müzik Üretim Alt Sistemi"
                        textFormat: Text.PlainText
                        color: "#FFFFFF"
                        font.pixelSize: 19
                        font.bold: true
                    }
                    Text {
                        text: "Türkçe Telaffuz & Heceleme Motoru  •  Söz/Beste/Aranjman  •  dev-pc & ANCHA Hazır"
                        textFormat: Text.PlainText
                        color: "#B8D8FF"
                        font.pixelSize: 12
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left Controls
            Rectangle {
                Layout.preferredWidth: 430
                Layout.fillHeight: true
                radius: 14
                color: "#0A1030"
                border.width: 1
                border.color: "#1F3370"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 9

                    Label {
                        text: "Şarkı Konusu"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    TextField {
                        id: topicInput
                        objectName: "zetoneTopicInput"
                        Layout.fillWidth: true
                        placeholderText: "Örn: Gece İstanbul'da neon ışıklar altında yolculuk"
                        placeholderTextColor: "#6B86BA"
                        color: "#FFFFFF"
                        font.pixelSize: 13
                        padding: 8
                        background: Rectangle {
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: topicInput.activeFocus ? "#00E5FF" : "#1F3370"
                        }
                    }

                    Label {
                        text: "Örnek Kıta veya Cümle (İsteğe Bağlı)"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    TextArea {
                        id: verseInput
                        objectName: "zetoneVerseInput"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 74
                        placeholderText: "Kendi kıtanızı veya başlangıç cümlenizi yazabilirsiniz..."
                        placeholderTextColor: "#6B86BA"
                        color: "#FFFFFF"
                        font.pixelSize: 12
                        wrapMode: TextArea.Wrap
                        padding: 8
                        background: Rectangle {
                            radius: 8
                            color: "#050818"
                            border.width: 1
                            border.color: verseInput.activeFocus ? "#00E5FF" : "#1F3370"
                        }
                    }

                    Label {
                        text: "Müzik Türü"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 6
                        rowSpacing: 6

                        Repeater {
                            model: root.genres
                            delegate: ZethropolButton {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 30
                                text: modelData.displayName
                                checkable: true
                                checked: root.selectedGenreId === modelData.id
                                onClicked: {
                                    root.selectedGenreId = modelData.id
                                    tempoSpin.value = modelData.defaultBpm
                                }
                            }
                        }
                    }

                    Label {
                        text: "Türkçe Vokal / Telaffuz Profili"
                        color: "#B8D8FF"
                        font.pixelSize: 12
                        font.bold: true
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 2
                        columnSpacing: 6
                        rowSpacing: 6

                        Repeater {
                            model: root.vocals
                            delegate: ZethropolButton {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 30
                                text: modelData.displayName
                                checkable: true
                                checked: root.selectedVocalId === modelData.id
                                onClicked: root.selectedVocalId = modelData.id
                            }
                        }
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 3
                        columnSpacing: 8

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3
                            Label { text: "Tempo (BPM)"; color: "#B8D8FF"; font.pixelSize: 11 }
                            SpinBox {
                                id: tempoSpin
                                Layout.fillWidth: true
                                from: 60; to: 200; stepSize: 2; value: 112
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3
                            Label { text: "Süre (sn)"; color: "#B8D8FF"; font.pixelSize: 11 }
                            SpinBox {
                                id: durationSpin
                                Layout.fillWidth: true
                                from: 4; to: 240; stepSize: 2; value: 8
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3
                            Label { text: "Seed"; color: "#B8D8FF"; font.pixelSize: 11 }
                            TextField {
                                id: seedInput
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
                        visible: ZetoneBridge.lastError.length > 0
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
                            text: ZetoneBridge.lastError
                            textFormat: Text.PlainText
                            color: "#FFFFFF"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    Item { Layout.fillHeight: true }

                    ZethropolButton {
                        objectName: "zetoneComposeButton"
                        Layout.fillWidth: true
                        implicitHeight: 40
                        text: "Söz ve Beste Üret"
                        tone: "primary"
                        onClicked: {
                            const parsedSeed = parseInt(seedInput.text.trim(), 10)
                            const finalSeed = isNaN(parsedSeed) ? -1 : parsedSeed
                            ZetoneBridge.composeTrack(
                                topicInput.text,
                                verseInput.text,
                                root.selectedGenreId,
                                root.selectedVocalId,
                                "neon-night",
                                tempoSpin.value,
                                durationSpin.value,
                                finalSeed,
                                root.selectedBackend,
                                anchaUrlInput.text
                            )
                        }
                    }
                }
            }

            // Right Lyrics + History
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 350
                    radius: 14
                    color: "#0A1030"
                    border.width: 1
                    border.color: "#1F3370"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text {
                            text: "Üretilen Türkçe Şarkı Sözü & Beste Özeti"
                            color: "#FFFFFF"
                            font.pixelSize: 14
                            font.bold: true
                        }

                        Text {
                            objectName: "zetoneSummaryLabel"
                            visible: ZetoneBridge.lastSummary.length > 0
                            Layout.fillWidth: true
                            text: ZetoneBridge.lastSummary
                            color: "#00E5FF"
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }

                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true

                            TextArea {
                                objectName: "zetoneLyricsView"
                                readOnly: true
                                text: ZetoneBridge.lastLyrics.length > 0
                                    ? ZetoneBridge.lastLyrics
                                    : "Sol panelden bir konu veya örnek kıta girip 'Söz ve Beste Üret' butonuna tıklayın."
                                color: "#E6F1FF"
                                font.pixelSize: 12
                                wrapMode: TextArea.Wrap
                                background: Rectangle {
                                    radius: 8
                                    color: "#050818"
                                    border.width: 1
                                    border.color: "#1F3370"
                                }
                            }
                        }
                    }
                }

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

                        Text {
                            text: "Üretim Geçmişi (" + ZetoneBridge.totalCount + ")"
                            color: "#FFFFFF"
                            font.pixelSize: 14
                            font.bold: true
                        }

                        ListView {
                            id: historyView
                            objectName: "zetoneHistoryListView"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 6
                            clip: true
                            model: ZetoneBridge

                            delegate: Rectangle {
                                required property string recordId
                                required property string title
                                required property string genreName
                                required property int tempoBpm
                                required property int totalSyllables
                                required property string status

                                width: historyView.width
                                implicitHeight: 46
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
                                            text: title
                                            textFormat: Text.PlainText
                                            color: "#FFFFFF"
                                            font.pixelSize: 12
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: genreName + " • " + tempoBpm + " BPM • " + totalSyllables + " hece • " + status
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
                                        onClicked: ZetoneBridge.deleteRecord(recordId)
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

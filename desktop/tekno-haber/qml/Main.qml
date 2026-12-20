import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1180
    height: 760
    minimumWidth: 900
    minimumHeight: 580
    title: "Zethropol Tekno Haber"
    color: OrbitTheme.bgBase

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#09132E" }
            GradientStop { position: 0.55; color: OrbitTheme.bgBase }
            GradientStop { position: 1.0; color: "#030712" }
        }
    }

    component ChromeButton: Rectangle {
        id: btn
        property string text: ""
        property bool primary: false
        property bool enabledBtn: true
        signal clicked()

        implicitHeight: 34
        implicitWidth: Math.max(100, btnLabel.implicitWidth + 26)
        radius: 8
        opacity: enabledBtn ? 1.0 : 0.45

        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: primary
                    ? (btnArea.containsMouse ? OrbitTheme.chromeHoverTop : OrbitTheme.chromeTop)
                    : (btnArea.containsMouse ? OrbitTheme.darkChromeHoverTop : OrbitTheme.darkChromeTop)
            }
            GradientStop {
                position: 1.0
                color: primary
                    ? (btnArea.containsMouse ? OrbitTheme.chromeHoverBot : OrbitTheme.chromeBot)
                    : (btnArea.containsMouse ? OrbitTheme.darkChromeHoverBot : OrbitTheme.darkChromeBot)
            }
        }
        border.width: 1
        border.color: primary
            ? (btnArea.containsMouse ? OrbitTheme.accentPrimary : "#FFFFFF")
            : (btnArea.containsMouse ? OrbitTheme.accentPrimary : OrbitTheme.borderStrong)

        Text {
            id: btnLabel
            anchors.centerIn: parent
            text: btn.text
            color: btn.primary ? OrbitTheme.textOnChrome : OrbitTheme.textPrimary
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }

        MouseArea {
            id: btnArea
            anchors.fill: parent
            hoverEnabled: true
            enabled: btn.enabledBtn
            cursorShape: btn.enabledBtn ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: btn.clicked()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 12

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 66
            radius: 12
            color: OrbitTheme.bgSurface
            border.width: 1
            border.color: OrbitTheme.borderStrong

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 18
                spacing: 12

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "ZETHROPOL TEKNO HABER"
                        color: OrbitTheme.accentPrimary
                        font.pixelSize: 18
                        font.weight: Font.Bold
                        font.letterSpacing: 1.3
                    }
                    Text {
                        text: newsModel.statusMessage
                        color: OrbitTheme.textSecondary
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                Repeater {
                    model: ["Tümü", "Yapay Zekâ", "Açık Kaynak", "Güvenlik", "Bilim & Uzay", "Teknoloji"]
                    delegate: Rectangle {
                        required property string modelData
                        readonly property bool active: newsModel.activeCategory === modelData
                        implicitHeight: 30
                        implicitWidth: catLbl.implicitWidth + 18
                        radius: 8
                        color: active ? OrbitTheme.bgSurfaceSecondary : "transparent"
                        border.width: 1
                        border.color: active ? OrbitTheme.accentPrimary : OrbitTheme.borderSubtle

                        Text {
                            id: catLbl
                            anchors.centerIn: parent
                            text: modelData
                            color: active ? OrbitTheme.accentPrimary : OrbitTheme.textSecondary
                            font.pixelSize: 12
                            font.weight: active ? Font.Bold : Font.Normal
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: newsModel.activeCategory = modelData
                        }
                    }
                }

                ChromeButton {
                    text: newsModel.loading ? "Yükleniyor..." : "Yenile"
                    enabledBtn: !newsModel.loading
                    onClicked: newsModel.refresh()
                }
            }
        }

        // Split View: Left News Feed + Right Article Reader
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left Feed
            Rectangle {
                Layout.preferredWidth: 420
                Layout.fillHeight: true
                radius: 12
                color: OrbitTheme.bgSurface
                border.width: 1
                border.color: OrbitTheme.borderSubtle
                clip: true

                ListView {
                    id: feedList
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8
                    model: newsModel
                    clip: true

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        width: feedList.width - 6
                        height: cardCol.implicitHeight + 20
                        radius: 10
                        readonly property bool isSelected: newsModel.selectedId === articleId
                        color: isSelected ? OrbitTheme.bgSurfaceHover : OrbitTheme.bgSurfaceSecondary
                        border.width: 1
                        border.color: isSelected ? OrbitTheme.accentPrimary : OrbitTheme.borderSubtle

                        ColumnLayout {
                            id: cardCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 10
                            spacing: 5

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: sourceName + " • " + category
                                    color: OrbitTheme.accentPrimary
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: publishedText
                                    color: OrbitTheme.textMuted
                                    font.pixelSize: 10
                                }
                            }

                            Text {
                                text: originalTitle
                                color: OrbitTheme.textPrimary
                                font.pixelSize: 13
                                font.weight: Font.Bold
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Text {
                                text: originalSummary
                                color: OrbitTheme.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: newsModel.selectArticleById(articleId)
                        }
                    }
                }
            }

            // Right Article Reader
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: OrbitTheme.bgSurface
                border.width: 1
                border.color: OrbitTheme.borderStrong
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 14
                    visible: newsModel.selectedId.length > 0

                    // Source + Date + Language Choice Bar
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            implicitHeight: 26
                            implicitWidth: srcBadge.implicitWidth + 16
                            radius: 13
                            color: OrbitTheme.cyanGlowSubtle
                            border.width: 1
                            border.color: OrbitTheme.accentPrimary

                            Text {
                                id: srcBadge
                                anchors.centerIn: parent
                                text: newsModel.selectedSource + " (" + newsModel.selectedSourceLang + ")"
                                color: OrbitTheme.accentPrimary
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                        }

                        Text {
                            text: newsModel.selectedCategory + "  •  " + newsModel.selectedDate
                            color: OrbitTheme.textSecondary
                            font.pixelSize: 12
                            Layout.fillWidth: true
                        }
                    }

                    // Language Toggle (Original vs System Language)
                    Rectangle {
                        Layout.fillWidth: true
                        visible: newsModel.canTranslateSelected
                        implicitHeight: 46
                        radius: 10
                        color: OrbitTheme.bgInput
                        border.width: 1
                        border.color: OrbitTheme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 10

                            Text {
                                text: newsModel.translating
                                    ? "Çevriliyor..."
                                    : "Okuma Dili Seçimi:"
                                color: OrbitTheme.textSecondary
                                font.pixelSize: 12
                                Layout.fillWidth: true
                            }

                            ChromeButton {
                                implicitHeight: 30
                                text: "Orijinal (" + newsModel.selectedSourceLang + ")"
                                primary: !newsModel.showTranslated
                                onClicked: newsModel.showTranslated = false
                            }

                            ChromeButton {
                                implicitHeight: 30
                                text: newsModel.systemLanguageLabel + " Çevir"
                                primary: newsModel.showTranslated
                                onClicked: newsModel.showTranslated = true
                            }
                        }
                    }

                    // Article Title
                    Text {
                        text: newsModel.selectedTitle
                        color: OrbitTheme.textPrimary
                        font.pixelSize: 21
                        font.weight: Font.Bold
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: OrbitTheme.borderSubtle
                    }

                    // Article Body
                    ScrollView {
                        id: bodyScroll
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: availableWidth
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        Text {
                            width: bodyScroll.availableWidth
                            text: newsModel.selectedBody
                            color: OrbitTheme.textPrimary
                            font.pixelSize: 14
                            lineHeight: 1.55
                            wrapMode: Text.Wrap
                        }
                    }

                    // Footer: Source URL + Open in Browser
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 54
                        radius: 10
                        color: OrbitTheme.bgInput
                        border.width: 1
                        border.color: OrbitTheme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            spacing: 12

                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Text {
                                    text: "Orijinal Kaynak Bağlantısı"
                                    color: OrbitTheme.textMuted
                                    font.pixelSize: 10
                                }
                                Text {
                                    text: newsModel.selectedUrl
                                    color: OrbitTheme.textSecondary
                                    font.pixelSize: 11
                                    font.family: "monospace"
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                            }

                            ChromeButton {
                                text: "Kaynağa Git (Tarayıcıda Aç)"
                                primary: true
                                onClicked: newsModel.openSelectedInBrowser()
                            }
                        }
                    }
                }

                Text {
                    anchors.centerIn: parent
                    visible: newsModel.selectedId.length === 0
                    text: "Okumak için soldaki listeden bir teknoloji haberi seçin."
                    color: OrbitTheme.textMuted
                    font.pixelSize: 14
                }
            }
        }
    }
}

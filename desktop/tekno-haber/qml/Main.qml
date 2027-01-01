import QtQuick
import QtQuick.Controls
import QtQuick.Effects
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

    Binding {
        target: OrbitTheme
        property: "themeIndex"
        value: newsModel.themeIndex
    }

    Shortcut {
        sequence: "F5"
        onActivated: if (!newsModel.loading) newsModel.refresh()
    }
    Shortcut {
        sequence: "Ctrl+R"
        onActivated: if (!newsModel.loading) newsModel.refresh()
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: OrbitTheme.bgGradTop }
            GradientStop { position: 0.55; color: OrbitTheme.bgBase }
            GradientStop { position: 1.0; color: OrbitTheme.bgGradBot }
        }
    }

    component ChromeButton: Rectangle {
        id: btn
        property string text: ""
        property bool primary: false
        property bool enabledBtn: true
        signal clicked()

        implicitHeight: 34
        implicitWidth: Math.max(96, btnLabel.implicitWidth + 24)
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
            ? (btnArea.containsMouse ? OrbitTheme.accentPrimary : OrbitTheme.btnPrimaryBorder)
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

        // 2-Row Header (overflow-safe at minimumWidth 900)
        Rectangle {
            id: headerCard
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 22
            radius: 12
            color: OrbitTheme.bgSurface
            border.width: 1
            border.color: OrbitTheme.borderStrong

            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.7
                shadowVerticalOffset: 4
                shadowColor: OrbitTheme.shadowColor
            }

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 18
                anchors.topMargin: 11
                anchors.bottomMargin: 11
                spacing: 10

                // Row 1: Title + Status + Theme Selector + Refresh
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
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
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ComboBox {
                        id: themeCombo
                        objectName: "themeCombo"
                        model: OrbitTheme.themeNames
                        currentIndex: newsModel.themeIndex
                        implicitWidth: 140
                        implicitHeight: 34
                        onActivated: function(idx) {
                            newsModel.themeIndex = idx
                        }
                        background: Rectangle {
                            radius: 8
                            color: OrbitTheme.bgSurfaceSecondary
                            border.width: 1
                            border.color: themeCombo.hovered ? OrbitTheme.accentPrimary : OrbitTheme.borderStrong
                        }
                        contentItem: Text {
                            leftPadding: 10
                            rightPadding: 24
                            text: themeCombo.displayText
                            color: OrbitTheme.textPrimary
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                    }

                    ChromeButton {
                        text: newsModel.loading ? "Yükleniyor..." : "Yenile"
                        enabledBtn: !newsModel.loading
                        onClicked: newsModel.refresh()
                    }
                }

                // Row 2: Category chips (Flow prevents overflow)
                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    Repeater {
                        model: ["Tümü", "Yapay Zekâ", "Açık Kaynak", "Güvenlik", "Bilim & Uzay", "Teknoloji"]
                        delegate: Rectangle {
                            required property string modelData
                            readonly property bool active: newsModel.activeCategory === modelData
                            implicitHeight: 28
                            implicitWidth: catLbl.implicitWidth + 18
                            radius: 8
                            color: active ? OrbitTheme.cyanGlowSubtle : "transparent"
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
                id: feedPanel
                Layout.preferredWidth: 400
                Layout.fillHeight: true
                radius: 12
                color: OrbitTheme.bgSurface
                border.width: 1
                border.color: OrbitTheme.borderSubtle

                layer.enabled: true
                layer.effect: MultiEffect {
                    shadowEnabled: true
                    shadowBlur: 0.7
                    shadowVerticalOffset: 4
                    shadowColor: OrbitTheme.shadowColor
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 10
                    spacing: 8

                    // Live Search Bar
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 36
                        radius: 8
                        color: OrbitTheme.bgInput
                        border.width: 1
                        border.color: searchField.activeFocus ? OrbitTheme.accentPrimary : OrbitTheme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 8
                            spacing: 6

                            TextField {
                                id: searchField
                                Layout.fillWidth: true
                                placeholderText: "Haber, kaynak veya konu ara..."
                                placeholderTextColor: OrbitTheme.textMuted
                                color: OrbitTheme.textPrimary
                                font.pixelSize: 12
                                background: null
                                onTextChanged: newsModel.searchQuery = text
                            }

                            Text {
                                visible: searchField.text.length > 0
                                text: "×"
                                color: OrbitTheme.textSecondary
                                font.pixelSize: 16
                                font.bold: true
                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: searchField.text = ""
                                }
                            }
                        }
                    }

                    ListView {
                        id: feedList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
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

                        Text {
                            anchors.centerIn: parent
                            visible: feedList.count === 0
                            width: parent.width - 24
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            text: searchField.text.length > 0
                                ? "Aramanızla eşleşen haber bulunamadı."
                                : (newsModel.loading ? "Haberler yükleniyor..." : "Henüz haber yok. Yenile butonuna tıklayın.")
                            color: OrbitTheme.textMuted
                            font.pixelSize: 12
                        }
                    }
                }
            }

            // Right Article Reader
            Rectangle {
                id: readerPanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: OrbitTheme.bgSurface
                border.width: 1
                border.color: OrbitTheme.borderStrong

                layer.enabled: true
                layer.effect: MultiEffect {
                    shadowEnabled: true
                    shadowBlur: 0.7
                    shadowVerticalOffset: 4
                    shadowColor: OrbitTheme.shadowColor
                }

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
                            elide: Text.ElideRight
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

                    // Footer: Source URL + Copy + Open in Browser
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
                            spacing: 10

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
                                text: "Kopyala"
                                implicitWidth: 84
                                onClicked: newsModel.copySelectedUrl()
                            }

                            ChromeButton {
                                text: "Kaynağa Git"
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

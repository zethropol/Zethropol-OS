import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    objectName: "scentLabMainWindow"
    width: 1180
    height: 780
    minimumWidth: 940
    minimumHeight: 640
    visible: true
    title: "Zethropol ScentLab — Parfüm Keşif, Koku DNA ve Davet Stilisti"

    Settings {
        id: uiSettings
        category: "Appearance"
        property string themeName: "Neon Navy"
    }

    readonly property var themes: ({
        "Neon Navy": {
            gradTop: "#070C18", gradMid: "#0B1326", gradBot: "#070D1B",
            bgBase: "#070C18", bgCard: "#0E172A", bgInput: "#101D38",
            borderSubtle: "#1F3256", accentPrimary: "#38BDF8", accentSecondary: "#7DD3FC",
            textPrimary: "#F0F4FF", textMuted: "#94A3B8", shadowColor: "#5938BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgBase: "#140E08", bgCard: "#231910", bgInput: "#2B1F14",
            borderSubtle: "#4A3522", accentPrimary: "#F59E0B", accentSecondary: "#FBBF24",
            textPrimary: "#FEF3C7", textMuted: "#D6B892", shadowColor: "#59F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgBase: "#2C3440", bgCard: "#36404E", bgInput: "#252C36",
            borderSubtle: "#485466", accentPrimary: "#5BA8B8", accentSecondary: "#6FB8C7",
            textPrimary: "#E2E7EE", textMuted: "#A5B2C4", shadowColor: "#595BA8B8"
        }
    })
    readonly property var activeTheme: themes[uiSettings.themeName] || themes["Neon Navy"]

    readonly property color bgBase: activeTheme.bgBase
    readonly property color bgCard: activeTheme.bgCard
    readonly property color bgInput: activeTheme.bgInput
    readonly property color borderSubtle: activeTheme.borderSubtle
    readonly property color accentPrimary: activeTheme.accentPrimary
    readonly property color accentSecondary: activeTheme.accentSecondary
    readonly property color textPrimary: activeTheme.textPrimary
    readonly property color textMuted: activeTheme.textMuted
    readonly property color shadowColor: activeTheme.shadowColor
    readonly property color successColor: "#10B981"

    color: bgBase
    property int currentTab: 0
    property string pendingDeleteKind: ""
    property string pendingDeleteId: ""
    property string pendingDeleteTitle: ""

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.activeTheme.gradTop }
            GradientStop { position: 0.5; color: root.activeTheme.gradMid }
            GradientStop { position: 1.0; color: root.activeTheme.gradBot }
        }
    }

    Dialog {
        id: confirmDeleteDialog
        modal: true
        anchors.centerIn: parent
        width: 400
        title: "Silme Onayı"
        standardButtons: Dialog.Yes | Dialog.No
        Text {
            width: parent.width
            text: "\"" + root.pendingDeleteTitle + "\" kaydını silmek istediğinize emin misiniz?"
            color: root.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.pendingDeleteKind === "perfume") ScentLab.deletePerfume(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "test") ScentLab.deleteTestItem(root.pendingDeleteId)
            root.pendingDeleteKind = ""; root.pendingDeleteId = ""; root.pendingDeleteTitle = ""
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 66
            radius: 12
            color: root.bgCard
            border.color: root.borderSubtle
            border.width: 1
            layer.enabled: true
            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-scent-lab.png"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }

                ColumnLayout {
                    spacing: 2
                    Layout.fillWidth: true
                    RowLayout {
                        spacing: 8
                        Text {
                            text: "Zethropol ScentLab — Koku DNA & Davet Stilisti"
                            color: root.textPrimary
                            font.pixelSize: 17
                            font.bold: true
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Rectangle {
                            radius: 6
                            color: root.bgInput
                            border.width: 1
                            border.color: root.borderSubtle
                            implicitWidth: slVerLbl.implicitWidth + 12
                            implicitHeight: 20
                            Text { id: slVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accentPrimary; font.pixelSize: 10; font.bold: true }
                        }
                    }
                    Text {
                        text: "Favori Aileler: " + (ScentLab.scentDna.topFamilies || "—")
                              + "  •  Koleksiyon: " + (ScentLab.scentDna.collectionCount || 0)
                              + "  •  Kullanım: " + (ScentLab.scentDna.totalWears || 0) + " kez"
                        color: root.accentPrimary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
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

                Text {
                    text: "Kara Liste: " + (ScentLab.scentDna.blacklistCount || 0) + " nota"
                    color: root.textMuted
                    font.pixelSize: 12
                }
            }
        }

        // Navigation Tabs
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [
                    "Davet & Giyim Stilisti",
                    "Koleksiyonum",
                    "Akıllı Keşif",
                    "Koku DNA'm",
                    "Denenecekler (Decant)",
                    "Rehber & Yedek"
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

            // ================= TAB 0: OCCASION & DRESS-CODE STYLIST =================
            ColumnLayout {
                id: stylistTabColumn
                objectName: "stylistTabColumn"
                spacing: 12

                // Selector Bar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 106
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Katılacağın Ortam, Giyim Tarzı ve Mevsimi Seç — Önerini Anında Rütuşlayalım"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            ComboBox { id: occCombo; model: ScentLab.occasions; Layout.fillWidth: true }
                            ComboBox { id: dressCombo; model: ScentLab.dressCodes; Layout.fillWidth: true }
                            ComboBox { id: occSeasonCombo; model: ScentLab.seasons; Layout.preferredWidth: 165 }
                            ComboBox { id: impactCombo; model: ScentLab.desiredImpacts; Layout.fillWidth: true }
                        }
                    }
                }

                // Live Stylist Result Cards (Own Collection First + Tailored Discovery)
                RowLayout {
                    id: stylistResultRow
                    readonly property var rec: ScentLab.recommendForOccasion(occCombo.currentText, dressCombo.currentText, occSeasonCombo.currentText, impactCombo.currentText)
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 12

                    // Card 1: Best Match from User's Own Collection
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.fillHeight: true
                        radius: 10
                        color: root.bgCard
                        border.color: root.successColor
                        border.width: 1
                        layer.enabled: true
                        layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            Text { text: "1. KENDİ KOLEKSİYONUNDAN EN İYİ SEÇİM"; color: root.successColor; font.pixelSize: 12; font.bold: true }
                            Text {
                                text: stylistResultRow.rec.ownMatch && stylistResultRow.rec.ownMatch.name
                                      ? (stylistResultRow.rec.ownMatch.name + " — " + stylistResultRow.rec.ownMatch.brand)
                                      : "Koleksiyonunuzda henüz parfüm yok"
                                color: root.textPrimary
                                font.pixelSize: 20
                                font.bold: true
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                visible: stylistResultRow.rec.ownMatch && stylistResultRow.rec.ownMatch.matchPct > 0
                                text: "Ortam & Giyim Uyumu: %" + (stylistResultRow.rec.ownMatch.matchPct || 0) + "  ·  Aile: " + (stylistResultRow.rec.ownMatch.family || "")
                                color: root.accentSecondary
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Text {
                                visible: stylistResultRow.rec.ownMatch && stylistResultRow.rec.ownMatch.notesSummary
                                text: "Notalar: " + (stylistResultRow.rec.ownMatch.notesSummary || "")
                                color: root.textMuted
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: ownSprayTxt.implicitHeight + 18
                                radius: 8
                                color: root.bgInput
                                border.color: root.successColor
                                border.width: 1
                                Text {
                                    id: ownSprayTxt
                                    anchors.fill: parent
                                    anchors.margins: 9
                                    text: "✦ Uygulama & Fıs Rütuşu: " + (stylistResultRow.rec.ownMatch.sprayAdvice || "Koleksiyona parfüm ekledikçe ortam bazlı rütuş önerisi açılır.")
                                    color: "#A7F3D0"
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                            }
                            Item { Layout.fillHeight: true }
                        }
                    }

                    // Card 2: Tailored Discovery Match for this Occasion + Dress Code
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.fillHeight: true
                        radius: 10
                        color: root.bgCard
                        border.color: root.accentPrimary
                        border.width: 1
                        layer.enabled: true
                        layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            Text { text: "2. BU ORTAM & GİYİM İÇİN KEŞİF ÖNERİSİ (KARA LİSTE HARİÇ)"; color: root.accentPrimary; font.pixelSize: 12; font.bold: true }
                            Text {
                                text: stylistResultRow.rec.discoveryMatch && stylistResultRow.rec.discoveryMatch.name
                                      ? (stylistResultRow.rec.discoveryMatch.name + " — " + stylistResultRow.rec.discoveryMatch.brand)
                                      : "Kara liste filtrelerine uyan keşif bulunamadı"
                                color: root.textPrimary
                                font.pixelSize: 20
                                font.bold: true
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                visible: stylistResultRow.rec.discoveryMatch && stylistResultRow.rec.discoveryMatch.matchPct > 0
                                text: "Eşleşme: %" + (stylistResultRow.rec.discoveryMatch.matchPct || 0)
                                      + "  ·  " + (stylistResultRow.rec.discoveryMatch.concentration || "")
                                      + "  ·  " + (stylistResultRow.rec.discoveryMatch.longevityHours || 0) + " sa"
                                      + "  ·  " + (stylistResultRow.rec.discoveryMatch.priceTier || "")
                                color: root.accentPrimary
                                font.pixelSize: 13
                                font.bold: true
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: stylistResultRow.rec.discoveryMatch.pyramid || ""
                                color: root.textMuted
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "Neden Uygun?: " + (stylistResultRow.rec.discoveryMatch.reason || "")
                                color: root.accentSecondary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: discSprayTxt.implicitHeight + 18
                                radius: 8
                                color: root.bgInput
                                border.color: root.accentPrimary
                                border.width: 1
                                Text {
                                    id: discSprayTxt
                                    anchors.fill: parent
                                    anchors.margins: 9
                                    text: "✦ Uygulama Rütuşu: " + (stylistResultRow.rec.discoveryMatch.sprayAdvice || "")
                                    color: "#FDE68A"
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                }
                            }
                            Item { Layout.fillHeight: true }
                            Button {
                                text: "+ Önce Denenecekler (Decant) Listesine Ekle"
                                highlighted: true
                                Layout.fillWidth: true
                                enabled: stylistResultRow.rec.discoveryMatch && stylistResultRow.rec.discoveryMatch.name
                                onClicked: ScentLab.addToTestList(
                                    stylistResultRow.rec.discoveryMatch.name,
                                    stylistResultRow.rec.discoveryMatch.brand,
                                    occCombo.currentText + " / " + dressCombo.currentText)
                            }
                        }
                    }
                }
            }

            // ================= TAB 1: MY FRAGRANCE WARDROBE =================
            RowLayout {
                spacing: 12

                // Add Perfume Form
                Rectangle {
                    Layout.preferredWidth: 370
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                    ScrollView {
                        id: addPfScroll
                        anchors.fill: parent
                        anchors.margins: 12
                        clip: true
                        contentWidth: availableWidth
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        ColumnLayout {
                            width: Math.max(0, addPfScroll.availableWidth - 8)
                            spacing: 7
                            Text { text: "Koleksiyona Parfüm Ekle"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                            TextField { id: pfName; placeholderText: "Parfüm adı (ör. Terre d'Hermès)"; Layout.fillWidth: true }
                            TextField { id: pfBrand; placeholderText: "Marka (ör. Hermès)"; Layout.fillWidth: true }
                            RowLayout {
                                Layout.fillWidth: true
                                ComboBox { id: pfConc; model: ScentLab.concentrations; currentIndex: 2; Layout.preferredWidth: 96 }
                                ComboBox { id: pfFam; model: ScentLab.scentFamilies; Layout.fillWidth: true }
                            }
                            TextField { id: pfTop; placeholderText: "Üst notalar (ör. Bergamot, Greyfurt)"; Layout.fillWidth: true }
                            TextField { id: pfHeart; placeholderText: "Kalp notaları (ör. İris, Lavanta, Gül)"; Layout.fillWidth: true }
                            TextField { id: pfBase; placeholderText: "Dip notalar (ör. Sedir, Amber, Vetiver)"; Layout.fillWidth: true }
                            RowLayout {
                                Layout.fillWidth: true
                                ComboBox { id: pfSeason; model: ScentLab.seasons; Layout.fillWidth: true }
                                ComboBox { id: pfSillage; model: ScentLab.sillageLevels; currentIndex: 1; Layout.preferredWidth: 100 }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Kalıcılık:"; color: root.textMuted; font.pixelSize: 11 }
                                SpinBox { id: pfLong; from: 1; to: 18; value: 8; Layout.preferredWidth: 88 }
                                Text { text: "sa  Puan:"; color: root.textMuted; font.pixelSize: 11 }
                                TextField { id: pfRating; text: "8.5"; Layout.preferredWidth: 56 }
                            }
                            ComboBox { id: pfPrice; model: ["Ekonomik", "Orta / Designer", "Niş / Lüks"]; currentIndex: 1; Layout.fillWidth: true }
                            TextField { id: pfNotes; placeholderText: "Kişisel notlar"; Layout.fillWidth: true }
                            Button {
                                text: "+ Koleksiyona Kaydet"
                                highlighted: true
                                Layout.fillWidth: true
                                onClicked: {
                                    if (ScentLab.addPerfume(pfName.text, pfBrand.text, pfConc.currentText, pfFam.currentText,
                                                            pfTop.text, pfHeart.text, pfBase.text, pfSeason.currentText,
                                                            pfLong.value, pfSillage.currentText, pfPrice.currentText,
                                                            parseFloat(pfRating.text.replace(",", ".")) || 8.0, pfNotes.text).length > 0) {
                                        pfName.text = ""; pfBrand.text = ""; pfTop.text = ""; pfHeart.text = ""; pfBase.text = ""; pfNotes.text = ""
                                    }
                                }
                            }
                        }
                    }
                }

                // Collection List
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Parfüm Koleksiyonum (" + ScentLab.collection.length + ")"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: ScentLab.collection
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 86
                                radius: 8
                                color: root.bgInput
                                border.color: root.borderSubtle
                                border.width: 1
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text { text: modelData.name + " — " + modelData.brand + " (" + modelData.concentration + ")"; color: root.accentPrimary; font.pixelSize: 14; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text { text: modelData.family + " · " + modelData.season + " · " + modelData.longevityHours + " sa · " + modelData.sillage + " · Puan: " + Number(modelData.rating).toFixed(1) + "/10"; color: root.textPrimary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text { text: "Üst: " + modelData.topNotes + " | Dip: " + modelData.baseNotes + " · Kullanım: " + modelData.wearCount + " kez"; color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button { text: "✦ Bugün Sıktım"; highlighted: true; onClicked: ScentLab.wearToday(modelData.id) }
                                    Button {
                                        text: "Sil"
                                        onClicked: {
                                            root.pendingDeleteKind = "perfume"
                                            root.pendingDeleteId = modelData.id
                                            root.pendingDeleteTitle = modelData.name || "Parfüm"
                                            confirmDeleteDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 2: ANTI-SPAM SMART DISCOVERY =================
            Rectangle {
                radius: 10
                color: root.bgCard
                border.color: root.borderSubtle
                border.width: 1
                layer.enabled: true
                layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10
                    Text { text: "Koku DNA'na Göre Özenle Seçilmiş Keşifler (Top 8 · Kara Liste Hariç)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 8
                        model: ScentLab.discoveryRecommendations
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width
                            height: 88
                            radius: 8
                            color: root.bgInput
                            border.color: root.borderSubtle
                            border.width: 1
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 10
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    RowLayout {
                                        Text { text: "%" + modelData.matchPct; color: root.successColor; font.pixelSize: 14; font.bold: true }
                                        Text { text: modelData.name + " — " + modelData.brand + " (" + modelData.concentration + ")"; color: root.accentPrimary; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                                        Text { text: modelData.priceTier + " · " + modelData.longevityHours + " sa"; color: root.textMuted; font.pixelSize: 11 }
                                    }
                                    Text { text: "Üst: " + modelData.topNotes + " | Kalp: " + modelData.heartNotes + " | Dip: " + modelData.baseNotes; color: root.textPrimary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: "Neden?: " + modelData.reason; color: root.accentSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                }
                                Button {
                                    text: "+ Dene (Decant)"
                                    highlighted: true
                                    onClicked: ScentLab.addToTestList(modelData.name, modelData.brand, modelData.reason)
                                }
                                Button {
                                    text: "+ Koleksiyona"
                                    onClicked: ScentLab.addPerfume(modelData.name, modelData.brand, modelData.concentration, modelData.family,
                                                                   modelData.topNotes, modelData.heartNotes, modelData.baseNotes, modelData.season,
                                                                   modelData.longevityHours, modelData.sillage, modelData.priceTier, 8.5, "Keşiften eklendi")
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 3: LEARNED SCENT DNA & PREFERENCES =================
            ColumnLayout {
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 145
                    radius: 10
                    color: root.bgCard
                    border.color: root.accentPrimary
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 6
                        Text { text: "Zamanla Öğrenilen Koku DNA'm"; color: root.accentPrimary; font.pixelSize: 15; font.bold: true }
                        Text { text: "En Sevdiğin Koku Aileleri: " + (ScentLab.scentDna.topFamilies || "—"); color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                        Text { text: "En Çok Tekrarlanan Favori Notalar: " + (ScentLab.scentDna.topNotes || "—"); color: root.accentSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        Text { text: "Koleksiyon Ortalama Kalıcılık: " + (ScentLab.scentDna.avgLongevity || "0") + " saat  ·  Toplam Kullanım: " + (ScentLab.scentDna.totalWears || 0) + " kez"; color: root.textMuted; font.pixelSize: 12 }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 220
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10
                        Text { text: "Keşif Filtreleri & Beğenmediğin Notalar (Kara Liste)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        GridLayout {
                            columns: 2
                            columnSpacing: 12
                            rowSpacing: 8
                            Layout.fillWidth: true

                            Text { text: "Kara Liste (Virgülle ayır):"; color: root.textMuted }
                            TextField {
                                text: ScentLab.dislikedNotes
                                placeholderText: "ör. vanilya, ud, lavanta, şeker (bu notaları içeren öneriler gizlenir)"
                                Layout.fillWidth: true
                                onEditingFinished: ScentLab.dislikedNotes = text
                            }

                            Text { text: "Tercih Edilen Mevsim:"; color: root.textMuted }
                            ComboBox { model: ScentLab.seasons; currentIndex: Math.max(0, model.indexOf(ScentLab.preferredSeason)); Layout.fillWidth: true; onActivated: ScentLab.preferredSeason = currentText }

                            Text { text: "Bütçe Segmenti:"; color: root.textMuted }
                            ComboBox { model: ScentLab.priceTiers; currentIndex: Math.max(0, model.indexOf(ScentLab.budgetTier)); Layout.fillWidth: true; onActivated: ScentLab.budgetTier = currentText }

                            Text { text: "Minimum Kalıcılık (Saat):"; color: root.textMuted }
                            SpinBox { from: 2; to: 12; value: ScentLab.minLongevityHours; onValueModified: ScentLab.minLongevityHours = value }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            // ================= TAB 4: DECANT / TEST LIST =================
            Rectangle {
                radius: 10
                color: root.bgCard
                border.color: root.borderSubtle
                border.width: 1
                layer.enabled: true
                layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10
                    Text { text: "Önce Denenecekler / Decant Listesi (" + ScentLab.testList.length + ")"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextField { id: tstName; placeholderText: "Denenmek istenen parfüm"; Layout.fillWidth: true }
                        TextField { id: tstBrand; placeholderText: "Marka"; Layout.preferredWidth: 160 }
                        TextField { id: tstReason; placeholderText: "Not (ör. kışlık davet için)"; Layout.fillWidth: true }
                        Button {
                            text: "+ Listeye Ekle"
                            highlighted: true
                            onClicked: { if (ScentLab.addToTestList(tstName.text, tstBrand.text, tstReason.text)) { tstName.text = ""; tstBrand.text = ""; tstReason.text = "" } }
                        }
                    }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: ScentLab.testList
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width
                            height: 44
                            radius: 8
                            color: root.bgInput
                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                CheckBox { checked: modelData.tested; onClicked: ScentLab.toggleTestItem(modelData.id) }
                                Text { text: modelData.name + " (" + modelData.brand + ")"; color: modelData.tested ? root.textMuted : root.accentPrimary; font.strikeout: modelData.tested; font.pixelSize: 13; font.bold: true; Layout.preferredWidth: 240; elide: Text.ElideRight }
                                Text { text: modelData.reason; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                Button {
                                    text: "×"
                                    Layout.preferredWidth: 30
                                    onClicked: {
                                        root.pendingDeleteKind = "test"
                                        root.pendingDeleteId = modelData.id
                                        root.pendingDeleteTitle = modelData.name || "Test Öğesi"
                                        confirmDeleteDialog.open()
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 5: SCENT GUIDE & BACKUP =================
            ColumnLayout {
                spacing: 12

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: ScentLab.scentGuide
                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width
                        implicitHeight: sgCol.implicitHeight + 18
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1
                        layer.enabled: true
                        layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                        ColumnLayout {
                            id: sgCol
                            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                            anchors.margins: 10
                            spacing: 4
                            RowLayout {
                                Text { text: modelData.title; color: root.accentPrimary; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                Text { text: modelData.badge; color: root.accentSecondary; font.pixelSize: 11 }
                            }
                            Text { text: modelData.body; color: root.textPrimary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 112
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: slHtmlPath; text: ScentLab.defaultExportDirectory() + "/scentlab-koleksiyon.html"; Layout.fillWidth: true }
                            Button { text: "HTML Koleksiyon Özeti"; highlighted: true; onClicked: ScentLab.exportCollectionHtml(slHtmlPath.text) }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: slBakPath; text: ScentLab.defaultExportDirectory() + "/scentlab-yedek.zsl-backup"; Layout.fillWidth: true }
                            Button { text: "Yedek Al"; onClicked: ScentLab.exportBackupJson(slBakPath.text) }
                            Button { text: "Geri Yükle"; onClicked: ScentLab.importBackupJson(slBakPath.text) }
                        }
                    }
                }
            }
        }

        // Footer
        Text {
            text: ScentLab.statusMessage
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
        color: root.bgBase
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                id: splashLogo
                source: "qrc:/icons/zethropol-scent-lab.png"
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
                text: "Zethropol ScentLab"
                color: "#F0F4FF"
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Koku DNA'sı · Davet & Giyim Stilisti · Parfüm Keşif Stüdyosu"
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

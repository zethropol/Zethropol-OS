import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "coffeeLabMainWindow"
    width: 1180
    height: 790
    minimumWidth: 940
    minimumHeight: 650
    visible: true
    title: "Zethropol CoffeeLab v0.2.0 — Kahve Hazırlama ve Keşif Stüdyosu"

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
    readonly property color successColor: "#10B981"
    readonly property color warningColor: "#F59E0B"
    readonly property color dangerColor: "#EF4444"

    component CoffeeButton : Button {
        id: cBtn
        hoverEnabled: true
        implicitHeight: 34
        leftPadding: 12
        rightPadding: 12
        contentItem: Text {
            text: cBtn.text
            color: cBtn.highlighted ? root.bgBase : root.textPrimary
            font.pixelSize: 12
            font.bold: cBtn.highlighted
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Item {
            Rectangle {
                id: cBtnBg
                anchors.fill: parent
                radius: 8
                color: cBtn.highlighted
                    ? (cBtn.hovered ? root.accentSecondary : root.accentPrimary)
                    : (cBtn.hovered ? Qt.lighter(root.bgInput, 1.18) : root.bgCard)
                border.width: 1
                border.color: cBtn.highlighted ? root.accentPrimary : root.borderSubtle
            }
            MultiEffect {
                visible: cBtn.highlighted
                source: cBtnBg
                anchors.fill: cBtnBg
                z: -1
                shadowEnabled: true
                shadowColor: root.neonShadow
                shadowBlur: 0.65
                shadowVerticalOffset: 3
            }
        }
    }

    component CoffeeComboBox : ComboBox {
        id: cCombo
        implicitHeight: 34
        contentItem: Text {
            leftPadding: 10
            rightPadding: cCombo.indicator.width + 8
            text: cCombo.displayText
            color: root.textPrimary
            font.pixelSize: 12
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 8
            color: root.bgInput
            border.width: 1
            border.color: cCombo.activeFocus || cCombo.hovered ? root.accentPrimary : root.borderSubtle
        }
    }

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
        background: Rectangle {
            radius: 12
            color: root.bgCard
            border.width: 1
            border.color: root.borderSubtle
        }
        onAccepted: {
            if (root.pendingDeleteKind === "brew") CoffeeLab.deleteBrew(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "bean") CoffeeLab.deleteBean(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "cafe") CoffeeLab.deleteFavoriteCafe(root.pendingDeleteId)
        }
        Label {
            text: "\"" + root.pendingDeleteLabel + "\" kaydını silmek istediğinize emin misiniz?"
            color: root.textPrimary
            wrapMode: Text.WordWrap
        }
    }

    FileDialog {
        id: journalFileDialog
        title: "HTML Günlük Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["HTML (*.html)"]
        onAccepted: journalPath.text = root.fileUrlToLocalPath(selectedFile)
    }

    FileDialog {
        id: backupSaveDialog
        title: "CoffeeLab Yedek Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CoffeeLab Yedek (*.zcl-backup *.json)"]
        onAccepted: backupPath.text = root.fileUrlToLocalPath(selectedFile)
    }

    FileDialog {
        id: backupOpenDialog
        title: "CoffeeLab Yedek Seç"
        fileMode: FileDialog.OpenFile
        nameFilters: ["CoffeeLab Yedek (*.zcl-backup *.json)"]
        onAccepted: backupPath.text = root.fileUrlToLocalPath(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header with v0.2.0 Neon Drop-Shadow & Persistent Theme Selector
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 66

            Rectangle {
                id: headerBg
                anchors.fill: parent
                radius: 12
                color: root.bgCard
                border.color: root.borderSubtle
                border.width: 1
            }

            MultiEffect {
                source: headerBg
                anchors.fill: headerBg
                z: -1
                shadowEnabled: true
                shadowColor: root.neonShadow
                shadowBlur: 0.72
                shadowVerticalOffset: 4
                shadowHorizontalOffset: 0
            }

            RowLayout {
                anchors.fill: headerBg
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-coffee-lab.png"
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
                        text: "Zethropol CoffeeLab · " + (CoffeeLab.activeBean.name || "Çekirdek Seçin")
                        color: root.textPrimary
                        font.pixelSize: 17
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: (CoffeeLab.activeBean.origin || "—")
                              + "  •  " + (CoffeeLab.activeBean.roastLevel || "—")
                              + "  •  " + (CoffeeLab.activeBean.freshness || "—")
                              + "  •  Kalan: " + Number(CoffeeLab.activeBean.gramsRemaining || 0).toFixed(0) + " g"
                        color: root.accentPrimary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Text {
                    text: "Demlemeler: " + (CoffeeLab.labStats.brewCount || 0) + " · Ort: " + (CoffeeLab.labStats.avgScore || "0.0") + "/10"
                    color: root.textMuted
                    font.pixelSize: 12
                }

                CoffeeComboBox {
                    id: themeSelectorCombo
                    Layout.preferredWidth: 132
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
                    "Demleme Stüdyosu",
                    "Çekirdeklerim",
                    "Karşılaştır (A/B)",
                    "Ne İçsem? & Mekanlar",
                    "Kahve Rehberi",
                    "Günlük & Yedek"
                ]
                delegate: CoffeeButton {
                    required property int index
                    required property string modelData
                    text: modelData
                    Layout.fillWidth: true
                    highlighted: root.currentTab === index
                    onClicked: root.currentTab = index
                }
            }
        }

        // Main Stack
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentTab

            // ================= TAB 0: BREW STUDIO & DIAL-IN =================
            ScrollView {
                id: brewStudioScroll
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    id: brewStudioColumn
                    objectName: "brewStudioColumn"
                    width: Math.max(0, brewStudioScroll.availableWidth - 8)
                    spacing: 12

                    // Live Blooming & Pour Timer Card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 92
                        radius: 10
                        color: root.bgCard
                        border.color: CoffeeLab.brewTimerRunning ? root.accentPrimary : root.borderSubtle
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 14

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                Text { text: "Canlı Demleme & Blooming Kronometresi"; color: root.textMuted; font.pixelSize: 11 }
                                Text { text: CoffeeLab.brewTimerText; color: root.accentPrimary; font.pixelSize: 26; font.bold: true }
                                Text { text: CoffeeLab.brewPhaseLabel; color: root.textPrimary; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                            }

                            Button {
                                text: CoffeeLab.brewTimerRunning ? "Durdur & Süreyi Al" : "▶ Başlat"
                                highlighted: true
                                onClicked: {
                                    if (CoffeeLab.brewTimerRunning) {
                                        var secs = CoffeeLab.stopBrewTimer()
                                        if (secs > 0) brewDurSpin.value = secs
                                    } else {
                                        CoffeeLab.startBrewTimer()
                                    }
                                }
                            }
                            Button {
                                text: "Sıfırla"
                                onClicked: CoffeeLab.resetBrewTimer()
                            }
                        }
                    }

                    // Parameters & Sensory Form
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: formCol.implicitHeight + 24
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1

                        ColumnLayout {
                            id: formCol
                            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Yeni Demleme Denemesi Kaydet"; color: root.textPrimary; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                                Text {
                                    readonly property var rMap: CoffeeLab.calculateBrewRatio(parseFloat(brewDoseField.text) || 15, parseFloat(brewWaterField.text) || 240)
                                    text: "Canlı Oran: " + rMap.label
                                    color: root.accentPrimary
                                    font.pixelSize: 13
                                    font.bold: true
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                ComboBox { id: brewMethodCombo; model: CoffeeLab.brewMethods; Layout.preferredWidth: 150 }
                                TextField { id: brewDoseField; text: "15"; placeholderText: "Kahve (g)"; Layout.preferredWidth: 80 }
                                Text { text: "g"; color: root.textMuted }
                                TextField { id: brewWaterField; text: "240"; placeholderText: "Su (ml)"; Layout.preferredWidth: 85 }
                                Text { text: "ml"; color: root.textMuted }
                                TextField { id: brewTempField; text: "93"; placeholderText: "°C"; Layout.preferredWidth: 70 }
                                Text { text: "°C"; color: root.textMuted }
                                TextField { id: brewGrindField; text: "22 klik (Orta-İnce)"; placeholderText: "Öğütme / Klik"; Layout.fillWidth: true }
                                SpinBox { id: brewDurSpin; from: 10; to: 3600; stepSize: 5; value: 165 }
                                Text { text: "sn"; color: root.textMuted }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                ComboBox { id: brewVerdictCombo; model: CoffeeLab.extractionVerdicts; Layout.preferredWidth: 250 }
                                Text { text: "Asidite"; color: root.textMuted; font.pixelSize: 11 }
                                SpinBox { id: sAcidity; from: 1; to: 5; value: 4; Layout.preferredWidth: 76 }
                                Text { text: "Tatlılık"; color: root.textMuted; font.pixelSize: 11 }
                                SpinBox { id: sSweet; from: 1; to: 5; value: 4; Layout.preferredWidth: 76 }
                                Text { text: "Gövde"; color: root.textMuted; font.pixelSize: 11 }
                                SpinBox { id: sBody; from: 1; to: 5; value: 3; Layout.preferredWidth: 76 }
                                Text { text: "Denge"; color: root.textMuted; font.pixelSize: 11 }
                                SpinBox { id: sBal; from: 1; to: 5; value: 4; Layout.preferredWidth: 72 }
                                Text { text: "Bitiş"; color: root.textMuted; font.pixelSize: 11 }
                                SpinBox { id: sAftertaste; from: 1; to: 5; value: 4; Layout.preferredWidth: 72 }
                                Text { text: "Skor/10"; color: root.textMuted; font.pixelSize: 11 }
                                TextField { id: brewScoreField; text: "8.5"; Layout.preferredWidth: 56 }
                            }

                            // Live Dial-In Advice Strip
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: adviceTxt.implicitHeight + 12
                                radius: 6
                                color: root.bgInput
                                border.color: root.accentSecondary
                                border.width: 1
                                Text {
                                    id: adviceTxt
                                    anchors.fill: parent
                                    anchors.margins: 6
                                    text: "Dial-In Önerisi: " + CoffeeLab.dialInAdvice(brewVerdictCombo.currentText, brewMethodCombo.currentText, parseFloat(brewTempField.text) || 93)
                                    color: root.accentSecondary
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                TextField { id: brewTagsField; placeholderText: "Lezzet etiketleri (ör. bergamot, çikolata, fındık)"; Layout.fillWidth: true }
                                TextField { id: brewNotesField; placeholderText: "Demleme notu"; Layout.fillWidth: true }
                                CheckBox { id: brewRefCheck; text: "★ Referans" }
                                Button {
                                    text: "Demlemeyi Kaydet"
                                    highlighted: true
                                    onClicked: {
                                        CoffeeLab.logBrew(
                                            CoffeeLab.activeBeanId,
                                            brewMethodCombo.currentText,
                                            parseFloat(brewDoseField.text.replace(",", ".")) || 15,
                                            parseFloat(brewWaterField.text.replace(",", ".")) || 240,
                                            parseFloat(brewTempField.text.replace(",", ".")) || 93,
                                            brewGrindField.text,
                                            brewDurSpin.value,
                                            brewVerdictCombo.currentText,
                                            sAcidity.value, sSweet.value, sBody.value, sBal.value, sAftertaste.value,
                                            parseFloat(brewScoreField.text.replace(",", ".")) || 8.0,
                                            brewTagsField.text,
                                            brewNotesField.text,
                                            brewRefCheck.checked)
                                        brewNotesField.text = ""
                                    }
                                }
                            }
                        }
                    }

                    // Recent Brews List
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 260
                        radius: 10
                        color: root.bgCard
                        border.color: root.borderSubtle
                        border.width: 1

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Text { text: "Demleme Geçmişi (" + CoffeeLab.brews.length + ")"; color: root.textPrimary; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                TextField {
                                    id: brewHistoryFilter
                                    placeholderText: "Geçmişte ara (yöntem, çekirdek, not)..."
                                    Layout.preferredWidth: 260
                                }
                            }
                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 6
                                model: {
                                    var q = brewHistoryFilter.text.trim().toLowerCase()
                                    if (!q.length) return CoffeeLab.brews
                                    var out = []
                                    for (var i = 0; i < CoffeeLab.brews.length; ++i) {
                                        var b = CoffeeLab.brews[i]
                                        var hay = ((b.method || "") + " " + (b.beanName || "") + " " + (b.flavorTags || "") + " " + (b.notes || "")).toLowerCase()
                                        if (hay.indexOf(q) >= 0) out.push(b)
                                    }
                                    return out
                                }
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 54
                                    radius: 8
                                    color: root.bgInput
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.margins: 8
                                        spacing: 8
                                        Text {
                                            text: (modelData.isReference ? "★ " : "") + modelData.method
                                            color: modelData.isReference ? root.warningColor : root.accentPrimary
                                            font.pixelSize: 12
                                            font.bold: true
                                            Layout.preferredWidth: 104
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 1
                                            Text {
                                                text: modelData.beanName + " · " + modelData.doseGrams + "g/" + modelData.waterMl + "ml (" + modelData.ratioLabel + ") · " + modelData.waterTempC + "°C · " + modelData.grindSetting + " · " + modelData.durationText
                                                color: root.textPrimary
                                                font.pixelSize: 12
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                            Text {
                                                text: modelData.extractionVerdict + (modelData.flavorTags ? (" · " + modelData.flavorTags) : "")
                                                color: root.textMuted
                                                font.pixelSize: 11
                                                elide: Text.ElideRight
                                                Layout.fillWidth: true
                                            }
                                        }
                                        Text { text: Number(modelData.overallScore).toFixed(1) + "/10"; color: root.successColor; font.pixelSize: 13; font.bold: true }
                                        Button { text: "A"; Layout.preferredWidth: 32; onClicked: { CoffeeLab.compareBrewAId = modelData.id; root.currentTab = 2 } }
                                        Button { text: "B"; Layout.preferredWidth: 32; onClicked: { CoffeeLab.compareBrewBId = modelData.id; root.currentTab = 2 } }
                                        Button { text: "★"; Layout.preferredWidth: 32; onClicked: CoffeeLab.toggleBrewReference(modelData.id) }
                                        Button { text: "×"; Layout.preferredWidth: 30; onClicked: root.requestDelete("brew", modelData.id, modelData.method + " · " + modelData.beanName) }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 1: BEAN VAULT =================
            RowLayout {
                spacing: 12

                // Add Bean Form
                Rectangle {
                    Layout.preferredWidth: 370
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        Text { text: "Yeni Kahve Çekirdeği Ekle"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        TextField { id: bName; placeholderText: "Çekirdek adı (ör. Kolombiya Huila)"; Layout.fillWidth: true }
                        TextField { id: bRoaster; placeholderText: "Kavurucu (Roaster)"; Layout.fillWidth: true }
                        TextField { id: bOrigin; placeholderText: "Menşei / Bölge (ör. Etiyopya Guji)"; Layout.fillWidth: true }
                        ComboBox { id: bProcess; model: CoffeeLab.processMethods; Layout.fillWidth: true }
                        ComboBox { id: bRoast; model: CoffeeLab.roastLevels; Layout.fillWidth: true }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: bDate; placeholderText: "Kavurma (YYYY-AA-GG)"; Layout.fillWidth: true }
                            TextField { id: bGrams; text: "250"; placeholderText: "Gram"; Layout.preferredWidth: 80 }
                        }
                        TextField { id: bNotes; placeholderText: "Tadım notları (ör. çilek, kakao, yasemin)"; Layout.fillWidth: true }
                        Button {
                            text: "+ Çekirdek Kaydet"
                            highlighted: true
                            Layout.fillWidth: true
                            onClicked: {
                                if (CoffeeLab.addBean(bName.text, bRoaster.text, bOrigin.text, bProcess.currentText, bRoast.currentText, bDate.text, parseFloat(bGrams.text) || 250, bNotes.text).length > 0) {
                                    bName.text = ""; bRoaster.text = ""; bOrigin.text = ""; bNotes.text = ""
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // Bean List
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
                        Text { text: "Çekirdek Koleksiyonum (" + CoffeeLab.beans.length + ")"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: CoffeeLab.beans
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 82
                                radius: 8
                                color: modelData.id === CoffeeLab.activeBeanId ? root.bgInput : "transparent"
                                border.color: modelData.id === CoffeeLab.activeBeanId ? root.accentPrimary : root.borderSubtle
                                border.width: 1
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text { text: modelData.name + " (" + modelData.roaster + ")"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                                        Text { text: modelData.origin + " · " + modelData.process + " · " + modelData.roastLevel + " · Kalan: " + Number(modelData.gramsRemaining).toFixed(0) + " g"; color: root.accentSecondary; font.pixelSize: 11 }
                                        Text { text: "Tazelik: " + modelData.freshness + (modelData.tastingNotes ? (" · Notlar: " + modelData.tastingNotes) : ""); color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    CoffeeButton {
                                        text: "+250g"
                                        onClicked: CoffeeLab.adjustBeanGrams(modelData.id, 250)
                                    }
                                    CoffeeButton {
                                        text: modelData.id === CoffeeLab.activeBeanId ? "Seçili ✓" : "Seç"
                                        highlighted: modelData.id === CoffeeLab.activeBeanId
                                        onClicked: CoffeeLab.selectBean(modelData.id)
                                    }
                                    CoffeeButton { text: "Sil"; onClicked: root.requestDelete("bean", modelData.id, modelData.name) }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 2: A/B BREW COMPARISON =================
            ColumnLayout {
                spacing: 12

                // Delta Banner
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 74
                    radius: 10
                    color: root.bgCard
                    border.color: root.accentPrimary
                    border.width: 1

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 16
                        Text { text: "A/B Karşılaştırma Farkı (B − A)"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                        Text { text: "Δ Sıcaklık: " + (CoffeeLab.compareDelta.deltaTempText || "—"); color: root.accentSecondary; font.pixelSize: 13 }
                        Text { text: "Δ Süre: " + (CoffeeLab.compareDelta.deltaDurationText || "—"); color: root.accentSecondary; font.pixelSize: 13 }
                        Text { text: "Δ Oran: " + (CoffeeLab.compareDelta.deltaRatioText || "—"); color: root.accentSecondary; font.pixelSize: 13 }
                        Text { text: "Δ Skor: " + (CoffeeLab.compareDelta.deltaScoreText || "—"); color: root.successColor; font.pixelSize: 13; font.bold: true }
                        Item { Layout.fillWidth: true }
                        Text { text: CoffeeLab.compareDelta.winner || "2 demleme seçin"; color: root.accentPrimary; font.pixelSize: 14; font.bold: true }
                    }
                }

                // Side-by-side Brew A & Brew B Cards
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 12

                    Repeater {
                        model: [
                            { label: "Demleme A", data: CoffeeLab.compareBrewA },
                            { label: "Demleme B", data: CoffeeLab.compareBrewB }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            radius: 10
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8
                                Text { text: modelData.label + " — " + (modelData.data.method || "Seçilmedi"); color: root.accentPrimary; font.pixelSize: 16; font.bold: true }
                                Text { text: "Çekirdek: " + (modelData.data.beanName || "—"); color: root.textPrimary; font.pixelSize: 13 }
                                Text { text: "Oran: " + (modelData.data.doseGrams || 0) + " g / " + (modelData.data.waterMl || 0) + " ml (" + (modelData.data.ratioLabel || "—") + ")"; color: root.textPrimary; font.pixelSize: 13 }
                                Text { text: "Sıcaklık: " + (modelData.data.waterTempC || 0) + " °C   •   Süre: " + (modelData.data.durationText || "—"); color: root.textPrimary; font.pixelSize: 13 }
                                Text { text: "Öğütme: " + (modelData.data.grindSetting || "—"); color: root.textPrimary; font.pixelSize: 13 }
                                Text { text: "Ekstraksiyon: " + (modelData.data.extractionVerdict || "—"); color: root.warningColor; font.pixelSize: 13; font.bold: true }
                                Text {
                                    text: "Duyusal (1–5): Asidite " + (modelData.data.acidity || 0)
                                          + " · Tatlılık " + (modelData.data.sweetness || 0)
                                          + " · Gövde " + (modelData.data.body || 0)
                                          + " · Denge " + (modelData.data.balance || 0)
                                    color: root.accentSecondary
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Text { text: "Genel Skor: " + Number(modelData.data.overallScore || 0).toFixed(1) + " / 10"; color: root.successColor; font.pixelSize: 18; font.bold: true }
                                Text { text: "Dial-In Notu: " + (modelData.data.dialInAdvice || "—"); color: root.textMuted; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Kullanıcı Notu: " + (modelData.data.notes || "—"); color: root.textPrimary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Item { Layout.fillHeight: true }
                            }
                        }
                    }
                }
            }

            // ================= TAB 3: MOOD MATCHER & NEARBY CAFES =================
            RowLayout {
                spacing: 12

                // Left: Mood & Craving Coffee/Bean Recommender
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
                        anchors.margins: 14
                        spacing: 10

                        Text { text: "Bugün Ne İçsem? (Anlık İstek & Çekirdek Önerisi)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        ComboBox { id: moodCombo; model: CoffeeLab.moodOptions; Layout.fillWidth: true }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            ComboBox { id: tempPrefCombo; model: ["Sıcak", "Soğuk / Buzlu"]; Layout.fillWidth: true }
                            ComboBox { id: milkPrefCombo; model: ["Sade (Sütsüz)", "Sütlü"]; Layout.fillWidth: true }
                            ComboBox { id: cafPrefCombo; model: ["Normal / Yüksek Kafein", "Düşük / Kafeinsiz"]; Layout.fillWidth: true }
                        }

                        Rectangle {
                            id: moodRecCard
                            readonly property var rec: CoffeeLab.recommendForMood(moodCombo.currentText, tempPrefCombo.currentText, milkPrefCombo.currentText, cafPrefCombo.currentText)
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 10
                            color: root.bgInput
                            border.color: root.accentPrimary
                            border.width: 1

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8
                                Text { text: "Önerilen Kahve Türü"; color: root.textMuted; font.pixelSize: 11 }
                                Text { text: moodRecCard.rec.drink || ""; color: root.accentPrimary; font.pixelSize: 19; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Önerilen Çekirdek & Kavrum:"; color: root.textMuted; font.pixelSize: 11 }
                                Text { text: moodRecCard.rec.bean || ""; color: root.textPrimary; font.pixelSize: 13; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text {
                                    text: "Yöntem: " + moodRecCard.rec.method + "  ·  " + moodRecCard.rec.doseGrams + " g / " + moodRecCard.rec.waterMl + " ml  ·  " + moodRecCard.rec.waterTempC + " °C"
                                    color: root.successColor
                                    font.pixelSize: 13
                                    font.bold: true
                                }
                                Text { text: moodRecCard.rec.reason || ""; color: root.textPrimary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Item { Layout.fillHeight: true }
                                Button {
                                    text: "✦ Bu Öneriyle Demleme Stüdyosuna Geç"
                                    highlighted: true
                                    Layout.fillWidth: true
                                    onClicked: {
                                        var idx = CoffeeLab.brewMethods.indexOf(moodRecCard.rec.method)
                                        if (idx >= 0) brewMethodCombo.currentIndex = idx
                                        brewDoseField.text = String(moodRecCard.rec.doseGrams)
                                        brewWaterField.text = String(moodRecCard.rec.waterMl)
                                        brewTempField.text = String(moodRecCard.rec.waterTempC)
                                        root.currentTab = 0
                                    }
                                }
                            }
                        }
                    }
                }

                // Right: City / District Nearby Cafes (OpenStreetMap) + Favorites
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
                        anchors.margins: 14
                        spacing: 8

                        Text { text: "İl, İlçe & Mahalleye Göre Yakın Kahveciler (OpenStreetMap)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ComboBox {
                                id: cityCombo
                                model: CoffeeLab.turkeyCities
                                currentIndex: Math.max(0, model.indexOf(CoffeeLab.selectedCity))
                                Layout.fillWidth: true
                                onActivated: CoffeeLab.selectedCity = currentText
                            }
                            ComboBox {
                                id: districtCombo
                                model: CoffeeLab.currentCityDistricts
                                currentIndex: Math.max(0, model.indexOf(CoffeeLab.selectedDistrict))
                                Layout.fillWidth: true
                                onActivated: CoffeeLab.selectedDistrict = currentText
                            }
                            ComboBox {
                                id: neighborhoodCombo
                                model: CoffeeLab.currentDistrictNeighborhoods
                                currentIndex: Math.max(0, model.indexOf(CoffeeLab.selectedNeighborhood))
                                Layout.fillWidth: true
                                enabled: !CoffeeLab.neighborhoodsBusy
                                onActivated: CoffeeLab.selectedNeighborhood = currentText
                            }
                            Button {
                                text: "↻"
                                ToolTip.visible: hovered
                                ToolTip.text: "Seçili ilçenin mahallelerini yükle"
                                Layout.preferredWidth: 34
                                enabled: !CoffeeLab.neighborhoodsBusy
                                onClicked: CoffeeLab.fetchNeighborhoodsForCurrentDistrict()
                            }
                            Button {
                                text: CoffeeLab.cafeSearchBusy ? "Aranıyor..." : "Kahvecileri Bul"
                                enabled: !CoffeeLab.cafeSearchBusy
                                highlighted: true
                                onClicked: CoffeeLab.searchNearbyCafes(CoffeeLab.selectedCity, CoffeeLab.selectedDistrict, CoffeeLab.selectedNeighborhood)
                            }
                        }

                        Text {
                            text: CoffeeLab.cafeSearchStatus.length > 0
                                  ? CoffeeLab.cafeSearchStatus
                                  : (CoffeeLab.neighborhoodsBusy ? "Mahalle listesi yükleniyor..." : "İl, ilçe ve mahalle seçip 'Kahvecileri Bul' butonuna basın. Mekanlara tıklayınca tarayıcıda konumu açılır.")
                            color: root.accentSecondary
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: CoffeeLab.nearbyCafes
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 58
                                radius: 8
                                color: cafeMouse.containsMouse ? Qt.lighter(root.bgInput, 1.22) : root.bgInput
                                border.color: cafeMouse.containsMouse ? root.accentPrimary : "transparent"
                                border.width: 1

                                MouseArea {
                                    id: cafeMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: CoffeeLab.openCafeInBrowser(modelData.name, modelData.lat, modelData.lon)
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 8
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text { text: "📍 " + modelData.name + "  (" + modelData.distanceText + ")"; color: root.accentPrimary; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text { text: modelData.address + " · " + modelData.badges; color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button {
                                        text: "Harita"
                                        onClicked: CoffeeLab.openCafeInBrowser(modelData.name, modelData.lat, modelData.lon)
                                    }
                                    Button {
                                        text: "★"
                                        Layout.preferredWidth: 34
                                        onClicked: CoffeeLab.saveFavoriteCafe(modelData.name, modelData.address, CoffeeLab.selectedDistrict + ", " + CoffeeLab.selectedCity, modelData.lat, modelData.lon, "")
                                    }
                                }
                            }
                        }

                        Text { text: "Favori Kahvecilerim (" + CoffeeLab.favoriteCafes.length + ")"; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 110
                            clip: true
                            spacing: 4
                            model: CoffeeLab.favoriteCafes
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 34
                                radius: 6
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 6
                                    Text {
                                        text: "★ " + modelData.name + " (" + modelData.cityDistrict + ")"
                                        color: root.textPrimary
                                        font.pixelSize: 11
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        MouseArea {
                                            anchors.fill: parent
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: CoffeeLab.openCafeInBrowser(modelData.name, modelData.lat, modelData.lon)
                                        }
                                    }
                                    Button { text: "📍"; Layout.preferredWidth: 30; onClicked: CoffeeLab.openCafeInBrowser(modelData.name, modelData.lat, modelData.lon) }
                                    Button { text: "×"; Layout.preferredWidth: 28; onClicked: root.requestDelete("cafe", modelData.id, modelData.name) }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 4: COFFEE KNOWLEDGE LAB =================
            RowLayout {
                spacing: 12

                Rectangle {
                    Layout.preferredWidth: 330
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        ComboBox {
                            model: CoffeeLab.guideCategories
                            Layout.fillWidth: true
                            onActivated: CoffeeLab.selectedGuideCategory = currentText
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: CoffeeLab.guideTopics
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                implicitHeight: gtCol.implicitHeight + 14
                                radius: 8
                                color: modelData.id === CoffeeLab.selectedGuideTopicId ? root.bgInput : "transparent"
                                border.color: modelData.id === CoffeeLab.selectedGuideTopicId ? root.accentPrimary : root.borderSubtle
                                border.width: 1
                                MouseArea { anchors.fill: parent; onClicked: CoffeeLab.selectedGuideTopicId = modelData.id }
                                ColumnLayout {
                                    id: gtCol
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 7
                                    spacing: 2
                                    Text { text: modelData.title; color: root.accentPrimary; font.pixelSize: 13; font.bold: true }
                                    Text { text: modelData.badge; color: root.textMuted; font.pixelSize: 11 }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1

                    ScrollView {
                        id: guideScroll
                        anchors.fill: parent
                        anchors.margins: 14
                        clip: true
                        contentWidth: availableWidth
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                        ColumnLayout {
                            width: Math.max(0, guideScroll.availableWidth - 8)
                            spacing: 10
                            Text { text: CoffeeLab.selectedGuideDetail.title || ""; color: root.accentPrimary; font.pixelSize: 20; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            Text { text: (CoffeeLab.selectedGuideDetail.category || "") + "  •  " + (CoffeeLab.selectedGuideDetail.badge || ""); color: root.textMuted; font.pixelSize: 12 }
                            Repeater {
                                model: [
                                    { hdr: "Özet", body: CoffeeLab.selectedGuideDetail.summary || "", col: root.textPrimary },
                                    { hdr: "İdeal Parametreler", body: CoffeeLab.selectedGuideDetail.parameters || "", col: root.accentSecondary },
                                    { hdr: "Adım Adım Teknik", body: CoffeeLab.selectedGuideDetail.technique || "", col: "#A7F3D0" },
                                    { hdr: "Barista İpuçları & Hata Giderme", body: CoffeeLab.selectedGuideDetail.tips || "", col: "#FDE68A" }
                                ]
                                delegate: Rectangle {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    implicitHeight: gdCol.implicitHeight + 16
                                    radius: 8
                                    color: root.bgInput
                                    ColumnLayout {
                                        id: gdCol
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                        anchors.margins: 8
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

            // ================= TAB 5: JOURNAL EXPORT & BACKUP =================
            ColumnLayout {
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 110
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Yazdırılabilir Demleme & Tadım Günlüğü (HTML)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            TextField { id: journalPath; text: CoffeeLab.defaultExportDirectory() + "/coffeelab-gunluk.html"; Layout.fillWidth: true }
                            Button { text: "Gözat..."; onClicked: journalFileDialog.open() }
                            Button { text: "HTML Günlük Dışa Aktar"; highlighted: true; onClicked: CoffeeLab.exportBrewJournalHtml(journalPath.text) }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 110
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "CoffeeLab Yedekleme (.zcl-backup)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            TextField { id: backupPath; text: CoffeeLab.defaultExportDirectory() + "/coffeelab-yedek.zcl-backup"; Layout.fillWidth: true }
                            Button { text: "Yedek Yeri..."; onClicked: backupSaveDialog.open() }
                            Button { text: "Yedek Al"; onClicked: CoffeeLab.exportBackupJson(backupPath.text) }
                            Button { text: "Dosya Seç..."; onClicked: backupOpenDialog.open() }
                            Button { text: "Yedekten Geri Yükle"; highlighted: true; onClicked: CoffeeLab.importBackupJson(backupPath.text) }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }

        // Footer
        Text {
            text: CoffeeLab.statusMessage
            color: root.accentPrimary
            font.pixelSize: 12
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    // Animated Startup Logo Splash Overlay (Explicitly requested for CoffeeLab)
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
                source: "qrc:/icons/zethropol-coffee-lab.png"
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
                text: "Zethropol CoffeeLab"
                color: root.textPrimary
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Demleme Stüdyosu · Dial-In Karşılaştırma · Kahve Keşfi"
                color: root.textMuted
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

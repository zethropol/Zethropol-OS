import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "babyCareMainWindow"
    width: 1120
    height: 760
    minimumWidth: 880
    minimumHeight: 620
    visible: true
    title: "Zethropol BabyCare v0.2.0 — Bebek Bakım ve Gelişim Günlüğü"

    readonly property bool isNight: BabyCare.nightMode
    readonly property color bgBase: isNight ? "#070606" : "#070C18"
    readonly property color bgCard: isNight ? "#120E0D" : "#0E172A"
    readonly property color bgInput: isNight ? "#1B1412" : "#091020"
    readonly property color borderSubtle: isNight ? "#3A2A22" : "#2E38BDF8"
    readonly property color accentPrimary: isNight ? "#D97706" : "#38BDF8"
    readonly property color accentSecondary: isNight ? "#B45309" : "#7DD3FC"
    readonly property color textPrimary: isNight ? "#E7D5C9" : "#F8FAFC"
    readonly property color textMuted: isNight ? "#9C8577" : "#94A3B8"
    readonly property color dangerColor: "#EF4444"
    readonly property color successColor: "#10B981"
    readonly property color warningColor: "#F59E0B"

    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.isNight ? "#070606" : "#070C18" }
            GradientStop { position: 0.5; color: root.isNight ? "#0D0908" : "#0B1326" }
            GradientStop { position: 1.0; color: root.isNight ? "#070606" : "#070D1B" }
        }
    }

    component NeonCard: Rectangle {
        id: ncard
        property color cardBorderColor: root.borderSubtle
        property color cardShadowColor: root.isNight ? "#33D97706" : "#4238BDF8"
        radius: 12
        color: "transparent"
        border.width: 0

        Rectangle {
            id: ncardBg
            anchors.fill: parent
            z: -1
            radius: ncard.radius
            border.width: 1
            border.color: ncard.cardBorderColor
            gradient: Gradient {
                GradientStop { position: 0.0; color: root.isNight ? "#15100E" : "#101D38" }
                GradientStop { position: 1.0; color: root.isNight ? "#0F0B0A" : "#0B152A" }
            }
        }

        MultiEffect {
            source: ncardBg
            anchors.fill: ncardBg
            z: -2
            shadowEnabled: true
            shadowColor: ncard.cardShadowColor
            shadowBlur: 0.72
            shadowVerticalOffset: 4
            shadowHorizontalOffset: 0
        }
    }

    color: bgBase
    property int currentTab: 0
    property string pendingDeleteEventId: ""

    Dialog {
        id: deleteEventConfirmDialog
        modal: true
        anchors.centerIn: parent
        width: 380
        title: "Kaydı Sil"
        standardButtons: Dialog.Yes | Dialog.No
        Label {
            width: parent.width
            text: "Bu bakım/sağlık kaydı kalıcı olarak silinsin mi?"
            color: root.textPrimary
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.pendingDeleteEventId.length > 0) {
                BabyCare.deleteEvent(root.pendingDeleteEventId)
                root.pendingDeleteEventId = ""
            }
        }
    }

    FileDialog {
        id: syncFileDialog
        title: "Senkronizasyon Paketi Seç"
        fileMode: FileDialog.SaveFile
        nameFilters: ["BabyCare Sync (*.zbc-sync)", "Tüm Dosyalar (*)"]
        onAccepted: syncFileField.text = selectedFile.toString().replace("file://", "")
    }

    FolderDialog {
        id: sharedFolderDialog
        title: "Paylaşımlı Klasör Seç"
        onAccepted: sharedFolderField.text = selectedFolder.toString().replace("file://", "")
    }

    FileDialog {
        id: reportFileDialog
        title: "Doktor Raporu Kayıt Yeri Seç"
        fileMode: FileDialog.SaveFile
        nameFilters: ["HTML Raporu (*.html)"]
        onAccepted: reportPathField.text = selectedFile.toString().replace("file://", "")
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header with Neon Drop-Shadow
        NeonCard {
            Layout.fillWidth: true
            Layout.preferredHeight: 68
            radius: 14

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-baby-care.png"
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
                            text: "Zethropol BabyCare · " + (BabyCare.activeBaby.name || "Bebeğim")
                            color: root.textPrimary
                            font.pixelSize: 17
                            font.bold: true
                            elide: Text.ElideRight
                        }
                        Rectangle {
                            radius: 10
                            color: root.isNight ? "#26D97706" : "#1F38BDF8"
                            border.color: root.accentPrimary
                            implicitHeight: 20
                            implicitWidth: bcVerLbl.implicitWidth + 14
                            Text {
                                id: bcVerLbl
                                anchors.centerIn: parent
                                text: "v0.2.0"
                                color: root.accentSecondary
                                font.pixelSize: 10
                                font.bold: true
                            }
                        }
                    }
                    Text {
                        text: BabyCare.activeBabyAgeLabel + "  •  Uyanıklık Penceresi: " + (BabyCare.todayStats.recommendedWakeWindow || "—")
                        color: root.accentPrimary
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Text {
                    text: "Bakım Veren:"
                    color: root.textMuted
                    font.pixelSize: 12
                }

                ComboBox {
                    id: caregiverCombo
                    Layout.preferredWidth: 130
                    model: BabyCare.caregivers
                    currentIndex: Math.max(0, BabyCare.caregivers.indexOf(BabyCare.activeCaregiver))
                    onActivated: BabyCare.activeCaregiver = currentText
                }

                Button {
                    text: root.isNight ? "☀ Gündüz Modu" : "🌙 Gece Modu"
                    onClicked: BabyCare.nightMode = !BabyCare.nightMode
                }
            }
        }

        // Navigation Tabs
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: [
                    "Özet & Hızlı Kayıt",
                    "Beslenme & Uyku",
                    "Büyüme & Gelişim",
                    "Aşı & Sağlık",
                    "Bilgi & Takviye",
                    "Eşitleme & Rapor",
                    "Bebek Profili"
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

        // Double-Dose Safety Warning Banner (if applicable)
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            radius: 8
            color: "#3B1219"
            border.color: root.warningColor
            border.width: 1
            visible: BabyCare.doubleDoseWarning.length > 0

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                Text {
                    text: "⚠ Çift Doz Koruması: " + BabyCare.doubleDoseWarning
                    color: "#FDE68A"
                    font.pixelSize: 12
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }

        // Main Tab Stack
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentTab

            // ================= TAB 0: OVERVIEW & QUICK LOG =================
            ScrollView {
                id: overviewScroll
                clip: true
                contentWidth: availableWidth
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                ColumnLayout {
                    id: overviewColumn
                    objectName: "overviewColumn"
                    width: Math.max(0, overviewScroll.availableWidth - 8)
                    spacing: 12

                    // KPI Cards
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Repeater {
                            model: [
                                {
                                    title: "Bugün Beslenme",
                                    val: (BabyCare.todayStats.feedingCount || 0) + " kez (" + (BabyCare.todayStats.bottleTotalMl || 0) + " ml)",
                                    sub: "Son: " + (BabyCare.todayStats.lastFeedingAgo || "—") + " · Taraf: " + (BabyCare.todayStats.lastBreastSide || "—")
                                },
                                {
                                    title: "Bugün Uyku",
                                    val: BabyCare.todayStats.sleepTotalLabel || "0 dk",
                                    sub: "Son: " + (BabyCare.todayStats.lastSleepAgo || "—")
                                },
                                {
                                    title: "Bugün Bez",
                                    val: (BabyCare.todayStats.wetDiapers || 0) + " ıslak · " + (BabyCare.todayStats.dirtyDiapers || 0) + " kirli",
                                    sub: "D Vitamini: " + (BabyCare.todayStats.vitaminDGivenToday ? "Verildi ✓" : "Bekliyor")
                                },
                                {
                                    title: "Son Büyüme (WHO)",
                                    val: (BabyCare.todayStats.latestWeight || 0) > 0
                                         ? Number(BabyCare.todayStats.latestWeight).toFixed(2) + " kg"
                                         : "Ölçüm yok",
                                    sub: BabyCare.todayStats.latestWeightPercentile || "—"
                                }
                            ]
                            delegate: NeonCard {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.preferredHeight: 90
                                radius: 10
                                cardBorderColor: root.borderSubtle

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 4
                                    Text { text: modelData.title; color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: modelData.val; color: root.accentPrimary; font.pixelSize: 15; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                    Text { text: modelData.sub; color: root.textPrimary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                }
                            }
                        }
                    }

                    // Live Timers + 1-Tap Quick Actions
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        // Live Feeding Timer Card
                        NeonCard {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 142
                            radius: 10
                            cardBorderColor: BabyCare.feedingTimerRunning ? root.accentPrimary : root.borderSubtle

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                Text {
                                    text: "Canlı Emzirme Sayacı"
                                    color: root.textPrimary
                                    font.pixelSize: 14
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: BabyCare.feedingTimerRunning
                                          ? (BabyCare.feedingTimerElapsedText + "  (" + (BabyCare.feedingTimerSide === "left" ? "Sol" : "Sağ") + ")")
                                          : "Hazır — Son taraf: " + (BabyCare.todayStats.lastBreastSide || "—")
                                    color: root.accentPrimary
                                    font.pixelSize: 18
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                RowLayout {
                                    spacing: 8
                                    Button {
                                        text: "Sol Başlat"
                                        enabled: !BabyCare.feedingTimerRunning
                                        onClicked: BabyCare.startFeedingTimer("left")
                                    }
                                    Button {
                                        text: "Sağ Başlat"
                                        enabled: !BabyCare.feedingTimerRunning
                                        onClicked: BabyCare.startFeedingTimer("right")
                                    }
                                    Button {
                                        text: "Durdur & Kaydet"
                                        enabled: BabyCare.feedingTimerRunning
                                        highlighted: BabyCare.feedingTimerRunning
                                        onClicked: BabyCare.stopAndSaveFeedingTimer("")
                                    }
                                    Button {
                                        text: "İptal"
                                        visible: BabyCare.feedingTimerRunning
                                        onClicked: BabyCare.cancelFeedingTimer()
                                    }
                                }
                            }
                        }

                        // Live Sleep Timer Card
                        NeonCard {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 142
                            radius: 10
                            cardBorderColor: BabyCare.sleepTimerRunning ? root.accentPrimary : root.borderSubtle

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                Text {
                                    text: "Canlı Uyku Sayacı"
                                    color: root.textPrimary
                                    font.pixelSize: 14
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: BabyCare.sleepTimerRunning ? BabyCare.sleepTimerElapsedText : "Uyanık"
                                    color: root.accentPrimary
                                    font.pixelSize: 18
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                RowLayout {
                                    spacing: 8
                                    Button {
                                        text: "Uyku Başlat"
                                        enabled: !BabyCare.sleepTimerRunning
                                        onClicked: BabyCare.startSleepTimer()
                                    }
                                    Button {
                                        text: "Gündüz Kaydet"
                                        enabled: BabyCare.sleepTimerRunning
                                        highlighted: BabyCare.sleepTimerRunning
                                        onClicked: BabyCare.stopAndSaveSleepTimer("nap", "")
                                    }
                                    Button {
                                        text: "Gece Kaydet"
                                        enabled: BabyCare.sleepTimerRunning
                                        onClicked: BabyCare.stopAndSaveSleepTimer("night", "")
                                    }
                                    Button {
                                        text: "İptal"
                                        visible: BabyCare.sleepTimerRunning
                                        onClicked: BabyCare.cancelSleepTimer()
                                    }
                                }
                            }
                        }
                    }

                    // 1-Tap Quick Care Buttons
                    NeonCard {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 90
                        radius: 10
                        cardBorderColor: root.borderSubtle

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8
                            Text {
                                text: "Tek Tık Hızlı Kayıt (" + BabyCare.activeCaregiver + ")"
                                color: root.textMuted
                                font.pixelSize: 12
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Button { text: "💧 Islak Bez"; Layout.fillWidth: true; onClicked: BabyCare.logDiaper("wet", "Normal", "") }
                                Button { text: "🧷 Kirli Bez"; Layout.fillWidth: true; onClicked: BabyCare.logDiaper("dirty", "Normal", "") }
                                Button { text: "🧷 Karışık Bez"; Layout.fillWidth: true; onClicked: BabyCare.logDiaper("mixed", "Normal", "") }
                                Button { text: "☀ D Vitamini"; Layout.fillWidth: true; onClicked: BabyCare.logCareRoutine("vitamin_d", "Günlük damla", 0, "") }
                                Button { text: "🛁 Banyo"; Layout.fillWidth: true; onClicked: BabyCare.logCareRoutine("bath", "", 0, "") }
                                Button { text: "🤸 Tummy Time"; Layout.fillWidth: true; onClicked: BabyCare.logCareRoutine("tummy_time", "10 dk", 10, "") }
                            }
                        }
                    }

                    // Recent Timeline
                    NeonCard {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 290
                        radius: 10
                        cardBorderColor: root.borderSubtle

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8
                            Text {
                                text: "Son Kayıtlar Zaman Çizelgesi"
                                color: root.textPrimary
                                font.pixelSize: 14
                                font.bold: true
                            }
                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 6
                                model: BabyCare.recentEvents
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 44
                                    radius: 8
                                    color: root.bgInput
                                    border.color: root.borderSubtle
                                    border.width: 1

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10
                                        Text { text: modelData.timeLabel; color: root.accentPrimary; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 82 }
                                        Text { text: modelData.title; color: root.textPrimary; font.pixelSize: 13; font.bold: true; Layout.preferredWidth: 180; elide: Text.ElideRight }
                                        Text { text: modelData.summary; color: root.textMuted; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                        Text { text: modelData.caregiver; color: root.accentSecondary; font.pixelSize: 11; Layout.preferredWidth: 74; horizontalAlignment: Text.AlignRight }
                                        Button {
                                            text: "Sil"
                                            Layout.preferredWidth: 46
                                            onClicked: {
                                                root.pendingDeleteEventId = modelData.id
                                                deleteEventConfirmDialog.open()
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 1: FEEDING & SLEEP =================
            RowLayout {
                spacing: 12

                // Feeding Panel
                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text { text: "Beslenme Kaydı Ekle"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        RowLayout {
                            spacing: 8
                            ComboBox {
                                id: feedModeCombo
                                model: [
                                    { label: "Biberon (Anne Sütü)", val: "bottle_breastmilk" },
                                    { label: "Biberon (Mama)", val: "bottle_formula" },
                                    { label: "Emzirme (Manuel)", val: "breast" },
                                    { label: "Ek Gıda", val: "solid" }
                                ]
                                textRole: "label"
                                Layout.fillWidth: true
                            }
                            SpinBox { id: feedMlSpin; from: 0; to: 500; stepSize: 10; value: 120 }
                            Text { text: "ml"; color: root.textMuted; font.pixelSize: 12 }
                            SpinBox { id: feedMinSpin; from: 0; to: 120; stepSize: 5; value: 15 }
                            Text { text: "dk"; color: root.textMuted; font.pixelSize: 12 }
                        }

                        RowLayout {
                            spacing: 8
                            TextField { id: feedFoodField; placeholderText: "Ek gıda / alerji notu (isteğe bağlı)"; Layout.fillWidth: true }
                            Button {
                                text: "Beslenme Kaydet"
                                highlighted: true
                                onClicked: {
                                    var m = feedModeCombo.model[feedModeCombo.currentIndex].val
                                    BabyCare.logFeeding(m, "both", feedMlSpin.value, feedMinSpin.value, feedFoodField.text, "")
                                    feedFoodField.text = ""
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.feedingEvents
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 42
                                radius: 8
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    Text { text: modelData.timeLabel; color: root.accentPrimary; font.pixelSize: 11; Layout.preferredWidth: 78 }
                                    Text { text: modelData.title + " — " + modelData.summary; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.caregiver; color: root.textMuted; font.pixelSize: 11 }
                                }
                            }
                        }
                    }
                }

                // Sleep Panel
                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text { text: "Uyku Kaydı Ekle"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        RowLayout {
                            spacing: 8
                            ComboBox {
                                id: sleepTypeCombo
                                model: [
                                    { label: "Gündüz Uykusu", val: "nap" },
                                    { label: "Gece Uykusu", val: "night" }
                                ]
                                textRole: "label"
                                Layout.fillWidth: true
                            }
                            SpinBox { id: sleepMinSpin; from: 5; to: 720; stepSize: 15; value: 60 }
                            Text { text: "dk"; color: root.textMuted; font.pixelSize: 12 }
                        }

                        RowLayout {
                            spacing: 8
                            TextField { id: sleepNoteField; placeholderText: "Uyku notu (ör. sakin uyudu, gece 1 kez uyandı)"; Layout.fillWidth: true }
                            Button {
                                text: "Uyku Kaydet"
                                highlighted: true
                                onClicked: {
                                    var st = sleepTypeCombo.model[sleepTypeCombo.currentIndex].val
                                    BabyCare.logSleep(st, sleepMinSpin.value, sleepNoteField.text)
                                    sleepNoteField.text = ""
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.sleepEvents
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 42
                                radius: 8
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    Text { text: modelData.timeLabel; color: root.accentPrimary; font.pixelSize: 11; Layout.preferredWidth: 78 }
                                    Text { text: modelData.title + " — " + modelData.summary; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.caregiver; color: root.textMuted; font.pixelSize: 11 }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 2: GROWTH & MILESTONES =================
            RowLayout {
                spacing: 12

                // Growth & WHO Percentile
                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text { text: "Büyüme Ölçümleri & WHO Persentil"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        RowLayout {
                            spacing: 8
                            TextField { id: grWeightField; placeholderText: "Kilo (kg) ör: 6.4"; Layout.fillWidth: true }
                            TextField { id: grHeightField; placeholderText: "Boy (cm) ör: 62.5"; Layout.fillWidth: true }
                            TextField { id: grHeadField; placeholderText: "Baş (cm) ör: 40.5"; Layout.fillWidth: true }
                            Button {
                                text: "Ölçüm Ekle"
                                highlighted: true
                                onClicked: {
                                    BabyCare.addGrowthRecord("",
                                                             parseFloat(grWeightField.text.replace(",", ".")) || 0,
                                                             parseFloat(grHeightField.text.replace(",", ".")) || 0,
                                                             parseFloat(grHeadField.text.replace(",", ".")) || 0,
                                                             "")
                                    grWeightField.text = ""
                                    grHeightField.text = ""
                                    grHeadField.text = ""
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.growthRecords
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 54
                                radius: 8
                                color: root.bgInput
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 2
                                    RowLayout {
                                        Text { text: modelData.date; color: root.accentPrimary; font.pixelSize: 12; font.bold: true }
                                        Text {
                                            text: "Kilo: " + Number(modelData.weightKg).toFixed(2) + " kg  ·  Boy: " + Number(modelData.heightCm).toFixed(1) + " cm  ·  Baş: " + Number(modelData.headCm).toFixed(1) + " cm"
                                            color: root.textPrimary
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                        }
                                    }
                                    Text {
                                        text: "WHO Kilo: " + modelData.weightPercentile + "  |  WHO Boy: " + modelData.heightPercentile
                                        color: root.textMuted
                                        font.pixelSize: 11
                                    }
                                }
                            }
                        }
                    }
                }

                // Milestones
                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text { text: "Gelişim Kilometre Taşları (0–24 Ay)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.milestones
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 46
                                radius: 8
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 8
                                    CheckBox {
                                        checked: modelData.done
                                        onClicked: BabyCare.toggleMilestone(modelData.id, "")
                                    }
                                    Text { text: modelData.rangeLabel; color: root.accentPrimary; font.pixelSize: 11; font.bold: true; Layout.preferredWidth: 58 }
                                    Text { text: modelData.title; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.done ? modelData.date : modelData.category; color: modelData.done ? root.successColor : root.textMuted; font.pixelSize: 11 }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 3: VACCINES & HEALTH =================
            RowLayout {
                spacing: 12

                // Turkey Vaccine Schedule
                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text { text: "Çocukluk Çağı Aşı Takvimi (0–24 Ay)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.vaccines
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 46
                                radius: 8
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 8
                                    CheckBox {
                                        checked: modelData.done
                                        onClicked: BabyCare.toggleVaccine(modelData.id, "")
                                    }
                                    Text { text: modelData.scheduleLabel; color: root.accentPrimary; font.pixelSize: 11; font.bold: true; Layout.preferredWidth: 64 }
                                    Text { text: modelData.name; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.dueDate; color: root.textMuted; font.pixelSize: 11 }
                                    Text {
                                        text: modelData.status
                                        font.pixelSize: 11
                                        font.bold: true
                                        color: modelData.status === "Tamamlandı" ? root.successColor
                                             : (modelData.status === "Gecikti" ? root.dangerColor
                                             : (modelData.status === "Yaklaşıyor" ? root.warningColor : root.textMuted))
                                    }
                                }
                            }
                        }
                    }
                }

                // Fever & Medication Log
                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Text { text: "Ateş, İlaç ve Bakım Kayıtları"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        RowLayout {
                            spacing: 8
                            TextField { id: feverField; placeholderText: "Ateş (°C) ör: 37.8"; Layout.preferredWidth: 140 }
                            Button {
                                text: "Ateş Kaydet"
                                onClicked: {
                                    var t = parseFloat(feverField.text.replace(",", ".")) || 0
                                    if (t > 30) {
                                        BabyCare.logCareRoutine("fever", t >= 38.0 ? "Yüksek ateş takibi" : "Normal", t, "")
                                        feverField.text = ""
                                    }
                                }
                            }
                        }

                        RowLayout {
                            spacing: 8
                            TextField { id: medNameField; placeholderText: "İlaç / takviye adı ve doz (ör. Parol 2.5 ml)"; Layout.fillWidth: true }
                            Button {
                                text: "İlaç Kaydet"
                                highlighted: true
                                onClicked: {
                                    if (medNameField.text.trim().length > 0) {
                                        BabyCare.logCareRoutine("medication", medNameField.text.trim(), 0, "")
                                        medNameField.text = ""
                                    }
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.healthEvents
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 42
                                radius: 8
                                color: root.bgInput
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    Text { text: modelData.timeLabel; color: root.accentPrimary; font.pixelSize: 11; Layout.preferredWidth: 78 }
                                    Text { text: modelData.title + " — " + modelData.summary; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.caregiver; color: root.textMuted; font.pixelSize: 11 }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 4: ILLNESS & SUPPLEMENT GUIDE =================
            ColumnLayout {
                spacing: 10

                // Medical Disclaimer + Emergency Red Flags Banner
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: redFlagsCol.implicitHeight + 20
                    radius: 10
                    color: "#2C1018"
                    border.color: root.dangerColor
                    border.width: 1

                    ColumnLayout {
                        id: redFlagsCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 4
                        Text {
                            text: "⚠ Tıbbi Bilgilendirme Sınırı & Acil Kırmızı Bayraklar (Tanı ve Tedavi Yerine Geçmez)"
                            color: "#FCA5A5"
                            font.pixelSize: 13
                            font.bold: true
                        }
                        GridLayout {
                            columns: 2
                            columnSpacing: 14
                            rowSpacing: 2
                            Layout.fillWidth: true
                            Repeater {
                                model: BabyCare.emergencyRedFlags
                                delegate: Text {
                                    required property string modelData
                                    text: "• " + modelData
                                    color: "#FEE2E2"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 12

                    // Left: Baby Illnesses Guide (Searchable & Filterable)
                    NeonCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 560
                        radius: 10
                        cardBorderColor: root.borderSubtle

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: "Bebek Hastalıkları & Yaygın Durumlar Rehberi (Çevrimdışı)"
                                color: root.textPrimary
                                font.pixelSize: 15
                                font.bold: true
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                TextField {
                                    placeholderText: "Hastalık veya belirti ara (ör. ateş, kolik, pişik, diş, RSV)..."
                                    Layout.fillWidth: true
                                    text: BabyCare.illnessQuery
                                    onTextChanged: BabyCare.illnessQuery = text
                                }
                                ComboBox {
                                    model: BabyCare.illnessCategories
                                    Layout.preferredWidth: 160
                                    onActivated: BabyCare.illnessCategory = currentText
                                }
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: BabyCare.illnessGuide
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: illCol.implicitHeight + 18
                                    radius: 8
                                    color: root.bgInput
                                    border.color: root.borderSubtle
                                    border.width: 1

                                    ColumnLayout {
                                        id: illCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 9
                                        spacing: 4

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                text: modelData.title
                                                color: root.accentPrimary
                                                font.pixelSize: 13
                                                font.bold: true
                                                Layout.fillWidth: true
                                            }
                                            Text {
                                                text: modelData.category
                                                color: root.textMuted
                                                font.pixelSize: 11
                                            }
                                        }
                                        Text {
                                            text: "Belirtiler: " + modelData.symptoms
                                            color: root.textPrimary
                                            font.pixelSize: 11
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: "Evde Güvenli Destek: " + modelData.homeSupport
                                            color: "#A7F3D0"
                                            font.pixelSize: 11
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: "Ne Zaman Doktora / Acile?: " + modelData.redFlags
                                            color: "#FCA5A5"
                                            font.pixelSize: 11
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Right: Doctor-Supervised Supplements & Support Recommendations
                    NeonCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 440
                        radius: 10
                        cardBorderColor: root.borderSubtle

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: "Doktor Kontrolünde Takviyeler & Destekler"
                                color: root.textPrimary
                                font.pixelSize: 15
                                font.bold: true
                            }
                            Text {
                                text: "Doz ve başlangıç zamanı her zaman çocuk doktoru tarafından belirlenir."
                                color: root.warningColor
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: BabyCare.supplementGuide
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: supCol.implicitHeight + 18
                                    radius: 8
                                    color: root.bgInput
                                    border.color: root.borderSubtle
                                    border.width: 1

                                    ColumnLayout {
                                        id: supCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 9
                                        spacing: 4

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                text: modelData.name
                                                color: root.accentPrimary
                                                font.pixelSize: 13
                                                font.bold: true
                                                Layout.fillWidth: true
                                                elide: Text.ElideRight
                                            }
                                            Button {
                                                text: "+ Kayda Ekle"
                                                onClicked: {
                                                    var k = modelData.id === "sup_vitd" ? "vitamin_d" : "medication"
                                                    BabyCare.logCareRoutine(k, modelData.careLogDetail, 0, "Doktor önerisiyle")
                                                }
                                            }
                                        }
                                        Text {
                                            text: modelData.ageWindow + "  •  " + modelData.badge
                                            color: root.accentSecondary
                                            font.pixelSize: 11
                                        }
                                        Text {
                                            text: modelData.purpose
                                            color: root.textPrimary
                                            font.pixelSize: 11
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Text {
                                            text: "Doktor Notu: " + modelData.doctorNote
                                            color: root.textMuted
                                            font.pixelSize: 11
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 5: MULTI-CAREGIVER SYNC & DOCTOR REPORT =================
            ColumnLayout {
                spacing: 12

                NeonCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 110
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Bakım Verenler (Ebeveyn / Aile Üyeleri)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            spacing: 8
                            TextField { id: newCaregiverField; placeholderText: "Yeni bakım veren adı (ör. Teyze, Dede)"; Layout.fillWidth: true }
                            Button {
                                text: "Ekle ve Seç"
                                highlighted: true
                                onClicked: {
                                    if (BabyCare.addCaregiver(newCaregiverField.text)) newCaregiverField.text = ""
                                }
                            }
                        }
                    }
                }

                NeonCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 210
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Ebeveynler Arası Kayıpsız Kayıt Paylaşımı (.zbc-sync & Paylaşımlı Klasör)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        Text {
                            text: "Cihaz Kimliği: " + BabyCare.deviceId + "  •  Veriler yerel-öncelikli event-log ile çakışmasız birleştirilir."
                            color: root.textMuted
                            font.pixelSize: 12
                        }
                        RowLayout {
                            spacing: 8
                            TextField {
                                id: syncFileField
                                text: BabyCare.defaultExportDirectory() + "/babycare-paylasim.zbc-sync"
                                Layout.fillWidth: true
                            }
                            Button {
                                text: "Gözat..."
                                onClicked: syncFileDialog.open()
                            }
                            Button {
                                text: "Dışa Aktar (.zbc-sync)"
                                onClicked: BabyCare.exportSyncPackage(syncFileField.text)
                            }
                            Button {
                                text: "İçe Aktar & Birleştir"
                                highlighted: true
                                onClicked: BabyCare.importAndMergeSyncPackage(syncFileField.text)
                            }
                        }
                        RowLayout {
                            spacing: 8
                            TextField {
                                id: sharedFolderField
                                text: BabyCare.sharedFolderPath
                                placeholderText: "Paylaşımlı klasör yolu (Syncthing / Nextcloud / yerel NAS klasörü)"
                                Layout.fillWidth: true
                            }
                            Button {
                                text: "Klasör Seç..."
                                onClicked: sharedFolderDialog.open()
                            }
                            Button {
                                text: "Klasörü Kaydet"
                                onClicked: BabyCare.setSharedFolderPath(sharedFolderField.text)
                            }
                            Button {
                                text: "Şimdi Eşitle"
                                highlighted: true
                                onClicked: BabyCare.syncWithSharedFolder()
                            }
                        }
                    }
                }

                NeonCard {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 130
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Çocuk Doktoru Ziyaret Özeti (Yazdırılabilir HTML Raporu)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            spacing: 8
                            TextField {
                                id: reportPathField
                                text: BabyCare.defaultExportDirectory() + "/babycare-doktor-raporu.html"
                                Layout.fillWidth: true
                            }
                            Button { text: "Gözat..."; onClicked: reportFileDialog.open() }
                            Button { text: "Son 7 Gün"; onClicked: BabyCare.exportDoctorReportHtml(reportPathField.text, 7) }
                            Button { text: "Son 14 Gün"; highlighted: true; onClicked: BabyCare.exportDoctorReportHtml(reportPathField.text, 14) }
                            Button { text: "Son 30 Gün"; onClicked: BabyCare.exportDoctorReportHtml(reportPathField.text, 30) }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }

            // ================= TAB 5: BABY PROFILES =================
            RowLayout {
                spacing: 12

                NeonCard {
                    Layout.preferredWidth: 300
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8
                        Text { text: "Bebek Profilleri"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: BabyCare.babies
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 58
                                radius: 8
                                color: modelData.id === BabyCare.activeBabyId ? root.bgInput : "transparent"
                                border.color: modelData.id === BabyCare.activeBabyId ? root.accentPrimary : root.borderSubtle
                                border.width: 1
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: BabyCare.selectBaby(modelData.id)
                                }
                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 2
                                    Text { text: modelData.name; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                                    Text { text: modelData.ageLabel; color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }

                NeonCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 10
                    cardBorderColor: root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        Text { text: "Aktif Profili Düzenle veya Yeni Bebek Ekle"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }

                        GridLayout {
                            columns: 2
                            columnSpacing: 12
                            rowSpacing: 8
                            Layout.fillWidth: true

                            Text { text: "Bebek Adı:"; color: root.textMuted }
                            TextField { id: profName; text: BabyCare.activeBaby.name || ""; Layout.fillWidth: true }

                            Text { text: "Doğum Tarihi (YYYY-AA-GG):"; color: root.textMuted }
                            TextField { id: profBirth; text: BabyCare.activeBaby.birthDate || ""; Layout.fillWidth: true }

                            Text { text: "Tahmini Doğum Tarihi (Prematüre):"; color: root.textMuted }
                            TextField { id: profDue; text: BabyCare.activeBaby.dueDate || ""; placeholderText: "İsteğe bağlı (düzeltilmiş yaş için)"; Layout.fillWidth: true }

                            Text { text: "Cinsiyet (WHO Referansı):"; color: root.textMuted }
                            ComboBox {
                                id: profSex
                                model: ["Erkek (boy)", "Kız (girl)"]
                                currentIndex: (BabyCare.activeBaby.sex === "girl") ? 1 : 0
                                Layout.fillWidth: true
                            }

                            Text { text: "Kan Grubu:"; color: root.textMuted }
                            TextField { id: profBlood; text: BabyCare.activeBaby.bloodType || ""; Layout.fillWidth: true }

                            Text { text: "Alerjiler:"; color: root.textMuted }
                            TextField { id: profAllergies; text: BabyCare.activeBaby.allergies || ""; Layout.fillWidth: true }

                            Text { text: "Doktor / Acil Notları:"; color: root.textMuted }
                            TextField { id: profDoctor; text: BabyCare.activeBaby.doctorNotes || ""; Layout.fillWidth: true }
                        }

                        RowLayout {
                            spacing: 10
                            Button {
                                text: "Aktif Profili Güncelle"
                                highlighted: true
                                onClicked: BabyCare.updateBabyProfile(
                                    BabyCare.activeBabyId,
                                    profName.text,
                                    profBirth.text,
                                    profDue.text,
                                    profSex.currentIndex === 1 ? "girl" : "boy",
                                    profBlood.text,
                                    profAllergies.text,
                                    profDoctor.text)
                            }
                            Button {
                                text: "Yeni Bebek Olarak Ekle"
                                onClicked: BabyCare.addBabyProfile(
                                    profName.text,
                                    profBirth.text,
                                    profDue.text,
                                    profSex.currentIndex === 1 ? "girl" : "boy",
                                    profBlood.text,
                                    profAllergies.text,
                                    profDoctor.text)
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }

        // Footer status bar
        Text {
            text: BabyCare.statusMessage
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
                source: "qrc:/icons/zethropol-baby-care.png"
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
                text: "Zethropol BabyCare"
                color: "#F0F4FF"
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Beslenme · Uyku · Gelişim · Ebeveynler Arası Kayıt Paylaşımı"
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

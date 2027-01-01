import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    objectName: "maestroMainWindow"
    visible: true
    width: 1180
    height: 780
    minimumWidth: 900
    minimumHeight: 620
    title: "Zethropol Maestro — Kişisel Yaşam Koçu & Ekosistem Orkestratörü"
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
            accentCyan: "#38BDF8", accentText: "#06101D", shadowColor: "#5938BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgHeader: "#20170E", bgCard: "#231910", bgCardAlt: "#2B1F14",
            borderSubtle: "#4A3522", textPrimary: "#FEF3C7", textSecondary: "#D6B892",
            accentCyan: "#F59E0B", accentText: "#1A1106", shadowColor: "#59F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgHeader: "#323C4A", bgCard: "#36404E", bgCardAlt: "#252C36",
            borderSubtle: "#485466", textPrimary: "#E2E7EE", textSecondary: "#A5B2C4",
            accentCyan: "#5BA8B8", accentText: "#142029", shadowColor: "#595BA8B8"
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
    readonly property color accentCyan: activeTheme.accentCyan
    readonly property color accentText: activeTheme.accentText
    readonly property color shadowColor: activeTheme.shadowColor
    readonly property color accentViolet: "#A855F7"
    readonly property color accentGold: "#F5A623"
    readonly property color accentEmerald: "#22C55E"
    readonly property color accentDanger: "#EF4444"

    property int activeTab: 0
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

    Shortcut {
        sequences: [StandardKey.Refresh, "F5"]
        onActivated: Maestro.refreshEcosystemPulse()
    }

    FileDialog {
        id: exportMdDialog
        title: "Haftalık Özeti Markdown Olarak Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["Markdown (*.md)"]
        onAccepted: Maestro.exportWeeklySummaryMarkdown(selectedFile)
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
            if (root.pendingDeleteKind === "task") Maestro.deleteTask(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "habit") Maestro.deleteHabit(root.pendingDeleteId)
            root.pendingDeleteKind = ""; root.pendingDeleteId = ""; root.pendingDeleteTitle = ""
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Header & 5-Tab Navigation
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: topCol.implicitHeight + 20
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
                id: topCol
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Image {
                        source: "qrc:/icons/zethropol-maestro.png"
                        Layout.preferredWidth: 36
                        Layout.preferredHeight: 36
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        RowLayout {
                            spacing: 8
                            Text {
                                text: "Zethropol Maestro"
                                color: root.textPrimary
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: root.borderSubtle
                                implicitWidth: mVerLbl.implicitWidth + 12
                                implicitHeight: 20
                                Text { id: mVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accentCyan; font.pixelSize: 10; font.bold: true }
                            }
                        }
                        Text {
                            text: "Yaşam Dengesi: " + Maestro.coachSummary.balanceScore + "/100"
                                  + " • Su: " + Maestro.todayCheckIn.waterMl + "/" + Maestro.todayCheckIn.waterGoalMl + " ml"
                                  + " • Odak: " + Maestro.todayFocusMinutes + " dk"
                                  + (Maestro.statusMessage.length > 0 ? (" • " + Maestro.statusMessage) : "")
                            color: root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ComboBox {
                        id: maestroThemeCombo
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                        implicitWidth: 122
                        font.pixelSize: 11
                        onActivated: uiSettings.themeName = currentText
                    }

                    Button {
                        text: "+250 ml Su"
                        font.pixelSize: 11
                        onClicked: Maestro.addWaterMl(250)
                    }

                    Button {
                        text: "Ekosistemi Yenile"
                        font.pixelSize: 11
                        onClicked: Maestro.refreshEcosystemPulse()
                    }

                    CheckBox {
                        id: notifyToggle
                        checked: Maestro.desktopNotificationsEnabled
                        onToggled: Maestro.desktopNotificationsEnabled = checked
                        contentItem: Text {
                            leftPadding: notifyToggle.indicator.width + 6
                            text: "Bildirimler"
                            color: root.textSecondary
                            font.pixelSize: 11
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        text: "Test"
                        font.pixelSize: 11
                        onClicked: Maestro.sendTestNotification()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { title: "Günlük Koçluk & Plan", idx: 0 },
                            { title: "Yaşam Çarkı & Uygulamalar", idx: 1 },
                            { title: "Beslenme & Uyku", idx: 2 },
                            { title: "Bilişsel Odak & Alışkanlık", idx: 3 },
                            { title: "Haftalık Yansıtma", idx: 4 }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool selected: root.activeTab === modelData.idx
                            Layout.fillWidth: true
                            implicitHeight: 34
                            radius: 8
                            color: selected ? root.accentCyan : root.bgCardAlt
                            border.width: 1
                            border.color: selected ? root.accentCyan : root.borderSubtle
                            layer.enabled: selected
                            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 3; shadowColor: root.shadowColor }

                            Text {
                                anchors.centerIn: parent
                                text: modelData.title
                                color: selected ? root.accentText : root.textPrimary
                                font.pixelSize: 11
                                font.bold: selected
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.activeTab = modelData.idx
                            }
                        }
                    }
                }
            }
        }

        // Main Stack
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeTab

            // TAB 0: Daily Coaching & Orchestrated Plan
            ScrollView {
                id: coachScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    id: coachColumn
                    objectName: "coachColumn"
                    width: coachScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Coach Advice Banner
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: advCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentCyan
                        layer.enabled: true
                        layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                        ColumnLayout {
                            id: advCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Günün Maestro Yönlendirmesi"; color: root.accentCyan; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                Text { text: "Genel Denge: " + Maestro.coachSummary.balanceScore + " / 100"; color: root.accentCyan; font.pixelSize: 13; font.bold: true }
                            }
                            Text {
                                text: Maestro.coachSummary.advice
                                color: root.textPrimary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // Morning/Daily Check-In Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: ciCol.implicitHeight + 20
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
                            id: ciCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 8

                            Text { text: "Günlük Check-in (Uyku, Enerji & Niyet)"; color: root.accentCyan; font.pixelSize: 13; font.bold: true }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Label { text: "Uyku (sa):"; color: root.textSecondary }
                                TextField { id: ciSleep; Layout.preferredWidth: 64; text: Maestro.todayCheckIn.sleepHours.toFixed(1) }
                                Label { text: "Enerji (1-5):"; color: root.textSecondary }
                                SpinBox { id: ciEnergy; from: 1; to: 5; value: Maestro.todayCheckIn.energyLevel }
                                ComboBox { id: ciMood; Layout.preferredWidth: 130; model: ["Dengeli", "Enerjik", "Odaklı", "Yorgun", "Stresli"] }
                                TextField { id: ciIntent; Layout.fillWidth: true; placeholderText: "Bugünün tek ana niyeti..."; text: Maestro.todayCheckIn.mainIntention }
                                Button {
                                    text: "Kaydet"
                                    onClicked: Maestro.updateTodayCheckIn(Number(ciSleep.text) || 7.5, ciEnergy.value, ciMood.currentText, ciIntent.text)
                                }
                            }
                        }
                    }

                    // Smart Daily To-Do List (Auto-Orchestrated + Custom)
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Gündelik Yapılacaklar (Ekosistem + Kişisel)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                        Button { text: "+ Özel Görev Ekle"; onClicked: addTaskDialog.open() }
                    }

                    Repeater {
                        model: Maestro.dailyTasks
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: tRow.implicitHeight + 16
                            radius: 10
                            color: modelData.done ? root.bgCardAlt : root.bgCard
                            border.width: 1
                            border.color: modelData.done ? root.accentEmerald : root.borderSubtle

                            RowLayout {
                                id: tRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                CheckBox {
                                    checked: modelData.done
                                    onToggled: Maestro.toggleTaskDone(modelData.id)
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1
                                    Text {
                                        text: modelData.title
                                        color: modelData.done ? root.textSecondary : root.textPrimary
                                        font.pixelSize: 13
                                        font.strikeout: modelData.done
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.axis + (modelData.autoGenerated ? " • Maestro Otomatik Öneri" : " • Kişisel Görev")
                                        color: root.accentCyan
                                        font.pixelSize: 10
                                    }
                                }

                                Button {
                                    visible: modelData.linkedAppBinary.length > 0
                                    text: modelData.linkedAppLabel + " Aç →"
                                    onClicked: Maestro.launchEcosystemApp(modelData.linkedAppBinary)
                                }
                                Button {
                                    text: "Sil"
                                    onClicked: {
                                        root.pendingDeleteKind = "task"
                                        root.pendingDeleteId = modelData.id
                                        root.pendingDeleteTitle = modelData.title
                                        confirmDeleteDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 1: Wheel of Life & Ecosystem Pulse
            ScrollView {
                id: wheelScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: wheelScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    Text { text: "5 Eksenli Yaşam Çarkı (Canlı Denge Puanları)"; color: root.accentCyan; font.pixelSize: 15; font.bold: true }

                    Repeater {
                        model: Maestro.wheelOfLife
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: wCol.implicitHeight + 18
                            radius: 10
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
                                id: wCol
                                anchors.fill: parent
                                anchors.margins: 9
                                spacing: 5

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: modelData.axis; color: root.textPrimary; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                    Text { text: modelData.detail; color: root.textSecondary; font.pixelSize: 11 }
                                    Text { text: modelData.score + " / 100"; color: modelData.score >= 70 ? root.accentEmerald : root.accentCyan; font.pixelSize: 13; font.bold: true }
                                }
                                ProgressBar { Layout.fillWidth: true; from: 0; to: 100; value: modelData.score }
                            }
                        }
                    }

                    Text { text: "Bağlı Zethropol Ekosistem Uygulamaları"; color: root.accentCyan; font.pixelSize: 15; font.bold: true; Layout.topMargin: 6 }

                    Repeater {
                        model: Maestro.ecosystemApps
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: eaRow.implicitHeight + 18
                            radius: 10
                            color: root.bgCardAlt
                            border.width: 1
                            border.color: modelData.installed ? root.accentCyan : root.borderSubtle

                            RowLayout {
                                id: eaRow
                                anchors.fill: parent
                                anchors.margins: 9
                                spacing: 10
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text { text: modelData.name + " — " + modelData.role; color: root.textPrimary; font.pixelSize: 13; font.bold: true }
                                    Text { text: modelData.summary; color: root.textSecondary; font.pixelSize: 11 }
                                }
                                Button {
                                    text: modelData.installed ? "Aç →" : "Kurulu Değil"
                                    enabled: modelData.installed
                                    onClicked: Maestro.launchEcosystemApp(modelData.binary)
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 2: Nutrition, Hydration & Sleep Rhythm
            ScrollView {
                id: nutriScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: nutriScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Water Tracker
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: wtCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentCyan
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: wtCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Günlük Hidrasyon (Su Takibi)"; color: root.accentCyan; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                Text { text: Maestro.todayCheckIn.waterMl + " / " + Maestro.todayCheckIn.waterGoalMl + " ml"; color: root.textPrimary; font.pixelSize: 14; font.bold: true }
                            }
                            ProgressBar { Layout.fillWidth: true; from: 0; to: 1; value: Maestro.todayCheckIn.waterProgress }
                            RowLayout {
                                spacing: 8
                                Button { text: "+250 ml (1 Bardak)"; onClicked: Maestro.addWaterMl(250) }
                                Button { text: "+500 ml (Şişe)"; onClicked: Maestro.addWaterMl(500) }
                                Button { text: "−250 ml"; onClicked: Maestro.addWaterMl(-250) }
                                Item { Layout.fillWidth: true }
                                Button { text: "RecipeBook →"; onClicked: Maestro.launchEcosystemApp("zethropol-recipe-book") }
                                Button { text: "FermentLab →"; onClicked: Maestro.launchEcosystemApp("zethropol-ferment-lab") }
                            }
                        }
                    }

                    // Daily Nutrition Balance Checks
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: nbCol.implicitHeight + 22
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
                            id: nbCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            Text { text: "Günlük Yeme-İçme Dengesi Kontrolü"; color: root.accentCyan; font.pixelSize: 14; font.bold: true }
                            CheckBox { checked: Maestro.todayCheckIn.nutriProtein; onToggled: Maestro.toggleNutritionCheck("protein"); text: "Yeterli kaliteli protein öğünü aldım" }
                            CheckBox { checked: Maestro.todayCheckIn.nutriVeggies; onToggled: Maestro.toggleNutritionCheck("veggies"); text: "Renkli sebze / lif tükettim" }
                            CheckBox { checked: Maestro.todayCheckIn.nutriFermented; onToggled: Maestro.toggleNutritionCheck("fermented"); text: "Fermente / probiyotik gıda (yoğurt, kefir, turşu vb.) tükettim" }
                            CheckBox { checked: Maestro.todayCheckIn.nutriLowSugar; onToggled: Maestro.toggleNutritionCheck("lowSugar"); text: "İşlenmiş şeker & aşırı atıştırmalıktan kaçındım" }
                        }
                    }

                    // Caffeine Cutoff & Sleep Rhythm
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: cafCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: Maestro.todayCheckIn.pastCaffeineCutoff ? root.accentGold : root.borderSubtle
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: cafCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Kafein Kesim Saati & Uyku Koruması"; color: root.textPrimary; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                Button { text: "−1 sa"; onClicked: Maestro.setCaffeineCutoffHour(Maestro.todayCheckIn.caffeineCutoffHour - 1) }
                                Text { text: Maestro.todayCheckIn.caffeineCutoffHour + ":00"; color: root.accentGold; font.pixelSize: 14; font.bold: true }
                                Button { text: "+1 sa"; onClicked: Maestro.setCaffeineCutoffHour(Maestro.todayCheckIn.caffeineCutoffHour + 1) }
                            }
                            Text {
                                text: Maestro.todayCheckIn.pastCaffeineCutoff
                                    ? "Uyarı: Kafein kesim saatini geçtin! Derin uyku kalitesi için bundan sonra bitki çayı veya su tercih et."
                                    : "Kafein penceresindesin; uyku kaliteni korumak için " + Maestro.todayCheckIn.caffeineCutoffHour + ":00 sonrasında kafeini kes."
                                color: Maestro.todayCheckIn.pastCaffeineCutoff ? root.accentGold : root.textSecondary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 3: Cognitive Focus & Habit Streaks
            ScrollView {
                id: focusScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: focusScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Deep Work / Pomodoro Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: dwCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: Maestro.focusRunning ? root.accentViolet : root.borderSubtle
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: dwCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Bilişsel Kapasite — Derin Odak (Deep Work) Zamanlayıcısı"; color: root.accentCyan; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                Text { text: Maestro.focusPhase + " • Bugün: " + Maestro.todayFocusMinutes + " dk"; color: root.textSecondary; font.pixelSize: 12 }
                                Text { text: Maestro.focusDisplay; color: root.accentCyan; font.pixelSize: 22; font.bold: true }
                            }

                            RowLayout {
                                spacing: 8
                                Button { text: "Pomodoro 25/5"; onClicked: Maestro.startFocusTimer(25, 5) }
                                Button { text: "Derin Odak 50/10"; onClicked: Maestro.startFocusTimer(50, 10) }
                                Button { text: "Hızlı Sprint 15 dk"; onClicked: Maestro.startFocusTimer(15, 3) }
                                Item { Layout.fillWidth: true }
                                Button { visible: Maestro.focusRemainingSeconds > 0; text: Maestro.focusRunning ? "Duraklat" : "Devam"; onClicked: Maestro.toggleFocusPause() }
                                Button { visible: Maestro.focusRemainingSeconds > 0; text: "Sıfırla"; onClicked: Maestro.stopFocusTimer() }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Alışkanlık Zinciri (Streak Takibi)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                        Button { text: "+ Alışkanlık Ekle"; onClicked: addHabitDialog.open() }
                    }

                    Repeater {
                        model: Maestro.habits
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: hRow.implicitHeight + 16
                            radius: 10
                            color: root.bgCard
                            border.width: 1
                            border.color: modelData.doneToday ? root.accentEmerald : root.borderSubtle
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.72
                                shadowVerticalOffset: 4
                                shadowColor: root.shadowColor
                            }

                            RowLayout {
                                id: hRow
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 10
                                CheckBox {
                                    checked: modelData.doneToday
                                    onToggled: Maestro.toggleHabitToday(modelData.id)
                                }
                                Text { text: modelData.title; color: root.textPrimary; font.pixelSize: 13; Layout.fillWidth: true }
                                Text { text: modelData.axis; color: root.accentCyan; font.pixelSize: 11 }
                                Text { text: "Seri: " + modelData.streak + " gün"; color: root.accentCyan; font.pixelSize: 12; font.bold: true }
                                Button {
                                    text: "Sil"
                                    onClicked: {
                                        root.pendingDeleteKind = "habit"
                                        root.pendingDeleteId = modelData.id
                                        root.pendingDeleteTitle = modelData.title
                                        confirmDeleteDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 4: Weekly Reflection & Coach Boundaries
            ScrollView {
                id: refScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: refScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: bndTxt.implicitHeight + 16
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.borderSubtle
                        Text {
                            id: bndTxt
                            anchors.fill: parent
                            anchors.margins: 8
                            text: "Yaşam Koçluğu Sınır Notu: Zethropol Maestro günlük alışkanlık, denge ve planlama asistanıdır; psikolojik terapi veya tıbbi teşhis/tedavi yerine geçmez."
                            color: root.textSecondary
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: newRefCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentCyan
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: newRefCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Haftalık Yansıtma Ekle"; color: root.accentCyan; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
                                Button { text: "Özeti Dışa Aktar (.md)"; onClicked: exportMdDialog.open() }
                            }
                            TextField { id: refGood; Layout.fillWidth: true; placeholderText: "Bu hafta ne iyi gitti?" }
                            TextField { id: refBlock; Layout.fillWidth: true; placeholderText: "Nerede tıkandım veya zorlandım?" }
                            TextField { id: refNext; Layout.fillWidth: true; placeholderText: "Gelecek haftanın tek büyük odağı nedir?" }
                            Button {
                                text: "Yansıtmayı Kaydet"
                                onClicked: {
                                    Maestro.addWeeklyReflection(refGood.text, refBlock.text, refNext.text)
                                    refGood.text = ""
                                    refBlock.text = ""
                                    refNext.text = ""
                                }
                            }
                        }
                    }

                    Repeater {
                        model: Maestro.weeklyReflections
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: rItemCol.implicitHeight + 18
                            radius: 10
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
                                id: rItemCol
                                anchors.fill: parent
                                anchors.margins: 9
                                spacing: 4
                                Text { text: modelData.dateIso + " • Yaşam Dengesi: " + modelData.balanceScore + "/100"; color: root.accentCyan; font.pixelSize: 12; font.bold: true }
                                Text { visible: modelData.wentWell.length > 0; text: "İyi giden: " + modelData.wentWell; color: root.accentEmerald; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { visible: modelData.blockedBy.length > 0; text: "Zorlayan: " + modelData.blockedBy; color: root.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { visible: modelData.nextWeekFocus.length > 0; text: "Gelecek Odak: " + modelData.nextWeekFocus; color: root.accentCyan; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }
        }
    }

    // Dialog: Add Custom Task
    Dialog {
        id: addTaskDialog
        modal: true
        anchors.centerIn: parent
        width: 440
        title: "Günlük Görev Ekle"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: ntTitle; Layout.fillWidth: true; placeholderText: "Görev başlığı" }
            ComboBox { id: ntAxis; Layout.fillWidth: true; model: ["Düzen", "Fiziksel", "Bilişsel", "Beslenme", "Öz Bakım"] }
        }
        onAccepted: {
            Maestro.addCustomTask(ntTitle.text, ntAxis.currentText, "")
            ntTitle.text = ""
        }
    }

    // Dialog: Add Habit
    Dialog {
        id: addHabitDialog
        modal: true
        anchors.centerIn: parent
        width: 420
        title: "Yeni Alışkanlık Ekle"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: nhTitle; Layout.fillWidth: true; placeholderText: "Alışkanlık adı (örn. Sabah 10 dk esneme)" }
            ComboBox { id: nhAxis; Layout.fillWidth: true; model: ["Fiziksel", "Bilişsel", "Beslenme", "Öz Bakım", "Düzen"] }
        }
        onAccepted: {
            Maestro.addHabit(nhTitle.text, nhAxis.currentText)
            nhTitle.text = ""
        }
    }

    // Animated Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 999
        color: root.bgCanvas
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                source: "qrc:/icons/zethropol-maestro.png"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 215
                Layout.preferredHeight: 215
                fillMode: Image.PreserveAspectFit
                smooth: true
                scale: 0.86

                NumberAnimation on scale {
                    from: 0.84
                    to: 1.0
                    duration: 520
                    easing.type: Easing.OutBack
                    running: true
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Zethropol Maestro"
                color: root.textPrimary
                font.pixelSize: 24
                font.bold: true
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Kişisel Yaşam Koçu & Ekosistem Orkestratörü"
                color: root.accentGold
                font.pixelSize: 13
            }
        }

        SequentialAnimation {
            running: true
            PauseAnimation { duration: 950 }
            NumberAnimation {
                target: splashOverlay
                property: "opacity"
                from: 1.0
                to: 0.0
                duration: 380
                easing.type: Easing.InOutQuad
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: splashOverlay.opacity = 0.0
        }
    }
}

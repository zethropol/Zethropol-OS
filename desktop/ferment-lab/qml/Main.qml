import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "fermentLabMainWindow"
    visible: true
    width: 1120
    height: 760
    minimumWidth: 860
    minimumHeight: 600
    title: "Zethropol FermentLab v0.2.0 — Fermantasyon & Gıda Güvenliği Stüdyosu"

    // 0 = Neon Navy (default), 1 = Amber Night, 2 = Slate Mist
    property int themeMode: 0
    readonly property bool amberMode: themeMode === 1
    readonly property bool slateMode: themeMode === 2
    Settings {
        category: "Appearance"
        property alias themeMode: root.themeMode
    }

    readonly property color bgCanvas: slateMode ? "#2C3440" : (amberMode ? "#070606" : "#070C18")
    readonly property color bgGradMid: slateMode ? "#313A47" : (amberMode ? "#120D0B" : "#0B1326")
    readonly property color bgCard: slateMode ? "#36404E" : (amberMode ? "#140F0D" : "#0E172A")
    readonly property color bgCardAlt: slateMode ? "#252C36" : (amberMode ? "#1B1412" : "#101D38")
    readonly property color borderSubtle: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#2E38BDF8")
    readonly property color themeShadow: slateMode ? "#47141A22" : (amberMode ? "#4AD97706" : "#4238BDF8")
    readonly property color textPrimary: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#F8FAFC")
    readonly property color textSecondary: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#94A3B8")
    readonly property color accentAmber: slateMode ? "#D6AE68" : "#F5A623"
    readonly property color accentViolet: slateMode ? "#8A80B8" : "#8B5CF6"
    readonly property color accentCyan: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color accentEmerald: slateMode ? "#63B08D" : "#10B981"
    readonly property color accentDanger: slateMode ? "#CF7474" : "#EF4444"

    color: bgCanvas

    background: Rectangle {
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.bgCanvas }
            GradientStop { position: 0.5; color: root.bgGradMid }
            GradientStop { position: 1.0; color: root.bgCanvas }
        }
    }

    component NeonCard: Rectangle {
        id: ncard
        property color cardBorderColor: root.borderSubtle
        property color cardShadowColor: root.themeShadow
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
                GradientStop { position: 0.0; color: root.bgCard }
                GradientStop { position: 1.0; color: root.bgCardAlt }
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

    property int activeTab: 0
    property string obsTargetBatchId: ""
    property string obsTargetBatchName: ""
    property string obsPhotoPath: ""
    property string finishTargetBatchId: ""
    property string finishTargetBatchName: ""
    property string pendingDeleteType: ""
    property string pendingDeleteId: ""
    property string pendingDeleteName: ""

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Header & Navigation with Neon Drop-Shadow
        Item {
            Layout.fillWidth: true
            implicitHeight: headerLayout.implicitHeight + 36

            Rectangle {
                id: headerBg
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: 12
                anchors.bottomMargin: 4
                radius: 14
                color: "#0E172A"
                border.width: 1
                border.color: "#3838BDF8"
            }

            MultiEffect {
                source: headerBg
                anchors.fill: headerBg
                z: -1
                shadowEnabled: true
                shadowColor: "#4838BDF8"
                shadowBlur: 0.75
                shadowVerticalOffset: 5
                shadowHorizontalOffset: 0
            }

            ColumnLayout {
                id: headerLayout
                anchors.fill: headerBg
                anchors.margins: 12
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Image {
                        source: "qrc:/icons/zethropol-ferment-lab.png"
                        Layout.preferredWidth: 38
                        Layout.preferredHeight: 38
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            spacing: 8
                            Text {
                                text: "Zethropol FermentLab"
                                color: root.textPrimary
                                font.pixelSize: 19
                                font.bold: true
                            }
                            Rectangle {
                                radius: 10
                                color: "#1F38BDF8"
                                border.color: "#6638BDF8"
                                implicitHeight: 20
                                implicitWidth: flVerLbl.implicitWidth + 14
                                Text {
                                    id: flVerLbl
                                    anchors.centerIn: parent
                                    text: "v0.2.0"
                                    color: "#7DD3FC"
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }
                        Text {
                            text: "Aktif: " + FermentLab.activeBatchCount
                                  + " kavanoz • Uyarı: " + FermentLab.dueAlertCount
                                  + (FermentLab.statusMessage.length > 0 ? (" • " + FermentLab.statusMessage) : "")
                            color: FermentLab.dueAlertCount > 0 ? root.accentAmber : root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ComboBox {
                        id: themeSelectorCombo
                        Layout.preferredWidth: 124
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: root.themeMode
                        onActivated: root.themeMode = currentIndex
                    }

                    Button {
                        text: "Yedekle"
                        onClicked: exportJsonDialog.open()
                    }
                    Button {
                        text: "Geri Yükle"
                        onClicked: importJsonDialog.open()
                    }
                    Button {
                        text: "Günlük (.md)"
                        onClicked: exportMdDialog.open()
                    }

                    CheckBox {
                        id: notifyToggle
                        checked: FermentLab.desktopNotificationsEnabled
                        onToggled: FermentLab.desktopNotificationsEnabled = checked
                        contentItem: Text {
                            leftPadding: notifyToggle.indicator.width + 6
                            text: "Masaüstü Bildirimi"
                            color: root.textSecondary
                            font.pixelSize: 11
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        text: "Bildirim Test"
                        font.pixelSize: 11
                        onClicked: FermentLab.sendTestNotification()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { title: "Aktif Süreçler", idx: 0 },
                            { title: "Günlük & Arşiv", idx: 1 },
                            { title: "Hesaplayıcılar", idx: 2 },
                            { title: "Reçeteler", idx: 3 },
                            { title: "Gıda Güvenliği", idx: 4 }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool selected: root.activeTab === modelData.idx
                            Layout.fillWidth: true
                            implicitHeight: 34
                            radius: 8
                            color: selected ? root.accentAmber : root.bgCardAlt
                            border.width: 1
                            border.color: selected ? root.accentAmber : root.borderSubtle

                            Text {
                                anchors.centerIn: parent
                                text: modelData.title
                                color: selected ? "#090D18" : root.textPrimary
                                font.pixelSize: 12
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

        // Main Tab Content
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeTab

            // TAB 0: Active Batches + Sourdough Starter Special Mode
            ScrollView {
                id: activeScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    id: activeTabColumn
                    objectName: "activeTabColumn"
                    width: activeScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Sourdough Starter Special Mode Section
                    NeonCard {
                        Layout.fillWidth: true
                        implicitHeight: starterCol.implicitHeight + 24
                        radius: 12
                        cardBorderColor: root.accentViolet

                        ColumnLayout {
                            id: starterCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "Ekşi Maya Özel Modu (Sürekli Ana Maya Bakımı)"
                                    color: root.accentAmber
                                    font.pixelSize: 14
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                Button {
                                    text: "+ Ana Maya Ekle"
                                    onClicked: addStarterDialog.open()
                                }
                            }

                            Text {
                                visible: FermentLab.starters.length === 0
                                text: "Henüz kayıtlı ana ekşi maya yok. Sürekli besleme döngüsü (Oda 12/24 sa veya Buzdolabı 7 gün) için '+ Ana Maya Ekle' butonunu kullanabilirsin."
                                color: root.textSecondary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            Repeater {
                                model: FermentLab.starters
                                delegate: NeonCard {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    implicitHeight: sRow.implicitHeight + 18
                                    radius: 8
                                    color: root.bgCardAlt
                                    cardBorderColor: modelData.feedDue ? root.accentDanger : root.borderSubtle

                                    ColumnLayout {
                                        id: sRow
                                        anchors.fill: parent
                                        anchors.margins: 9
                                        spacing: 6

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8

                                            Text {
                                                text: modelData.name + " (" + modelData.flourType + ")"
                                                color: root.textPrimary
                                                font.pixelSize: 13
                                                font.bold: true
                                                Layout.fillWidth: true
                                            }
                                            Text {
                                                text: modelData.modeLabel + " • Oran: " + modelData.ratio + " • %" + modelData.hydrationPct
                                                color: root.accentCyan
                                                font.pixelSize: 11
                                            }
                                            Text {
                                                text: modelData.remainingText
                                                color: modelData.feedDue ? root.accentDanger : root.accentEmerald
                                                font.pixelSize: 11
                                                font.bold: true
                                            }
                                        }

                                        ProgressBar {
                                            Layout.fillWidth: true
                                            from: 0
                                            to: 1
                                            value: modelData.progress
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8

                                            Text {
                                                text: "Son besleme: " + modelData.lastFedText + " (" + modelData.elapsedText + " önce) • Toplam besleme: #" + modelData.feedCount
                                                color: root.textSecondary
                                                font.pixelSize: 11
                                                Layout.fillWidth: true
                                            }

                                            Button {
                                                text: "Besledim"
                                                onClicked: FermentLab.feedStarter(modelData.id, modelData.ratio, modelData.peakRiseMultiplier, "")
                                            }
                                            Button {
                                                text: modelData.mode === "fridge" ? "Oda Moduna Al" : "Buzdolabı Uyku"
                                                onClicked: FermentLab.setStarterMode(modelData.id, modelData.mode === "fridge" ? "room" : "fridge")
                                            }
                                            Button {
                                                text: "Sil"
                                                onClicked: {
                                                    root.pendingDeleteType = "starter"
                                                    root.pendingDeleteId = modelData.id
                                                    root.pendingDeleteName = modelData.name
                                                    deleteConfirmDialog.open()
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Active Batches Header
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Aktif Fermantasyon Tezgâhı"
                            color: root.textPrimary
                            font.pixelSize: 15
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Button {
                            text: "+ Özel Parti Başlat"
                            onClicked: customBatchDialog.open()
                        }
                        Button {
                            text: "Reçeteden Başlat →"
                            onClicked: root.activeTab = 3
                        }
                    }

                    NeonCard {
                        visible: FermentLab.activeBatches.length === 0
                        Layout.fillWidth: true
                        implicitHeight: 84
                        radius: 10
                        cardBorderColor: root.borderSubtle

                        Text {
                            anchors.centerIn: parent
                            text: "Şu an aktif fermantasyon partisi yok. 'Reçeteler' sekmesinden tek tıkla yeni bir kavanoz başlatabilirsin."
                            color: root.textSecondary
                            font.pixelSize: 12
                        }
                    }

                    Repeater {
                        model: FermentLab.activeBatches
                        delegate: NeonCard {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: batchCol.implicitHeight + 24
                            radius: 12
                            cardBorderColor: (modelData.stageDue || modelData.burpDue) ? root.accentAmber : root.borderSubtle

                            ColumnLayout {
                                id: batchCol
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Rectangle {
                                        implicitWidth: catTxt.implicitWidth + 14
                                        implicitHeight: 22
                                        radius: 6
                                        color: root.accentViolet
                                        Text {
                                            id: catTxt
                                            anchors.centerIn: parent
                                            text: modelData.category
                                            color: "#FFFFFF"
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }

                                    Text {
                                        text: modelData.name
                                        color: root.textPrimary
                                        font.pixelSize: 14
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }

                                    Text {
                                        text: "Aşama " + (modelData.currentStageIndex + 1) + "/" + modelData.stageCount + ": " + modelData.currentStageName
                                        color: root.accentCyan
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12

                                    Text {
                                        text: "Ortam: " + modelData.ambientTempC.toFixed(1) + "°C (İdeal: " + modelData.idealTempC.toFixed(0) + "°C)"
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                    }
                                    Text {
                                        text: "Geçen: " + modelData.elapsedText + " / Hedef: " + modelData.adjustedTargetText
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        text: modelData.burpDue ? "GAZ AL!" : modelData.remainingText
                                        color: (modelData.stageDue || modelData.burpDue) ? root.accentAmber : root.accentEmerald
                                        font.pixelSize: 12
                                        font.bold: true
                                    }
                                }

                                ProgressBar {
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 1
                                    value: modelData.progress
                                }

                                Text {
                                    visible: modelData.currentStageNote.length > 0
                                    text: "Not: " + modelData.currentStageNote
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Button {
                                        text: "−1°C"
                                        onClicked: FermentLab.updateBatchTemp(modelData.id, modelData.ambientTempC - 1.0)
                                    }
                                    Button {
                                        text: "+1°C"
                                        onClicked: FermentLab.updateBatchTemp(modelData.id, modelData.ambientTempC + 1.0)
                                    }
                                    Button {
                                        visible: modelData.hasBurpSchedule
                                        text: "Gaz Al (Burp)"
                                        onClicked: FermentLab.recordBurp(modelData.id)
                                    }
                                    Button {
                                        text: "Gözlem Ekle (" + modelData.observationCount + ")"
                                        onClicked: {
                                            root.obsTargetBatchId = modelData.id
                                            root.obsTargetBatchName = modelData.name
                                            obsTempField.text = modelData.ambientTempC.toFixed(1)
                                            obsPhField.text = ""
                                            obsVolField.text = "1.0"
                                            obsTagsField.text = ""
                                            obsNoteField.text = ""
                                            observationDialog.open()
                                        }
                                    }
                                    Item { Layout.fillWidth: true }
                                    Button {
                                        text: modelData.hasNextStage ? "Sonraki Aşama →" : "Tamamla"
                                        onClicked: {
                                            if (modelData.hasNextStage) {
                                                FermentLab.advanceBatchStage(modelData.id)
                                            } else {
                                                root.finishTargetBatchId = modelData.id
                                                root.finishTargetBatchName = modelData.name
                                                finishNoteField.text = ""
                                                finishBatchDialog.open()
                                            }
                                        }
                                    }
                                    Button {
                                        text: "Bitir / Arşiv"
                                        onClicked: {
                                            root.finishTargetBatchId = modelData.id
                                            root.finishTargetBatchName = modelData.name
                                            finishNoteField.text = ""
                                            finishBatchDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 1: Logbook & Batch Archive
            ScrollView {
                id: archiveScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: archiveScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    Text {
                        text: "Süreç Günlüğü & Tamamlanan Partiler"
                        color: root.textPrimary
                        font.pixelSize: 15
                        font.bold: true
                    }

                    NeonCard {
                        visible: FermentLab.archivedBatches.length === 0 && FermentLab.activeBatches.length === 0
                        Layout.fillWidth: true
                        implicitHeight: 80
                        radius: 10
                        cardBorderColor: root.borderSubtle

                        Text {
                            anchors.centerIn: parent
                            text: "Henüz günlük kaydı yok. Aktif partilere gözlem ekledikçe ve partileri tamamladıkça burada birikir."
                            color: root.textSecondary
                            font.pixelSize: 12
                        }
                    }

                    Repeater {
                        model: FermentLab.archivedBatches
                        delegate: NeonCard {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: archCol.implicitHeight + 22
                            radius: 10
                            cardBorderColor: modelData.status === "completed" ? root.accentEmerald : root.accentDanger

                            ColumnLayout {
                                id: archCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.name + " • " + (modelData.status === "completed" ? "Başarılı" : "Başarısız") + " (" + modelData.rating + "/5)"
                                        color: root.textPrimary
                                        font.pixelSize: 13
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.startedAtText + " → " + modelData.finishedAtText
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                    }
                                    Button {
                                        text: "Tekrar Başlat"
                                        onClicked: {
                                            FermentLab.repeatArchivedBatch(modelData.id)
                                            root.activeTab = 0
                                        }
                                    }
                                    Button {
                                        text: "Sil"
                                        onClicked: {
                                            root.pendingDeleteType = "batch"
                                            root.pendingDeleteId = modelData.id
                                            root.pendingDeleteName = modelData.name
                                            deleteConfirmDialog.open()
                                        }
                                    }
                                }

                                Repeater {
                                    model: modelData.observations
                                    delegate: Text {
                                        required property var modelData
                                        text: "• [" + modelData.timeText + "] "
                                              + modelData.tempC.toFixed(1) + "°C"
                                              + (modelData.ph > 0 ? (" • pH " + modelData.ph.toFixed(1)) : "")
                                              + (modelData.volumeMultiplier > 1.01 ? (" • " + modelData.volumeMultiplier.toFixed(1) + "x") : "")
                                              + (modelData.tags.length > 0 ? (" • " + modelData.tags) : "")
                                              + (modelData.note.length > 0 ? (" — " + modelData.note) : "")
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 2: Calculators
            ScrollView {
                id: calcScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: calcScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // 1) Brine Calculator
                    NeonCard {
                        Layout.fillWidth: true
                        implicitHeight: brineCol.implicitHeight + 24
                        radius: 12
                        cardBorderColor: root.borderSubtle

                        property var res: FermentLab.calculateBrine(Number(brineVeg.text) || 0, Number(brineWater.text) || 0, Number(brinePct.text) || 3.0)

                        ColumnLayout {
                            id: brineCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: "1. Salamura (Tuz %) Hesaplayıcı"
                                color: root.accentAmber
                                font.pixelSize: 14
                                font.bold: true
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                Label { text: "Sebze (g):"; color: root.textSecondary }
                                TextField { id: brineVeg; text: "1000"; Layout.preferredWidth: 90 }
                                Label { text: "Su (g/ml):"; color: root.textSecondary }
                                TextField { id: brineWater; text: "800"; Layout.preferredWidth: 90 }
                                Label { text: "Tuz (%):"; color: root.textSecondary }
                                TextField { id: brinePct; text: "3.0"; Layout.preferredWidth: 70 }
                            }
                            Text {
                                text: "Toplam: " + parent.parent.res.totalGrams + " g  →  Gerekli İyotsuz Tuz: " + parent.parent.res.saltGrams + " g (~" + parent.parent.res.approxTeaspoons + " çay kaşığı)"
                                color: root.accentEmerald
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Text {
                                text: parent.parent.res.safetyNote
                                color: root.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // 2) Sourdough Feed Calculator
                    NeonCard {
                        Layout.fillWidth: true
                        implicitHeight: sdCalcCol.implicitHeight + 24
                        radius: 12
                        cardBorderColor: root.borderSubtle

                        property var res: FermentLab.calculateStarterFeed(Number(sdTarget.text) || 150, Number(sdRatio.text) || 2, Number(sdHyd.text) || 100)

                        ColumnLayout {
                            id: sdCalcCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: "2. Ekşi Maya Besleme & Hidrasyon Hesaplayıcı"
                                color: root.accentAmber
                                font.pixelSize: 14
                                font.bold: true
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10
                                Label { text: "Hedef Toplam (g):"; color: root.textSecondary }
                                TextField { id: sdTarget; text: "150"; Layout.preferredWidth: 90 }
                                Label { text: "Oran (1:X:X):"; color: root.textSecondary }
                                TextField { id: sdRatio; text: "2"; Layout.preferredWidth: 70 }
                                Label { text: "Hidrasyon (%):"; color: root.textSecondary }
                                TextField { id: sdHyd; text: "100"; Layout.preferredWidth: 70 }
                            }
                            Text {
                                text: "Maya: " + parent.parent.res.starterGrams + " g  +  Un: " + parent.parent.res.flourGrams + " g  +  Su: " + parent.parent.res.waterGrams + " g  (" + parent.parent.res.ratioLabel + ")"
                                color: root.accentCyan
                                font.pixelSize: 13
                                font.bold: true
                            }
                        }
                    }

                    // 3) Kombucha Scaler
                    NeonCard {
                        Layout.fillWidth: true
                        implicitHeight: komCol.implicitHeight + 24
                        radius: 12
                        cardBorderColor: root.borderSubtle

                        property var res: FermentLab.calculateKombucha(Number(komLiters.text) || 2.0)

                        ColumnLayout {
                            id: komCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: "3. Kombucha Ölçekleyici"
                                color: root.accentAmber
                                font.pixelSize: 14
                                font.bold: true
                            }
                            RowLayout {
                                spacing: 10
                                Label { text: "Hedef Hacim (Litre):"; color: root.textSecondary }
                                TextField { id: komLiters; text: "2.0"; Layout.preferredWidth: 90 }
                            }
                            Text {
                                text: "Su: " + parent.parent.res.waterMl + " ml • Çay: " + parent.parent.res.teaGrams + " g • Şeker: " + parent.parent.res.sugarGrams + " g • Starter Çayı: " + parent.parent.res.starterMl + " ml • 2F Meyve Suyu: ~" + parent.parent.res.secondFermentFruitMl + " ml"
                                color: root.accentEmerald
                                font.pixelSize: 12
                                font.bold: true
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    // 4) Temp -> Duration Estimator
                    NeonCard {
                        Layout.fillWidth: true
                        implicitHeight: tempCol.implicitHeight + 24
                        radius: 12
                        cardBorderColor: root.borderSubtle

                        property var res: FermentLab.estimateTempDuration(Number(estBaseH.text) || 24, Number(estIdealT.text) || 22, Number(estActualT.text) || 19)

                        ColumnLayout {
                            id: tempCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: "4. Sıcaklık → Süre Tahminleyicisi"
                                color: root.accentAmber
                                font.pixelSize: 14
                                font.bold: true
                            }
                            RowLayout {
                                spacing: 10
                                Label { text: "Standart Süre (sa):"; color: root.textSecondary }
                                TextField { id: estBaseH; text: "24"; Layout.preferredWidth: 80 }
                                Label { text: "İdeal (°C):"; color: root.textSecondary }
                                TextField { id: estIdealT; text: "22"; Layout.preferredWidth: 70 }
                                Label { text: "Mevcut Ortam (°C):"; color: root.textSecondary }
                                TextField { id: estActualT; text: "19"; Layout.preferredWidth: 70 }
                            }
                            Text {
                                text: "Tahmini Yeni Süre: " + parent.parent.res.adjustedText + " (Çarpan: " + parent.parent.res.speedFactor + "x)"
                                color: root.accentCyan
                                font.pixelSize: 13
                                font.bold: true
                            }
                            Text {
                                text: parent.parent.res.note
                                color: root.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 3: Recipes (Builtin + Manual + Web Search & URL Import)
            ScrollView {
                id: recipeScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: recipeScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    // Online Search & Import Bar
                    NeonCard {
                        Layout.fillWidth: true
                        implicitHeight: webRow.implicitHeight + 20
                        radius: 12
                        cardBorderColor: root.accentViolet

                        ColumnLayout {
                            id: webRow
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                TextField {
                                    id: webImportField
                                    Layout.fillWidth: true
                                    placeholderText: "İnternetten fermantasyon tarifi ara (örn. ev yapımı kimchi) veya http/https URL yapıştır..."
                                    onAccepted: FermentLab.searchAndImportRecipe(text)
                                }

                                Button {
                                    text: FermentLab.webImportBusy ? "Aranıyor..." : "İnternetten Ekle"
                                    enabled: !FermentLab.webImportBusy
                                    onClicked: FermentLab.searchAndImportRecipe(webImportField.text)
                                }

                                Button {
                                    text: "+ Elle Reçete Ekle"
                                    onClicked: addRecipeDialog.open()
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                TextField {
                                    Layout.preferredWidth: 220
                                    placeholderText: "Kütüphanede filtrele..."
                                    onTextChanged: FermentLab.recipeSearchQuery = text
                                }

                                Repeater {
                                    model: ["Tümü", "Ekşi Maya", "Yoğurt", "Kefir", "Kombucha", "Turşu", "Sirke & İçecek", "Diğer"]
                                    delegate: Button {
                                        required property string modelData
                                        text: modelData
                                        highlighted: FermentLab.recipeCategoryFilter === modelData
                                        onClicked: FermentLab.recipeCategoryFilter = modelData
                                    }
                                }
                            }
                        }
                    }

                    Repeater {
                        model: FermentLab.recipes
                        delegate: NeonCard {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: recCol.implicitHeight + 22
                            radius: 12
                            cardBorderColor: root.borderSubtle

                            ColumnLayout {
                                id: recCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        text: modelData.title
                                        color: root.textPrimary
                                        font.pixelSize: 14
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: modelData.category + " • " + modelData.idealTempC.toFixed(0) + "°C • " + modelData.totalDurationText
                                        color: root.accentAmber
                                        font.pixelSize: 11
                                    }
                                    Button {
                                        text: "Parti Başlat"
                                        onClicked: {
                                            FermentLab.startBatchFromRecipe(modelData.id, "", modelData.idealTempC, "")
                                            root.activeTab = 0
                                        }
                                    }
                                    Button {
                                        visible: !modelData.builtin
                                        text: "Sil"
                                        onClicked: {
                                            root.pendingDeleteType = "recipe"
                                            root.pendingDeleteId = modelData.id
                                            root.pendingDeleteName = modelData.title
                                            deleteConfirmDialog.open()
                                        }
                                    }
                                }

                                Text {
                                    text: modelData.summary
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Text {
                                    text: "Malzemeler: " + modelData.ingredients.join(" • ")
                                    color: root.accentCyan
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Text {
                                    text: "Aşamalar: " + modelData.stageSummary.join("  →  ")
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 4: Food Safety & Troubleshooting
            ScrollView {
                id: safetyScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: safetyScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    Text {
                        text: "Güvenli Fermantasyon & Kırmızı Bayraklar"
                        color: root.accentAmber
                        font.pixelSize: 15
                        font.bold: true
                    }

                    Repeater {
                        model: FermentLab.safetyGuides
                        delegate: NeonCard {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: sgCol.implicitHeight + 20
                            radius: 10
                            cardBorderColor: modelData.severity === "danger" ? root.accentDanger
                                        : (modelData.severity === "warning" ? root.accentAmber : root.accentCyan)

                            ColumnLayout {
                                id: sgCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 4

                                Text {
                                    text: modelData.title
                                    color: modelData.severity === "danger" ? "#FCA5A5" : root.textPrimary
                                    font.pixelSize: 13
                                    font.bold: true
                                }
                                Text {
                                    text: modelData.summary
                                    color: root.textSecondary
                                    font.pixelSize: 12
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }

                    Text {
                        text: "Sorun Giderme Matrisi"
                        color: root.accentCyan
                        font.pixelSize: 15
                        font.bold: true
                        Layout.topMargin: 6
                    }

                    Repeater {
                        model: FermentLab.troubleshootingGuides
                        delegate: NeonCard {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: tsCol.implicitHeight + 20
                            radius: 10
                            cardBorderColor: root.borderSubtle

                            ColumnLayout {
                                id: tsCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 4

                                Text {
                                    text: modelData.problem
                                    color: root.textPrimary
                                    font.pixelSize: 13
                                    font.bold: true
                                }
                                Text {
                                    text: "Olası Neden: " + modelData.cause
                                    color: root.accentAmber
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: "Çözüm: " + modelData.solution
                                    color: root.accentEmerald
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }
        }
    }

    // Dialog: Add Sourdough Starter (with permanent labels)
    Dialog {
        id: addStarterDialog
        modal: true
        anchors.centerIn: parent
        width: 440
        title: "Yeni Ekşi Maya (Özel Mod)"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label { text: "Maya Adı"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: stName; Layout.fillWidth: true; placeholderText: "Örn. Çavdar Ana Maya"; text: "Ana Ekşi Maya" }
            Label { text: "Un Türü"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: stFlour; Layout.fillWidth: true; placeholderText: "Örn. Tam Buğday + Çavdar"; text: "Tam Buğday + Çavdar" }
            Label { text: "Saklama Modu (room: Oda / fridge: Buzdolabı)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            ComboBox { id: stMode; Layout.fillWidth: true; model: ["room", "fridge"] }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: "Besleme Oranı"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: stRatio; Layout.fillWidth: true; placeholderText: "1:2:2"; text: "1:2:2" }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: "Hidrasyon (%)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: stHyd; Layout.fillWidth: true; placeholderText: "100"; text: "100" }
                }
            }
        }

        onAccepted: FermentLab.addStarter(stName.text, stFlour.text, stMode.currentText, stRatio.text, Number(stHyd.text) || 100, 22.0)
    }

    // Dialog: Custom Batch (with permanent labels)
    Dialog {
        id: customBatchDialog
        modal: true
        anchors.centerIn: parent
        width: 460
        title: "Özel Fermantasyon Partisi Başlat"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label { text: "Parti Adı"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: cbName; Layout.fillWidth: true; placeholderText: "Örn. Acı Biber Sosu #1" }
            Label { text: "Kategori"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            ComboBox { id: cbCat; Layout.fillWidth: true; model: ["Ekşi Maya", "Yoğurt", "Kefir", "Kombucha", "Turşu", "Sirke & İçecek", "Diğer"] }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Ortam (°C)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: cbTemp; Layout.fillWidth: true; text: "22" }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Süre (Saat)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: cbHours; Layout.fillWidth: true; text: "72" }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Gaz Alma (Saat)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: cbBurp; Layout.fillWidth: true; text: "24" }
                }
            }
            Label { text: "Not (İsteğe Bağlı)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: cbNote; Layout.fillWidth: true; placeholderText: "Kavanoz / malzeme notu" }
        }

        onAccepted: FermentLab.startCustomBatch(cbName.text, cbCat.currentText, Number(cbTemp.text) || 22, 22, Number(cbHours.text) || 48, "Birincil Fermantasyon", Number(cbBurp.text) || 0, cbNote.text)
    }

    // Dialog: Add Observation (with permanent labels + photo note)
    Dialog {
        id: observationDialog
        modal: true
        anchors.centerIn: parent
        width: 460
        title: "Gözlem Ekle — " + root.obsTargetBatchName
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Sıcaklık (°C)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: obsTempField; Layout.fillWidth: true; placeholderText: "22" }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "pH (Opsiyonel)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: obsPhField; Layout.fillWidth: true; placeholderText: "4.2" }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Hacim (1x–3x)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: obsVolField; Layout.fillWidth: true; placeholderText: "2.0" }
                }
            }
            Label { text: "Etiketler"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: obsTagsField; Layout.fillWidth: true; placeholderText: "Örn. Güçlü kabarcık, hafif ekşi" }
            Label { text: "Koku / Tat / Doku Notu"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: obsNoteField; Layout.fillWidth: true; placeholderText: "Gözlem detayı" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Button {
                    text: root.obsPhotoPath.length > 0 ? "Fotoğraf Değiştir" : "Fotoğraf Ekle (Opsiyonel)"
                    onClicked: obsPhotoDialog.open()
                }
                Text {
                    text: root.obsPhotoPath.length > 0 ? "✓ Fotoğraf seçildi" : "Fotoğraf seçilmedi"
                    color: root.obsPhotoPath.length > 0 ? root.accentEmerald : root.textSecondary
                    font.pixelSize: 11
                    Layout.fillWidth: true
                }
            }
        }

        onAccepted: {
            FermentLab.addObservation(root.obsTargetBatchId, Number(obsTempField.text) || 22, Number(obsPhField.text) || 0, Number(obsVolField.text) || 1.0, obsTagsField.text, obsNoteField.text, root.obsPhotoPath)
            root.obsPhotoPath = ""
        }
    }

    // Dialog: Finish Batch
    Dialog {
        id: finishBatchDialog
        modal: true
        anchors.centerIn: parent
        width: 420
        title: "Partiyi Arşivle — " + root.finishTargetBatchName
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            CheckBox { id: finishSuccessCheck; checked: true; text: "Başarılı tamamlandı (işaretsizse Başarısız arşivlenir)" }
            Label { text: "Tadım Puanı (1–5)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            SpinBox { id: finishRatingSpin; from: 1; to: 5; value: 5 }
            Label { text: "Kapanış Tadım / Sonuç Notu"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: finishNoteField; Layout.fillWidth: true; placeholderText: "Kapanış notu" }
        }

        onAccepted: FermentLab.finishBatch(root.finishTargetBatchId, finishSuccessCheck.checked, finishRatingSpin.value, finishNoteField.text)
    }

    // Dialog: Add Manual Recipe (with permanent labels)
    Dialog {
        id: addRecipeDialog
        modal: true
        anchors.centerIn: parent
        width: 500
        title: "Elle Yeni Fermantasyon Reçetesi Ekle"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            Label { text: "Reçete Adı"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextField { id: nrTitle; Layout.fillWidth: true; placeholderText: "Örn. Ev Yapımı Lahana Turşusu" }
            Label { text: "Kategori"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            ComboBox { id: nrCat; Layout.fillWidth: true; model: ["Ekşi Maya", "Yoğurt", "Kefir", "Kombucha", "Turşu", "Sirke & İçecek", "Diğer"] }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "İdeal (°C)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: nrTemp; Layout.fillWidth: true; text: "22" }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Toplam Saat"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: nrHours; Layout.fillWidth: true; text: "72" }
                }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 3
                    Label { text: "Gaz Alma (Saat)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
                    TextField { id: nrBurp; Layout.fillWidth: true; text: "24" }
                }
            }
            Label { text: "Malzemeler (Her Satıra Bir Malzeme)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextArea { id: nrIngs; Layout.fillWidth: true; Layout.preferredHeight: 70; placeholderText: "1 kg lahana\n20 g kaya tuzu" }
            Label { text: "Yapılış Adımları (Her Satıra Bir Adım)"; color: root.textSecondary; font.pixelSize: 11; font.bold: true }
            TextArea { id: nrSteps; Layout.fillWidth: true; Layout.preferredHeight: 70; placeholderText: "Lahanayı ince doğrayıp tuzla ovun." }
        }

        onAccepted: FermentLab.addCustomRecipe(nrTitle.text, nrCat.currentText, "", Number(nrTemp.text) || 22, Number(nrHours.text) || 48, nrIngs.text, nrSteps.text, Number(nrBurp.text) || 0, "")
    }

    // Dialog: Delete Confirmation
    Dialog {
        id: deleteConfirmDialog
        modal: true
        anchors.centerIn: parent
        width: 400
        title: "Silme Onayı"
        standardButtons: Dialog.Yes | Dialog.No
        Label {
            width: parent.width
            text: "\"" + root.pendingDeleteName + "\" kalıcı olarak silinsin mi?"
            color: root.textPrimary
            wrapMode: Text.WordWrap
        }
        onAccepted: {
            if (root.pendingDeleteType === "starter") FermentLab.deleteStarter(root.pendingDeleteId)
            else if (root.pendingDeleteType === "batch") FermentLab.deleteBatch(root.pendingDeleteId)
            else if (root.pendingDeleteType === "recipe") FermentLab.deleteCustomRecipe(root.pendingDeleteId)
        }
    }

    FileDialog {
        id: obsPhotoDialog
        title: "Gözlem Fotoğrafı Seç"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: root.obsPhotoPath = selectedFile.toString()
    }

    FileDialog {
        id: exportJsonDialog
        title: "FermentLab Verilerini JSON Olarak Yedekle"
        fileMode: FileDialog.SaveFile
        nameFilters: ["JSON (*.json)"]
        onAccepted: FermentLab.exportDataJson(selectedFile)
    }

    FileDialog {
        id: importJsonDialog
        title: "FermentLab JSON Yedeğini Geri Yükle"
        fileMode: FileDialog.OpenFile
        nameFilters: ["JSON (*.json)"]
        onAccepted: FermentLab.importDataJson(selectedFile)
    }

    FileDialog {
        id: exportMdDialog
        title: "Fermantasyon Günlüğünü Markdown Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        nameFilters: ["Markdown (*.md)"]
        onAccepted: FermentLab.exportJournalMarkdown(selectedFile)
    }

    // Animated Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 999
        color: "#070B14"
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                id: splashLogo
                source: "qrc:/icons/zethropol-ferment-lab.png"
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 210
                Layout.preferredHeight: 210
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
                text: "Zethropol FermentLab"
                color: root.textPrimary
                font.pixelSize: 24
                font.bold: true
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Fermantasyon Takip, Hesaplama ve Gıda Güvenliği Stüdyosu"
                color: root.accentAmber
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

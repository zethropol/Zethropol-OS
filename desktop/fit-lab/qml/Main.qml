import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    objectName: "fitLabMainWindow"
    visible: true
    width: 1180
    height: 780
    minimumWidth: 900
    minimumHeight: 620
    title: "Zethropol FitLab — Spor, Egzersiz ve Bilimsel Takviye Merkezi"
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
    readonly property color accentEmerald: "#22C55E"
    readonly property color accentAmber: "#F59E0B"
    readonly property color accentDanger: "#EF4444"

    property int activeTab: 0
    property var selectedExercise: null
    property string pendingDeleteLogId: ""
    property string pendingDeleteLogTitle: ""
    property string pendingDeleteBodyId: ""
    property string pendingDeleteBodyDate: ""
    property string selectedBodyAttachment: ""

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.activeTheme.gradTop }
            GradientStop { position: 0.5; color: root.activeTheme.gradMid }
            GradientStop { position: 1.0; color: root.activeTheme.gradBot }
        }
    }

    function openExerciseDetail(ex) {
        selectedExercise = ex
        exerciseDetailDialog.open()
    }

    function gradeColor(grade) {
        if (grade === "A") return root.accentEmerald
        if (grade === "B") return root.accentCyan
        if (grade === "C") return root.accentAmber
        return root.accentDanger
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Header & 6-Tab Navigation
        Rectangle {
            id: headerBar
            Layout.fillWidth: true
            implicitHeight: topCol.implicitHeight + 20
            color: root.bgHeader
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.7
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
                        source: "qrc:/icons/zethropol-fit-lab.png"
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
                                text: "Zethropol FitLab"
                                color: root.textPrimary
                                font.pixelSize: 18
                                font.bold: true
                            }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: root.borderSubtle
                                implicitWidth: verTxt.implicitWidth + 12
                                implicitHeight: 20
                                Text {
                                    id: verTxt
                                    anchors.centerIn: parent
                                    text: "v0.2.0"
                                    color: root.accentCyan
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }
                        Text {
                            text: FitLab.profile.goal + " • " + FitLab.profile.environment + " (" + FitLab.profile.equipment + ")"
                                  + " • Seri: " + FitLab.stats.streakDays + " gün"
                                  + (FitLab.statusMessage.length > 0 ? (" • " + FitLab.statusMessage) : "")
                            color: root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    ComboBox {
                        id: themeCombo
                        model: ["Neon Navy", "Amber Night", "Slate Mist"]
                        currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                        implicitWidth: 126
                        font.pixelSize: 11
                        onActivated: uiSettings.themeName = currentText
                    }

                    CheckBox {
                        id: notifyCheck
                        checked: FitLab.desktopNotificationsEnabled
                        onToggled: FitLab.desktopNotificationsEnabled = checked
                        contentItem: Text {
                            leftPadding: notifyCheck.indicator.width + 6
                            text: "Masaüstü Bildirimi"
                            color: root.textSecondary
                            font.pixelSize: 11
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        text: "Bildirim Test"
                        font.pixelSize: 11
                        onClicked: FitLab.sendTestNotification()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { title: "Profil & Zamanlayıcı", idx: 0 },
                            { title: "Egzersiz Kütüphanesi", idx: 1 },
                            { title: "Programlar", idx: 2 },
                            { title: "Takviye Rehberi", idx: 3 },
                            { title: "İlerleme & PR", idx: 4 },
                            { title: "Spor & Bilim", idx: 5 },
                            { title: "Vücut Analizi", idx: 6 }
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
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.72
                                shadowVerticalOffset: 3
                                shadowColor: root.shadowColor
                            }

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

            // TAB 0: Profile, Adapted Plan & Live Rest / HIIT Timer
            ScrollView {
                id: dashScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    id: dashboardColumn
                    objectName: "dashboardColumn"
                    width: dashScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 14

                    // Personal Profile Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: profCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentViolet
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: profCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            Text {
                                text: "Kişisel Spor Profili (Programlar Ortamına ve Ekipmanına Göre Otomatik Uyarlanır)"
                                color: root.accentCyan
                                font.pixelSize: 14
                                font.bold: true
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                ComboBox {
                                    id: profGoal
                                    Layout.fillWidth: true
                                    model: ["Genel Fitness", "Kas Geliştirme", "Kuvvet", "Dayanıklılık", "Kilo Yönetimi", "Esneklik"]
                                    Component.onCompleted: currentIndex = Math.max(0, model.indexOf(FitLab.profile.goal))
                                }
                                ComboBox {
                                    id: profEnv
                                    Layout.fillWidth: true
                                    model: ["Ev", "Salon", "Açık Alan", "İkisi"]
                                    Component.onCompleted: currentIndex = Math.max(0, model.indexOf(FitLab.profile.environment))
                                }
                                ComboBox {
                                    id: profLevel
                                    Layout.fillWidth: true
                                    model: ["Başlangıç", "Orta", "İleri"]
                                    Component.onCompleted: currentIndex = Math.max(0, model.indexOf(FitLab.profile.level))
                                }
                                ComboBox {
                                    id: profEquip
                                    Layout.fillWidth: true
                                    model: ["Ekipmansız", "Dambıl", "Direnç Bandı", "Bar/Makine"]
                                    Component.onCompleted: currentIndex = Math.max(0, model.indexOf(FitLab.profile.equipment))
                                }
                                Button {
                                    text: "Profili Uygula"
                                    onClicked: FitLab.updateProfile(profGoal.currentText, profEnv.currentText, profLevel.currentText, profEquip.currentText, FitLab.profile.weeklyDays, FitLab.profile.sessionMinutes)
                                }
                            }
                        }
                    }

                    // Live Rest & HIIT Timer Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: timerCol.implicitHeight + 22
                        radius: 12
                        color: root.bgCard
                        border.width: 1
                        border.color: FitLab.timerRunning ? root.accentCyan : root.borderSubtle
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: timerCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "Canlı Set Dinlenme & HIIT Zamanlayıcısı"
                                    color: root.textPrimary
                                    font.pixelSize: 14
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: FitLab.timerPhase + (FitLab.timerTotalRounds > 1 ? (" • Tur " + FitLab.timerCurrentRound + "/" + FitLab.timerTotalRounds) : "")
                                    color: root.accentViolet
                                    font.pixelSize: 12
                                    font.bold: true
                                }
                                Text {
                                    text: FitLab.timerDisplay
                                    color: root.accentCyan
                                    font.pixelSize: 22
                                    font.bold: true
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Button { text: "Dinlenme 60 sn"; onClicked: FitLab.startRestTimer(60) }
                                Button { text: "Dinlenme 90 sn"; onClicked: FitLab.startRestTimer(90) }
                                Button { text: "Dinlenme 120 sn"; onClicked: FitLab.startRestTimer(120) }
                                Button { text: "HIIT 40/20 (8 Tur)"; onClicked: FitLab.startHiitTimer(40, 20, 8) }
                                Button { text: "Tabata 20/10 (8 Tur)"; onClicked: FitLab.startHiitTimer(20, 10, 8) }
                                Item { Layout.fillWidth: true }
                                Button {
                                    visible: FitLab.timerRemainingSeconds > 0
                                    text: FitLab.timerRunning ? "Duraklat" : "Devam"
                                    onClicked: FitLab.toggleTimerPause()
                                }
                                Button {
                                    visible: FitLab.timerRemainingSeconds > 0
                                    text: "Sıfırla"
                                    onClicked: FitLab.stopTimer()
                                }
                            }
                        }
                    }

                    // Active Adapted Program Overview
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: apCol.implicitHeight + 22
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
                            id: apCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "Aktif Programım: " + (FitLab.activeProgramPlan.title || "")
                                    color: root.accentEmerald
                                    font.pixelSize: 14
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                Button {
                                    text: "Program Değiştir →"
                                    onClicked: root.activeTab = 2
                                }
                            }

                            Text {
                                text: FitLab.activeProgramPlan.summary || ""
                                color: root.textSecondary
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            Repeater {
                                model: FitLab.activeProgramPlan.days || []
                                delegate: Rectangle {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    implicitHeight: dRow.implicitHeight + 14
                                    radius: 8
                                    color: root.bgCardAlt
                                    border.width: 1
                                    border.color: root.borderSubtle

                                    ColumnLayout {
                                        id: dRow
                                        anchors.fill: parent
                                        anchors.margins: 7
                                        spacing: 2
                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text { text: modelData.dayName + " — " + modelData.focus; color: root.textPrimary; font.pixelSize: 12; font.bold: true; Layout.fillWidth: true }
                                            Text { text: modelData.note; color: root.accentCyan; font.pixelSize: 10 }
                                        }
                                        Text { text: modelData.exercisesText; color: root.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 1: Exercise Library (40+ exercises)
            ScrollView {
                id: exScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: exScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: efCol.implicitHeight + 18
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
                            id: efCol
                            anchors.fill: parent
                            anchors.margins: 9
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                TextField {
                                    Layout.fillWidth: true
                                    placeholderText: "Hareket, kas grubu veya ekipman ara (örn. squat, göğüs, koşu, dambıl)..."
                                    onTextChanged: FitLab.exerciseSearch = text
                                }
                                CheckBox {
                                    id: favOnlyCheck
                                    checked: FitLab.favoritesOnly
                                    onToggled: FitLab.favoritesOnly = checked
                                    contentItem: Text {
                                        leftPadding: favOnlyCheck.indicator.width + 6
                                        text: "Sadece Favoriler"
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Text { text: "Enerji:"; color: root.textSecondary; font.pixelSize: 11 }
                                Repeater {
                                    model: ["Tümü", "Aerobik", "Anaerobik", "Karma"]
                                    delegate: Button {
                                        required property string modelData
                                        text: modelData
                                        highlighted: FitLab.energyFilter === modelData
                                        onClicked: FitLab.energyFilter = modelData
                                    }
                                }
                                Text { text: "  Ortam:"; color: root.textSecondary; font.pixelSize: 11 }
                                Repeater {
                                    model: ["Tümü", "Ev", "Salon", "Açık Alan"]
                                    delegate: Button {
                                        required property string modelData
                                        text: modelData
                                        highlighted: FitLab.envFilter === modelData
                                        onClicked: FitLab.envFilter = modelData
                                    }
                                }
                            }
                        }
                    }

                    Repeater {
                        model: FitLab.exercises
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: Math.max(exCardRow.implicitHeight, 68) + 20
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

                            RowLayout {
                                id: exCardRow
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 12

                                ExerciseIllustration {
                                    exerciseId: modelData.id
                                    accentColor: root.accentCyan
                                    figureColor: root.textPrimary
                                    mutedColor: root.textSecondary
                                    surfaceColor: root.bgCardAlt
                                    borderColor: root.borderSubtle
                                    Layout.preferredWidth: 88
                                    Layout.preferredHeight: 68
                                    Layout.alignment: Qt.AlignVCenter
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 5

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8
                                        Text {
                                            text: (modelData.favorite ? "★ " : "") + modelData.name
                                            color: root.textPrimary
                                            font.pixelSize: 14
                                            font.bold: true
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 0
                                        }
                                        Text {
                                            text: modelData.energySystem + " • " + modelData.environment + " • " + modelData.equipment + " • " + modelData.difficulty
                                            color: root.accentCyan
                                            font.pixelSize: 11
                                        }
                                        Button {
                                            text: modelData.favorite ? "Favori ✓" : "Favori"
                                            onClicked: FitLab.toggleFavoriteExercise(modelData.id)
                                        }
                                        Button {
                                            text: "Form & Detay"
                                            onClicked: root.openExerciseDetail(modelData)
                                        }
                                    }

                                    Text {
                                        text: "Hedef Kaslar: " + modelData.primaryMuscles
                                              + (modelData.alternativeLabel.length > 0 ? (" • Alternatif: " + modelData.alternativeLabel) : "")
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

            // TAB 2: Programs
            ScrollView {
                id: progScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: progScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: "Antrenman Programları (Seçili Profiline Göre Ev/Ekipman Otomatik Uyarlanır)"
                            color: root.accentCyan
                            font.pixelSize: 15
                            font.bold: true
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Button {
                            text: "+ Kişisel Program Oluştur"
                            onClicked: customProgramDialog.open()
                        }
                    }

                    Repeater {
                        model: FitLab.programs
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: pCol.implicitHeight + 22
                            radius: 12
                            color: root.bgCard
                            border.width: 1
                            border.color: modelData.active ? root.accentEmerald : root.borderSubtle
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.72
                                shadowVerticalOffset: 4
                                shadowColor: root.shadowColor
                            }

                            ColumnLayout {
                                id: pCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: modelData.title
                                        color: root.textPrimary
                                        font.pixelSize: 14
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        text: (modelData.custom ? "★ Özel • " : "") + modelData.goal + " • " + modelData.level
                                        color: modelData.custom ? root.accentCyan : root.accentViolet
                                        font.pixelSize: 11
                                    }
                                    Button {
                                        text: modelData.active ? "Aktif Program ✓" : "Aktif Yap"
                                        enabled: !modelData.active
                                        onClicked: FitLab.selectActiveProgram(modelData.id)
                                    }
                                    Button {
                                        visible: modelData.custom === true
                                        text: "Sil"
                                        onClicked: FitLab.deleteCustomProgram(modelData.id)
                                    }
                                }

                                Text {
                                    text: modelData.summary
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Repeater {
                                    model: modelData.days
                                    delegate: Text {
                                        required property var modelData
                                        text: "• " + modelData.dayName + " (" + modelData.focus + "): " + modelData.exercisesText
                                        color: root.textPrimary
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

            // TAB 3: Scientific Supplement Guide (A/B/C/D Evidence)
            ScrollView {
                id: supScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: supScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    // Medical disclaimer banner
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: discTxt.implicitHeight + 18
                        radius: 10
                        color: "#1B1628"
                        border.width: 1
                        border.color: root.accentAmber

                        Text {
                            id: discTxt
                            anchors.fill: parent
                            anchors.margins: 9
                            text: "Bilimsel Bilgilendirme Notu: Bu bölüm marka reklamı veya kişisel doz/reçete önerisi değildir. A/B/C/D kanıt dereceleri belirtilen kullanım amacı için bilimsel literatürü özetler; kronik hastalık, ilaç kullanımı veya eksiklik şüphesinde hekim/diyetisyen görüşü esastır."
                            color: "#FDE68A"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: "Takviye veya etken madde ara (örn. kreatin, kafein, omega, demir)..."
                            onTextChanged: FitLab.supplementSearch = text
                        }
                        Repeater {
                            model: ["Tümü", "A", "B", "C"]
                            delegate: Button {
                                required property string modelData
                                text: modelData === "Tümü" ? "Tüm Kanıtlar" : ("Kanıt " + modelData)
                                highlighted: FitLab.supplementEvidenceFilter === modelData
                                onClicked: FitLab.supplementEvidenceFilter = modelData
                            }
                        }
                    }

                    Repeater {
                        model: FitLab.supplements
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: supCol.implicitHeight + 22
                            radius: 12
                            color: root.bgCard
                            border.width: 1
                            border.color: root.gradeColor(modelData.evidenceGrade)
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                shadowEnabled: true
                                shadowBlur: 0.72
                                shadowVerticalOffset: 4
                                shadowColor: root.shadowColor
                            }

                            ColumnLayout {
                                id: supCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 5

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Text {
                                        text: modelData.name
                                        color: root.textPrimary
                                        font.pixelSize: 14
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Rectangle {
                                        implicitWidth: evTxt.implicitWidth + 14
                                        implicitHeight: 22
                                        radius: 6
                                        color: root.gradeColor(modelData.evidenceGrade)
                                        Text {
                                            id: evTxt
                                            anchors.centerIn: parent
                                            text: modelData.evidenceLabel
                                            color: "#080D1B"
                                            font.pixelSize: 10
                                            font.bold: true
                                        }
                                    }
                                }

                                Text {
                                    text: "Kategori: " + modelData.category + " • Uyum: " + modelData.bestFor + " • Kanıt Alanı: " + modelData.evidenceScope
                                    color: root.accentCyan
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Text { text: "Nasıl Çalışır: " + modelData.mechanism; color: root.textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Bilimsel Özet: " + modelData.researchSummary; color: root.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Kullanım Bağlamı: " + modelData.usageContext; color: root.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Dikkat & Etkileşimler: " + modelData.cautions; color: "#FCA5A5"; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Kalite Kontrolü: " + modelData.qualityNote; color: root.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: modelData.myths; color: root.accentViolet; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                Text { text: "Kaynaklar: " + modelData.sources; color: root.textSecondary; font.pixelSize: 10; font.italic: true }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 4: Progress, Logs & Personal Records
            ScrollView {
                id: prScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: prScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "İlerleme, Antrenman Geçmişi & Kişisel Rekorlar (PR)"
                            color: root.accentCyan
                            font.pixelSize: 15
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Button { text: "+ Kuvvet Kaydı"; onClicked: logStrengthDialog.open() }
                        Button { text: "+ Kardiyo Kaydı"; onClicked: logCardioDialog.open() }
                    }

                    // Summary Stats Grid
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: 10
                        rowSpacing: 10

                        Repeater {
                            model: [
                                { label: "Toplam Antrenman", val: String(FitLab.stats.totalWorkouts) },
                                { label: "Son 7 Gün", val: FitLab.stats.weeklySessions + " seans" },
                                { label: "Toplam Süre", val: FitLab.stats.totalMinutes + " dk" },
                                { label: "Devamlılık Serisi", val: FitLab.stats.streakDays + " gün" }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                Layout.fillWidth: true
                                implicitHeight: 68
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
                                    anchors.centerIn: parent
                                    Text { Layout.alignment: Qt.AlignHCenter; text: modelData.val; color: root.accentCyan; font.pixelSize: 17; font.bold: true }
                                    Text { Layout.alignment: Qt.AlignHCenter; text: modelData.label; color: root.textSecondary; font.pixelSize: 11 }
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: recNotice.implicitHeight + 16
                        radius: 8
                        color: root.bgCard
                        border.width: 1
                        border.color: FitLab.stats.recoveryAlert ? root.accentAmber : root.accentEmerald
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }
                        Text {
                            id: recNotice
                            anchors.fill: parent
                            anchors.margins: 8
                            text: FitLab.stats.recoveryNotice
                            color: FitLab.stats.recoveryAlert ? root.accentAmber : root.accentEmerald
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    // Personal Records
                    Rectangle {
                        visible: FitLab.personalRecords.length > 0
                        Layout.fillWidth: true
                        implicitHeight: prCol.implicitHeight + 20
                        radius: 10
                        color: root.bgCard
                        border.width: 1
                        border.color: root.accentViolet
                        layer.enabled: true
                        layer.effect: MultiEffect {
                            shadowEnabled: true
                            shadowBlur: 0.72
                            shadowVerticalOffset: 4
                            shadowColor: root.shadowColor
                        }

                        ColumnLayout {
                            id: prCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 5
                            Text { text: "Kişisel Rekorlar (PR & Tahmini 1RM)"; color: root.accentViolet; font.pixelSize: 13; font.bold: true }
                            Repeater {
                                model: FitLab.personalRecords
                                delegate: Text {
                                    required property var modelData
                                    text: "• " + modelData.exercise + ": " + modelData.bestWeightKg + " kg x " + modelData.reps + " tekrar (Tahmini 1RM: " + modelData.estimated1Rm + " kg • " + modelData.dateText + ")"
                                    color: root.textPrimary
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }

                    // Workout History
                    Repeater {
                        model: FitLab.workoutLogs
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: wlRow.implicitHeight + 18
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

                            RowLayout {
                                id: wlRow
                                anchors.fill: parent
                                anchors.margins: 9
                                spacing: 10
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        text: modelData.title + " • " + modelData.kindLabel + " (" + modelData.dateText + ")"
                                        color: root.textPrimary
                                        font.pixelSize: 13
                                        font.bold: true
                                    }
                                    Text {
                                        text: modelData.kind === "cardio"
                                            ? (modelData.durationMin + " dk • " + modelData.distanceKm + " km • RPE " + modelData.rpe + "/10 • Toparlanma " + modelData.recoveryScore + "/5")
                                            : (modelData.sets + "x" + modelData.reps + " @ " + modelData.weightKg + " kg (Hacim: " + modelData.volumeKg + " kg) • RPE " + modelData.rpe + "/10 • Toparlanma " + modelData.recoveryScore + "/5")
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                    }
                                }
                                Button {
                                    text: "Sil"
                                    onClicked: {
                                        root.pendingDeleteLogId = modelData.id
                                        root.pendingDeleteLogTitle = modelData.title
                                        confirmDeleteLogDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 5: Sport Science & Glossary
            ScrollView {
                id: sciScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: sciScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    Text { text: "Spor & Fizyoloji Bilgi Merkezi"; color: root.accentCyan; font.pixelSize: 15; font.bold: true }

                    Repeater {
                        model: FitLab.scienceArticles
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: saCol.implicitHeight + 20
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
                                id: saCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 4
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: modelData.title; color: root.textPrimary; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                    Text { text: modelData.source; color: root.accentViolet; font.pixelSize: 10 }
                                }
                                Text { text: modelData.body; color: root.textSecondary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        Text { text: "Egzersiz & Fizyoloji Sözlüğü"; color: root.accentEmerald; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                        TextField {
                            Layout.preferredWidth: 240
                            placeholderText: "Terim ara (RPE, VO2, HIIT, DOMS)..."
                            onTextChanged: FitLab.glossarySearch = text
                        }
                    }

                    Repeater {
                        model: FitLab.glossaryTerms
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: glCol.implicitHeight + 16
                            radius: 8
                            color: root.bgCardAlt
                            border.width: 1
                            border.color: root.borderSubtle

                            ColumnLayout {
                                id: glCol
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 2
                                Text { text: modelData.term; color: root.accentCyan; font.pixelSize: 12; font.bold: true }
                                Text { text: modelData.def; color: root.textSecondary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }

            // TAB 6: Body Composition & Document Tracking
            ScrollView {
                id: bodyScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: bodyScroll.availableWidth - 28
                    x: 14
                    y: 14
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: "Vücut Analizi & Tarih Bazlı Değişim Takibi"
                            color: root.accentCyan
                            font.pixelSize: 15
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Button {
                            text: "+ Yeni Ölçüm / Belge Ekle"
                            onClicked: {
                                var now = new Date()
                                bmDaySpin.value = now.getDate()
                                bmMonthCombo.currentIndex = now.getMonth()
                                bmYearSpin.value = now.getFullYear()
                                root.selectedBodyAttachment = ""
                                addBodyMeasurementDialog.open()
                            }
                        }
                    }

                    // Summary & Delta Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: bodySumCol.implicitHeight + 24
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
                            id: bodySumCol
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 8

                            Text {
                                text: FitLab.bodySummary.hasData
                                    ? ("Son Ölçüm: " + FitLab.bodySummary.latestDate + " (" + FitLab.bodySummary.count + " kayıt)")
                                    : "Henüz vücut ölçümü yok — elle girebilir veya InBody / Tanita fotoğrafı ya da PDF raporu aktarabilirsiniz."
                                color: root.textSecondary
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }

                            GridLayout {
                                visible: FitLab.bodySummary.hasData
                                Layout.fillWidth: true
                                columns: 5
                                columnSpacing: 10
                                rowSpacing: 6

                                Repeater {
                                    model: FitLab.bodySummary.hasData ? [
                                        {
                                            label: "Kilo",
                                            val: FitLab.bodySummary.latestWeightKg + " kg",
                                            delta: FitLab.bodySummary.hasPrev ? ((FitLab.bodySummary.weightDelta >= 0 ? "+" : "") + FitLab.bodySummary.weightDelta + " kg") : "İlk kayıt",
                                            col: root.accentCyan
                                        },
                                        {
                                            label: "VKİ (BMI)",
                                            val: FitLab.bodySummary.latestBmi + " (" + FitLab.bodySummary.bmiCategory + ")",
                                            delta: FitLab.bodySummary.hasPrev ? ((FitLab.bodySummary.bmiDelta >= 0 ? "+" : "") + FitLab.bodySummary.bmiDelta) : "Otomatik",
                                            col: root.accentViolet
                                        },
                                        {
                                            label: "Yağ Oranı",
                                            val: "%" + FitLab.bodySummary.latestBodyFatPct,
                                            delta: FitLab.bodySummary.hasPrev ? ((FitLab.bodySummary.bodyFatDelta >= 0 ? "+" : "") + FitLab.bodySummary.bodyFatDelta + "%") : "—",
                                            col: root.accentAmber
                                        },
                                        {
                                            label: "Kas Oranı",
                                            val: "%" + FitLab.bodySummary.latestMuscleMassPct,
                                            delta: FitLab.bodySummary.hasPrev ? ((FitLab.bodySummary.muscleDelta >= 0 ? "+" : "") + FitLab.bodySummary.muscleDelta + "%") : "—",
                                            col: root.accentEmerald
                                        },
                                        {
                                            label: "İç Yağlanma",
                                            val: "" + FitLab.bodySummary.latestVisceralFat,
                                            delta: "Seviye",
                                            col: root.textPrimary
                                        }
                                    ] : []
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: 62
                                        radius: 8
                                        color: root.bgCardAlt
                                        border.width: 1
                                        border.color: root.borderSubtle
                                        ColumnLayout {
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            spacing: 2
                                            Text { text: modelData.label; color: root.textSecondary; font.pixelSize: 10 }
                                            Text { text: modelData.val; color: modelData.col; font.pixelSize: 14; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: modelData.delta; color: root.textSecondary; font.pixelSize: 10 }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Date-Based Trend Chart
                    Rectangle {
                        visible: FitLab.bodyMeasurements.length >= 2
                        Layout.fillWidth: true
                        implicitHeight: 196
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
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14
                                Text { text: "Tarih Bazlı Değişim Grafiği"; color: root.textPrimary; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                Text { text: "● Kilo (kg)"; color: root.accentCyan; font.pixelSize: 11 }
                                Text { text: "● Yağ (%)"; color: root.accentAmber; font.pixelSize: 11 }
                                Text { text: "● Kas (%)"; color: root.accentEmerald; font.pixelSize: 11 }
                            }

                            Canvas {
                                id: bodyTrendCanvas
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                antialiasing: true
                                property var points: FitLab.bodyMeasurements
                                onPointsChanged: requestPaint()
                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    var list = points ? points.slice().reverse() : []
                                    if (list.length < 2 || width <= 20 || height <= 20) return

                                    var padL = 28, padR = 14, padT = 12, padB = 22
                                    var gw = width - padL - padR
                                    var gh = height - padT - padB

                                    ctx.strokeStyle = root.borderSubtle.toString()
                                    ctx.lineWidth = 1
                                    for (var g = 0; g <= 3; g++) {
                                        var gy = padT + (gh * g / 3)
                                        ctx.beginPath(); ctx.moveTo(padL, gy); ctx.lineTo(width - padR, gy); ctx.stroke()
                                    }

                                    function drawSeries(key, col) {
                                        var vals = []
                                        for (var i = 0; i < list.length; i++) vals.push(Number(list[i][key]) || 0)
                                        var mn = Math.min.apply(null, vals)
                                        var mx = Math.max.apply(null, vals)
                                        if (mx - mn < 0.5) { mn -= 1; mx += 1 }

                                        ctx.strokeStyle = col
                                        ctx.lineWidth = 2.4
                                        ctx.beginPath()
                                        for (var j = 0; j < vals.length; j++) {
                                            var x = padL + (gw * j / (vals.length - 1))
                                            var y = padT + gh - ((vals[j] - mn) / (mx - mn)) * gh
                                            if (j === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                                        }
                                        ctx.stroke()

                                        ctx.fillStyle = col
                                        for (var k = 0; k < vals.length; k++) {
                                            var px = padL + (gw * k / (vals.length - 1))
                                            var py = padT + gh - ((vals[k] - mn) / (mx - mn)) * gh
                                            ctx.beginPath(); ctx.arc(px, py, 3.2, 0, Math.PI * 2); ctx.fill()
                                        }
                                    }

                                    drawSeries("weightKg", root.accentCyan.toString())
                                    drawSeries("bodyFatPct", root.accentAmber.toString())
                                    drawSeries("muscleMassPct", root.accentEmerald.toString())

                                    ctx.fillStyle = root.textSecondary.toString()
                                    ctx.font = "10px sans-serif"
                                    ctx.fillText(list[0].dateText, padL, height - 4)
                                    ctx.fillText(list[list.length - 1].dateText, Math.max(padL, width - padR - 64), height - 4)
                                }
                            }
                        }
                    }

                    // Measurement History List
                    Repeater {
                        model: FitLab.bodyMeasurements
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: bmRow.implicitHeight + 20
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

                            RowLayout {
                                id: bmRow
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 12

                                Image {
                                    visible: modelData.attachmentIsImage
                                    source: modelData.attachmentIsImage ? ("file://" + modelData.attachmentPath) : ""
                                    Layout.preferredWidth: 56
                                    Layout.preferredHeight: 56
                                    fillMode: Image.PreserveAspectCrop
                                    clip: true
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 3
                                    Text {
                                        text: modelData.dateText + " • " + modelData.weightKg + " kg • VKİ " + modelData.bmi
                                              + " • Yağ %" + modelData.bodyFatPct + " • Kas %" + modelData.muscleMassPct
                                              + (modelData.muscleMassKg > 0 ? (" (" + modelData.muscleMassKg + " kg)") : "")
                                              + (modelData.bodyWaterPct > 0 ? (" • Su %" + modelData.bodyWaterPct) : "")
                                              + (modelData.boneMassKg > 0 ? (" • Kemik " + modelData.boneMassKg + " kg") : "")
                                              + (modelData.visceralFat > 0 ? (" • İç Yağ: " + modelData.visceralFat) : "")
                                              + (modelData.bmrKcal > 0 ? (" • BMR " + modelData.bmrKcal + " kcal") : "")
                                              + (modelData.metabolicAge > 0 ? (" • Met. Yaş " + modelData.metabolicAge) : "")
                                        color: root.textPrimary
                                        font.pixelSize: 13
                                        font.bold: true
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                    Text {
                                        visible: modelData.notes.length > 0 || modelData.attachmentName.length > 0
                                        text: (modelData.attachmentName.length > 0 ? ("Belge: " + modelData.attachmentName + (modelData.notes.length > 0 ? " • " : "")) : "") + modelData.notes
                                        color: root.textSecondary
                                        font.pixelSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                Button {
                                    visible: modelData.attachmentPath.length > 0
                                    text: modelData.attachmentIsPdf ? "PDF Aç" : "Belgeyi Aç"
                                    onClicked: FitLab.openAttachment(modelData.attachmentPath)
                                }
                                Button {
                                    text: "Sil"
                                    onClicked: {
                                        root.pendingDeleteBodyId = modelData.id
                                        root.pendingDeleteBodyDate = modelData.dateText
                                        confirmDeleteBodyDialog.open()
                                    }
                                }
                            }
                        }
                    }

                    Item { height: 16 }
                }
            }
        }
    }

    // Dialog: Exercise Form & Safety Detail
    Dialog {
        id: exerciseDetailDialog
        modal: true
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 560)
        title: root.selectedExercise ? root.selectedExercise.name : "Egzersiz Detayı"
        standardButtons: Dialog.Close

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            ExerciseIllustration {
                exerciseId: root.selectedExercise ? root.selectedExercise.id : ""
                accentColor: root.accentCyan
                figureColor: root.textPrimary
                mutedColor: root.textSecondary
                surfaceColor: root.bgCardAlt
                borderColor: root.borderSubtle
                Layout.preferredWidth: 164
                Layout.preferredHeight: 116
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                Layout.fillWidth: true
                text: root.selectedExercise
                    ? (root.selectedExercise.energySystem + " • " + root.selectedExercise.environment + " • " + root.selectedExercise.equipment + " • " + root.selectedExercise.difficulty)
                    : ""
                color: root.accentCyan
                font.pixelSize: 12
                font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: root.selectedExercise
                    ? ("Birincil Kaslar: " + root.selectedExercise.primaryMuscles + "\nİkincil Kaslar: " + root.selectedExercise.secondaryMuscles)
                    : ""
                color: root.textPrimary
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: root.selectedExercise
                    ? ("Doğru Form:\n• " + root.selectedExercise.formSteps.join("\n• "))
                    : ""
                color: root.textPrimary
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: root.selectedExercise
                    ? ("Sık Yapılan Hatalar: " + root.selectedExercise.commonMistakes.join(" • "))
                    : ""
                color: root.accentAmber
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                text: root.selectedExercise ? ("Güvenlik: " + root.selectedExercise.safetyNote) : ""
                color: "#FCA5A5"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
            }
            Button {
                visible: root.selectedExercise && root.selectedExercise.alternativeId.length > 0
                text: root.selectedExercise ? ("Ev ↔ Salon Alternatifine Geç: " + root.selectedExercise.alternativeLabel) : ""
                onClicked: {
                    const alt = FitLab.exerciseById(root.selectedExercise.alternativeId)
                    if (alt && alt.id) root.selectedExercise = alt
                }
            }
        }
    }

    // Dialog: Log Strength Workout
    Dialog {
        id: logStrengthDialog
        modal: true
        anchors.centerIn: parent
        width: 440
        title: "Kuvvet Antrenmanı Kaydet"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: lsName; Layout.fillWidth: true; placeholderText: "Hareket (örn. Barbell Back Squat)" }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: lsSets; Layout.fillWidth: true; placeholderText: "Set"; text: "4" }
                TextField { id: lsReps; Layout.fillWidth: true; placeholderText: "Tekrar"; text: "8" }
                TextField { id: lsWeight; Layout.fillWidth: true; placeholderText: "Ağırlık (kg)"; text: "60" }
            }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: lsDur; Layout.fillWidth: true; placeholderText: "Süre (dk)"; text: "40" }
                TextField { id: lsRpe; Layout.fillWidth: true; placeholderText: "RPE (1-10)"; text: "8" }
                TextField { id: lsRec; Layout.fillWidth: true; placeholderText: "Toparlanma (1-5)"; text: "4" }
            }
            TextField { id: lsNote; Layout.fillWidth: true; placeholderText: "Not (opsiyonel)" }
        }
        onAccepted: FitLab.logStrengthWorkout(lsName.text, Number(lsSets.text) || 3, Number(lsReps.text) || 10, Number(lsWeight.text) || 0, Number(lsDur.text) || 30, Number(lsRpe.text) || 7, Number(lsRec.text) || 4, lsNote.text)
    }

    // Dialog: Log Cardio Workout
    Dialog {
        id: logCardioDialog
        modal: true
        anchors.centerIn: parent
        width: 440
        title: "Aerobik / Kardiyo Kaydet"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: lcName; Layout.fillWidth: true; placeholderText: "Aktivite (örn. Zone 2 Koşu, Bisiklet)" }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: lcDur; Layout.fillWidth: true; placeholderText: "Süre (dk)"; text: "35" }
                TextField { id: lcDist; Layout.fillWidth: true; placeholderText: "Mesafe (km)"; text: "5.0" }
                TextField { id: lcRpe; Layout.fillWidth: true; placeholderText: "RPE (1-10)"; text: "7" }
                TextField { id: lcRec; Layout.fillWidth: true; placeholderText: "Toparlanma (1-5)"; text: "4" }
            }
            TextField { id: lcNote; Layout.fillWidth: true; placeholderText: "Not (opsiyonel)" }
        }
        onAccepted: FitLab.logCardioWorkout(lcName.text, Number(lcDur.text) || 30, Number(lcDist.text) || 0, Number(lcRpe.text) || 7, Number(lcRec.text) || 4, lcNote.text)
    }

    // Dialog: Confirm Workout Log Delete
    Dialog {
        id: confirmDeleteLogDialog
        modal: true
        anchors.centerIn: parent
        width: 400
        title: "Antrenman Kaydını Sil"
        standardButtons: Dialog.Yes | Dialog.No

        Text {
            width: parent.width
            text: "\"" + root.pendingDeleteLogTitle + "\" kaydını silmek istediğinize emin misiniz?"
            color: root.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        onAccepted: {
            if (root.pendingDeleteLogId.length > 0) {
                FitLab.deleteWorkoutLog(root.pendingDeleteLogId)
                root.pendingDeleteLogId = ""
                root.pendingDeleteLogTitle = ""
            }
        }
    }

    // Dialog: Add Body Measurement + Photo/PDF Attachment
    FileDialog {
        id: bodyAttachmentDialog
        title: "Ölçüm Raporu (Fotoğraf veya PDF) Seç"
        nameFilters: ["Rapor ve Görseller (*.pdf *.png *.jpg *.jpeg *.webp)", "PDF Belgeleri (*.pdf)", "Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: root.selectedBodyAttachment = selectedFile.toString()
    }

    Dialog {
        id: addBodyMeasurementDialog
        modal: true
        anchors.centerIn: parent
        width: 540
        title: "Yeni Vücut Ölçümü / Tanita & InBody Raporu"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            // Date Picker (No manual typing)
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Text { text: "Ölçüm Tarihi:"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: bmDaySpin; from: 1; to: 31; value: 1; implicitWidth: 92 }
                ComboBox {
                    id: bmMonthCombo
                    model: ["Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran", "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"]
                    implicitWidth: 115
                }
                SpinBox { id: bmYearSpin; from: 2020; to: 2035; value: 2027; implicitWidth: 102 }
                Button {
                    text: "Bugün"
                    onClicked: {
                        var now = new Date()
                        bmDaySpin.value = now.getDate()
                        bmMonthCombo.currentIndex = now.getMonth()
                        bmYearSpin.value = now.getFullYear()
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                TextField { id: bmWeight; Layout.fillWidth: true; placeholderText: "Kilo (kg)" }
                TextField { id: bmHeight; Layout.fillWidth: true; placeholderText: "Boy (cm)" }
                TextField { id: bmFat; Layout.fillWidth: true; placeholderText: "Yağ Oranı (%)" }
            }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: bmMuscleKg; Layout.fillWidth: true; placeholderText: "Kas Kütlesi (kg - Tanita)" }
                TextField { id: bmMuscle; Layout.fillWidth: true; placeholderText: "Kas Oranı (% - opsiyonel)" }
                TextField { id: bmWater; Layout.fillWidth: true; placeholderText: "Vücut Suyu (%)" }
            }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: bmBone; Layout.fillWidth: true; placeholderText: "Kemik Kütlesi (kg)" }
                TextField { id: bmVisceral; Layout.fillWidth: true; placeholderText: "İç Yağlanma (1-59)" }
                TextField { id: bmBmr; Layout.fillWidth: true; placeholderText: "BMR (kcal)" }
                TextField { id: bmMetAge; Layout.fillWidth: true; placeholderText: "Met. Yaş" }
            }
            TextField { id: bmNotes; Layout.fillWidth: true; placeholderText: "Not (örn. Tanita BC-545N sabah aç karnına)" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Button {
                    text: "Fotoğraf / PDF Aktar"
                    onClicked: bodyAttachmentDialog.open()
                }
                Text {
                    text: root.selectedBodyAttachment.length > 0 ? root.selectedBodyAttachment : "Belge seçilmedi (opsiyonel)"
                    color: root.textSecondary
                    font.pixelSize: 11
                    elide: Text.ElideMiddle
                    Layout.fillWidth: true
                }
            }
        }
        onAccepted: {
            var mm = String(bmMonthCombo.currentIndex + 1).padStart(2, "0")
            var dd = String(bmDaySpin.value).padStart(2, "0")
            var isoDate = bmYearSpin.value + "-" + mm + "-" + dd
            FitLab.addBodyMeasurement(
                isoDate,
                Number(bmWeight.text.replace(",", ".")) || 0,
                Number(bmHeight.text.replace(",", ".")) || 0,
                Number(bmFat.text.replace(",", ".")) || 0,
                Number(bmMuscle.text.replace(",", ".")) || 0,
                Number(bmVisceral.text.replace(",", ".")) || 0,
                bmNotes.text,
                root.selectedBodyAttachment,
                Number(bmMuscleKg.text.replace(",", ".")) || 0,
                Number(bmWater.text.replace(",", ".")) || 0,
                Number(bmBone.text.replace(",", ".")) || 0,
                Number(bmBmr.text) || 0,
                Number(bmMetAge.text) || 0
            )
            root.selectedBodyAttachment = ""
        }
    }

    // Dialog: Custom Program Generator (Body Measurement & Preference Based)
    Dialog {
        id: customProgramDialog
        modal: true
        anchors.centerIn: parent
        width: 500
        title: "Kişisel Antrenman Programı Oluştur"
        standardButtons: Dialog.Ok | Dialog.Cancel

        ColumnLayout {
            anchors.fill: parent
            spacing: 8

            TextField {
                id: cpTitle
                Layout.fillWidth: true
                placeholderText: "Program Adı (boş bırakırsanız otomatik adlandırılır)"
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Hedef:"; color: root.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 72 }
                ComboBox {
                    id: cpGoal
                    Layout.fillWidth: true
                    model: ["Ölçümlerime Göre Otomatik", "Yağ Yakımı", "Kas & Hipertrofi", "Kuvvet", "Dayanıklılık", "Genel Fitness"]
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Ortam:"; color: root.textSecondary; font.pixelSize: 11; Layout.preferredWidth: 72 }
                ComboBox {
                    id: cpEnv
                    Layout.fillWidth: true
                    model: ["Ev", "Salon", "Açık Alan"]
                }
                Text { text: "Ekipman:"; color: root.textSecondary; font.pixelSize: 11 }
                ComboBox {
                    id: cpEquip
                    Layout.fillWidth: true
                    model: ["Ekipmansız", "Dambıl", "Direnç Bandı", "Bar/Makine"]
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Haftalık Gün:"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: cpDays; from: 2; to: 6; value: 4 }
            }
            CheckBox {
                id: cpUseBody
                checked: FitLab.bodySummary.hasData
                enabled: FitLab.bodySummary.hasData
                contentItem: Text {
                    leftPadding: cpUseBody.indicator.width + 6
                    text: FitLab.bodySummary.hasData
                        ? ("Son Vücut Ölçümünü Kullan (VKİ " + FitLab.bodySummary.latestBmi + " • Yağ %" + FitLab.bodySummary.latestBodyFatPct + " • Kas %" + FitLab.bodySummary.latestMuscleMassPct + ")")
                        : "Vücut ölçümü bulunamadı — tercihlerinize göre oluşturulacak"
                    color: root.textPrimary
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
        onAccepted: {
            FitLab.generateCustomProgram(
                cpTitle.text,
                cpGoal.currentText,
                cpEnv.currentText,
                cpEquip.currentText,
                cpDays.value,
                cpUseBody.checked
            )
            cpTitle.text = ""
        }
    }

    Dialog {
        id: confirmDeleteBodyDialog
        modal: true
        anchors.centerIn: parent
        width: 400
        title: "Vücut Ölçümünü Sil"
        standardButtons: Dialog.Yes | Dialog.No

        Text {
            width: parent.width
            text: root.pendingDeleteBodyDate + " tarihli vücut ölçümünü silmek istediğinize emin misiniz?"
            color: root.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        onAccepted: {
            if (root.pendingDeleteBodyId.length > 0) {
                FitLab.deleteBodyMeasurement(root.pendingDeleteBodyId)
                root.pendingDeleteBodyId = ""
                root.pendingDeleteBodyDate = ""
            }
        }
    }

    // Animated Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 999
        color: "#060A15"
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                source: "qrc:/icons/zethropol-fit-lab.png"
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
                text: "Zethropol FitLab"
                color: root.textPrimary
                font.pixelSize: 24
                font.bold: true
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Spor, Egzersiz, Bilimsel Takviye ve Performans Bilgi Merkezi"
                color: root.accentCyan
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

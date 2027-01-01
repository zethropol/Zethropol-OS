import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    objectName: "selfCareMainWindow"
    width: 1180
    height: 780
    minimumWidth: 940
    minimumHeight: 640
    visible: true
    title: "Zethropol SelfCare — Cilt, Saç ve Vücut Bakım Stüdyosu"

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
    readonly property color warningColor: "#F59E0B"
    readonly property color dangerColor: "#EF4444"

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
            if (root.pendingDeleteKind === "step") SelfCare.deleteRoutineStep(root.pendingDeleteId)
            else if (root.pendingDeleteKind === "product") SelfCare.deleteProduct(root.pendingDeleteId)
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
                    source: "qrc:/icons/zethropol-self-care.png"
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
                            text: "Zethropol SelfCare — Cilt · Saç · Vücut Bakımı"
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
                            implicitWidth: scVerLbl.implicitWidth + 12
                            implicitHeight: 20
                            Text { id: scVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accentPrimary; font.pixelSize: 10; font.bold: true }
                        }
                    }
                    Text {
                        text: "Cilt: " + SelfCare.skinType + "  •  Saç: " + SelfCare.hairType + "  •  Vücut: " + SelfCare.bodyType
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
                    text: "Bugün: %" + (SelfCare.routineStats.todayPct || 0) + "  ·  Seri: " + (SelfCare.routineStats.streakDays || 0) + " gün"
                    color: root.accentSecondary
                    font.pixelSize: 12
                    font.bold: true
                }
            }
        }

        // Navigation Tabs
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [
                    "Rutinlerim",
                    "Ürün Rafım & PAO",
                    "Uyumluluk & Öneriler",
                    "Saç & Vücut Rehberi",
                    "Takviye & İçerik",
                    "Profil & Yedek"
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

            // ================= TAB 0: ROUTINES & CONSISTENCY =================
            ColumnLayout {
                id: routinesTabColumn
                objectName: "routinesTabColumn"
                spacing: 12

                // KPI Cards
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Repeater {
                        model: [
                            { title: "Bugünkü Rutin", val: (SelfCare.routineStats.todayDone || 0) + " / " + (SelfCare.routineStats.todayTotal || 0), sub: "Tamamlanma: %" + (SelfCare.routineStats.todayPct || 0) },
                            { title: "7 Günlük Tutarlılık", val: "%" + (SelfCare.routineStats.weekConsistencyPct || 0), sub: "Seri: " + (SelfCare.routineStats.streakDays || 0) + " gün" },
                            { title: "Ürün Rafı", val: (SelfCare.routineStats.productCount || 0) + " ürün", sub: "PAO/SKT uyarısı: " + (SelfCare.routineStats.expiringCount || 0) },
                            { title: "İçerik Uyumluluğu", val: SelfCare.compatibilityWarnings.length === 0 ? "Sorun Yok ✓" : (SelfCare.compatibilityWarnings.length + " Uyarı"), sub: "Otomatik çapraz kontrol" }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 80
                            radius: 10
                            color: root.bgCard
                            border.color: root.borderSubtle
                            border.width: 1
                            layer.enabled: true
                            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 3
                                Text { text: modelData.title; color: root.textMuted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: modelData.val; color: root.accentPrimary; font.pixelSize: 16; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: modelData.sub; color: root.textPrimary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }
                    }
                }

                // Add Routine Step Bar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 54
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 8
                        ComboBox { id: stepSlotCombo; model: ["Sabah", "Akşam", "Haftalık"]; Layout.preferredWidth: 110 }
                        ComboBox { id: stepAreaCombo; model: ["Cilt", "Saç", "Vücut", "Genel"]; Layout.preferredWidth: 100 }
                        TextField { id: stepTitleField; placeholderText: "Yeni rutin adımı (ör. Retinol Serumu, Saç Maskesi)"; Layout.fillWidth: true }
                        TextField { id: stepNoteField; placeholderText: "Ürün / kullanım notu"; Layout.preferredWidth: 210 }
                        Button {
                            text: "+ Adım Ekle"
                            highlighted: true
                            onClicked: {
                                if (SelfCare.addRoutineStep(stepSlotCombo.currentText, stepAreaCombo.currentText, stepTitleField.text, stepNoteField.text)) {
                                    stepTitleField.text = ""; stepNoteField.text = ""
                                }
                            }
                        }
                    }
                }

                // 3-Column Routine Lists (Sabah / Akşam / Haftalık)
                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 12

                    Repeater {
                        model: [
                            { title: "☀ Sabah Rutini", items: SelfCare.morningSteps },
                            { title: "🌙 Akşam Rutini", items: SelfCare.eveningSteps },
                            { title: "✦ Haftalık & Saç / Vücut", items: SelfCare.weeklySteps }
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
                            layer.enabled: true
                            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8
                                Text { text: modelData.title; color: root.accentSecondary; font.pixelSize: 14; font.bold: true }
                                ListView {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 6
                                    model: modelData.items
                                    delegate: Rectangle {
                                        required property var modelData
                                        width: ListView.view.width
                                        height: 52
                                        radius: 8
                                        color: root.bgInput
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 6
                                            spacing: 6
                                            CheckBox {
                                                checked: modelData.doneToday
                                                onClicked: SelfCare.toggleRoutineStepToday(modelData.id)
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Text {
                                                    text: modelData.title
                                                    color: modelData.doneToday ? root.textMuted : root.textPrimary
                                                    font.strikeout: modelData.doneToday
                                                    font.pixelSize: 12
                                                    font.bold: true
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                                Text {
                                                    text: modelData.area + (modelData.productNote ? (" · " + modelData.productNote) : "")
                                                    color: root.textMuted
                                                    font.pixelSize: 10
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                            }
                                            Button {
                                                text: "×"
                                                Layout.preferredWidth: 28
                                                onClicked: {
                                                    root.pendingDeleteKind = "step"
                                                    root.pendingDeleteId = modelData.id
                                                    root.pendingDeleteTitle = modelData.title || "Rutin Adımı"
                                                    confirmDeleteDialog.open()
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

            // ================= TAB 1: PRODUCT SHELF & PAO / EXP =================
            RowLayout {
                spacing: 12

                // Add Product Form
                Rectangle {
                    Layout.preferredWidth: 360
                    Layout.fillHeight: true
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        Text { text: "Yeni Bakım Ürünü Ekle"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        TextField { id: prName; placeholderText: "Ürün adı (ör. %0.3 Retinol Serum)"; Layout.fillWidth: true }
                        TextField { id: prBrand; placeholderText: "Marka"; Layout.fillWidth: true }
                        RowLayout {
                            Layout.fillWidth: true
                            ComboBox { id: prArea; model: ["Cilt", "Saç", "Vücut", "Genel"]; Layout.fillWidth: true }
                            ComboBox { id: prSlot; model: SelfCare.routineSlots; Layout.fillWidth: true }
                        }
                        ComboBox { id: prCat; model: SelfCare.productCategories; Layout.fillWidth: true }
                        TextField { id: prActives; placeholderText: "Aktif içerikler (ör. Retinol, AHA/BHA, SPF, Keratin, SLS)"; Layout.fillWidth: true }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: prOpened; placeholderText: "Açılma (YYYY-AA-GG)"; Layout.fillWidth: true }
                            SpinBox { id: prPao; from: 1; to: 48; value: 12; Layout.preferredWidth: 96 }
                            Text { text: "Ay PAO"; color: root.textMuted; font.pixelSize: 11 }
                        }
                        TextField { id: prExp; placeholderText: "SKT (YYYY-AA-GG, isteğe bağlı)"; Layout.fillWidth: true }
                        Button {
                            text: "+ Rafa Ekle"
                            highlighted: true
                            Layout.fillWidth: true
                            onClicked: {
                                if (SelfCare.addProduct(prName.text, prBrand.text, prArea.currentText, prCat.currentText, prSlot.currentText, prActives.text, prOpened.text, prPao.value, prExp.text).length > 0) {
                                    prName.text = ""; prBrand.text = ""; prActives.text = ""; prOpened.text = ""; prExp.text = ""
                                }
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                }

                // Product List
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
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Kozmetik & Bakım Rafım (" + SelfCare.products.length + ")"; color: root.textPrimary; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                            ComboBox {
                                model: SelfCare.careAreas
                                Layout.preferredWidth: 130
                                onActivated: SelfCare.shelfAreaFilter = currentText
                            }
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: SelfCare.products
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 74
                                radius: 8
                                color: root.bgInput
                                border.color: modelData.severity === "expired" ? root.dangerColor
                                            : (modelData.severity === "warning" ? root.warningColor : root.borderSubtle)
                                border.width: 1
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 10
                                    spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Text { text: modelData.name + " (" + modelData.brand + ")"; color: root.textPrimary; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text { text: modelData.area + " · " + modelData.category + " · Rutin: " + modelData.routineSlot + (modelData.actives ? (" · " + modelData.actives) : ""); color: root.accentSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text {
                                            text: "PAO: " + modelData.paoMonths + "M  ·  Durum: " + modelData.freshnessLabel
                                            color: modelData.severity === "expired" ? "#FCA5A5"
                                                 : (modelData.severity === "warning" ? "#FDE68A" : root.accentPrimary)
                                            font.pixelSize: 11
                                            font.bold: true
                                        }
                                    }
                                    Button {
                                        text: "Sil"
                                        onClicked: {
                                            root.pendingDeleteKind = "product"
                                            root.pendingDeleteId = modelData.id
                                            root.pendingDeleteTitle = modelData.name || "Ürün"
                                            confirmDeleteDialog.open()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 2: COMPATIBILITY & PERSONALIZED TIPS =================
            ColumnLayout {
                spacing: 10

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    radius: 8
                    color: root.bgInput
                    border.color: root.accentSecondary
                    border.width: 1
                    Text {
                        anchors.fill: parent
                        anchors.margins: 8
                        text: "ℹ Bilgilendirme: İçerik uyumluluğu ve öneriler genel kozmetik prensiplere dayanır; tıbbi teşhis veya tedavi yerine geçmez."
                        color: "#BAE6FD"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 12

                    // Warnings + Synergies
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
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
                            Text { text: "İçerik Çakışma Uyarıları (" + SelfCare.compatibilityWarnings.length + ")"; color: root.warningColor; font.pixelSize: 15; font.bold: true }
                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 6
                                model: SelfCare.compatibilityWarnings
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: wCol.implicitHeight + 16
                                    radius: 8
                                    color: modelData.level === "high" ? "#3B1219" : "#2D210B"
                                    border.color: modelData.level === "high" ? root.dangerColor : root.warningColor
                                    border.width: 1
                                    ColumnLayout {
                                        id: wCol
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 3
                                        Text { text: "⚠ " + modelData.title; color: "#FCA5A5"; font.pixelSize: 12; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        Text { text: modelData.detail; color: root.textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    }
                                }
                            }
                            Text { text: "Uyumlu Kombinasyonlar (" + SelfCare.compatibilitySynergies.length + ")"; color: root.accentPrimary; font.pixelSize: 14; font.bold: true }
                            ListView {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 150
                                clip: true
                                spacing: 6
                                model: SelfCare.compatibilitySynergies
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: syCol.implicitHeight + 14
                                    radius: 8
                                    color: "#0C2923"
                                    border.color: root.accentPrimary
                                    border.width: 1
                                    ColumnLayout {
                                        id: syCol
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                        anchors.margins: 7
                                        spacing: 2
                                        Text { text: modelData.title; color: root.accentPrimary; font.pixelSize: 12; font.bold: true }
                                        Text { text: modelData.detail; color: root.textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    }
                                }
                            }
                        }
                    }

                    // Personalized Tips
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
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
                            Text { text: "Profiline & Tutarlılığına Göre Öneriler"; color: root.accentSecondary; font.pixelSize: 15; font.bold: true }
                            ListView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                spacing: 8
                                model: SelfCare.personalizedTips
                                delegate: Rectangle {
                                    required property var modelData
                                    width: ListView.view.width
                                    implicitHeight: tCol.implicitHeight + 16
                                    radius: 8
                                    color: root.bgInput
                                    border.color: root.borderSubtle
                                    border.width: 1
                                    ColumnLayout {
                                        id: tCol
                                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 3
                                        Text { text: "✦ " + modelData.title; color: root.accentSecondary; font.pixelSize: 13; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        Text { text: modelData.detail; color: root.textPrimary; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 3: HAIR SHAMPOO/CONDITIONER & BODY WASH/SOAP GUIDES =================
            RowLayout {
                spacing: 12

                // Hair Shampoo & Conditioner Content Guide
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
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
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Saç Bakımı: Şampuan & Saç Kremi İçerikleri"; color: root.textPrimary; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                            ComboBox {
                                model: SelfCare.hairTypes
                                currentIndex: Math.max(0, model.indexOf(SelfCare.hairType))
                                Layout.preferredWidth: 200
                                onActivated: SelfCare.hairType = currentText
                            }
                        }
                        ScrollView {
                            id: hairGuideScroll
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            contentWidth: availableWidth
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                            ColumnLayout {
                                width: Math.max(0, hairGuideScroll.availableWidth - 8)
                                spacing: 8
                                Repeater {
                                    model: [
                                        { hdr: "Şampuanda Aranacak İçerikler (" + SelfCare.hairType + ")", body: SelfCare.hairCareRecommendation.shampooActives || "", col: root.accentPrimary },
                                        { hdr: "Saç Kremi & Maskede Aranacak İçerikler", body: SelfCare.hairCareRecommendation.conditionerActives || "", col: root.accentSecondary },
                                        { hdr: "Kaçınılması Gereken İçerikler", body: SelfCare.hairCareRecommendation.avoidIngredients || "", col: "#FCA5A5" },
                                        { hdr: "Uygulama İpucu", body: SelfCare.hairCareRecommendation.routineTip || "", col: "#FDE68A" }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: hCol.implicitHeight + 16
                                        radius: 8
                                        color: root.bgInput
                                        ColumnLayout {
                                            id: hCol
                                            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                            anchors.margins: 8
                                            spacing: 3
                                            Text { text: modelData.hdr; color: root.textMuted; font.pixelSize: 11; font.bold: true }
                                            Text { text: modelData.body; color: modelData.col; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Body Wash & Soap Guide
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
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
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Vücut Temizliği: Duş Jeli & Sabun Rehberi"; color: root.textPrimary; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true }
                            ComboBox {
                                model: SelfCare.bodyTypes
                                currentIndex: Math.max(0, model.indexOf(SelfCare.bodyType))
                                Layout.preferredWidth: 180
                                onActivated: SelfCare.bodyType = currentText
                            }
                        }
                        ScrollView {
                            id: bodyGuideScroll
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            contentWidth: availableWidth
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                            ColumnLayout {
                                width: Math.max(0, bodyGuideScroll.availableWidth - 8)
                                spacing: 8
                                Repeater {
                                    model: [
                                        { hdr: "Önerilen Temizleyici Türü (" + SelfCare.bodyType + ")", body: SelfCare.bodyWashRecommendation.recommendedType || "", col: root.accentPrimary },
                                        { hdr: "Etikette Aranacak İçerikler", body: SelfCare.bodyWashRecommendation.lookFor || "", col: root.accentSecondary },
                                        { hdr: "Kaçınılması Gerekenler", body: SelfCare.bodyWashRecommendation.avoid || "", col: "#FCA5A5" },
                                        { hdr: "Duş & Bakım İpucu", body: SelfCare.bodyWashRecommendation.tip || "", col: "#FDE68A" }
                                    ]
                                    delegate: Rectangle {
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: bCol.implicitHeight + 16
                                        radius: 8
                                        color: root.bgInput
                                        ColumnLayout {
                                            id: bCol
                                            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                            anchors.margins: 8
                                            spacing: 3
                                            Text { text: modelData.hdr; color: root.textMuted; font.pixelSize: 11; font.bold: true }
                                            Text { text: modelData.body; color: modelData.col; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 4: SUPPLEMENTS & INGREDIENT GLOSSARY =================
            RowLayout {
                spacing: 12

                // Supplements (Doctor/Dietitian Supervised)
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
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
                        Text { text: "Takviye Gıda Rehberi (Cilt · Saç · Tırnak)"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        Text { text: "⚠ Takviye gıdalar ilaç değildir; kan tahlili ve doktor/diyetisyen onayı olmadan yüksek doz başlanmamalıdır."; color: root.warningColor; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: SelfCare.supplementGuide
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                implicitHeight: supCol.implicitHeight + 16
                                radius: 8
                                color: root.bgInput
                                ColumnLayout {
                                    id: supCol
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 8
                                    spacing: 3
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.name; color: root.accentPrimary; font.pixelSize: 13; font.bold: true; Layout.fillWidth: true }
                                        Text { text: modelData.focus; color: root.accentSecondary; font.pixelSize: 10 }
                                    }
                                    Text { text: modelData.role; color: root.textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    Text { text: "Uzman Notu: " + modelData.caution; color: "#FDE68A"; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }

                // Ingredient Glossary
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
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
                        Text { text: "Aktif İçerik & Kullanım Sırası Sözlüğü"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        TextField {
                            placeholderText: "İçerik ara (ör. retinol, niacinamide, seramid, SPF, keratin)..."
                            Layout.fillWidth: true
                            text: SelfCare.ingredientQuery
                            onTextChanged: SelfCare.ingredientQuery = text
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: SelfCare.ingredientGlossary
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                implicitHeight: igCol.implicitHeight + 14
                                radius: 8
                                color: root.bgInput
                                ColumnLayout {
                                    id: igCol
                                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                                    anchors.margins: 7
                                    spacing: 2
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.name; color: root.accentSecondary; font.pixelSize: 12; font.bold: true; Layout.fillWidth: true }
                                        Text { text: modelData.area; color: root.textMuted; font.pixelSize: 10 }
                                    }
                                    Text { text: modelData.role; color: root.textPrimary; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    Text { text: "Kullanım: " + modelData.usageTip; color: "#A7F3D0"; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }
            }

            // ================= TAB 5: PROFILE & BACKUP =================
            ColumnLayout {
                spacing: 12

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 230
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        Text { text: "Kişisel Bakım Profilim"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        GridLayout {
                            columns: 2
                            columnSpacing: 12
                            rowSpacing: 8
                            Layout.fillWidth: true
                            Text { text: "Cilt Tipi:"; color: root.textMuted }
                            ComboBox { model: SelfCare.skinTypes; currentIndex: Math.max(0, model.indexOf(SelfCare.skinType)); Layout.fillWidth: true; onActivated: SelfCare.skinType = currentText }
                            Text { text: "Saç Tipi:"; color: root.textMuted }
                            ComboBox { model: SelfCare.hairTypes; currentIndex: Math.max(0, model.indexOf(SelfCare.hairType)); Layout.fillWidth: true; onActivated: SelfCare.hairType = currentText }
                            Text { text: "Vücut Tipi:"; color: root.textMuted }
                            ComboBox { model: SelfCare.bodyTypes; currentIndex: Math.max(0, model.indexOf(SelfCare.bodyType)); Layout.fillWidth: true; onActivated: SelfCare.bodyType = currentText }
                            Text { text: "Bakım Hedefleri:"; color: root.textMuted }
                            TextField { text: SelfCare.careGoals; Layout.fillWidth: true; onEditingFinished: SelfCare.careGoals = text }
                            Text { text: "Hassasiyetler:"; color: root.textMuted }
                            TextField { text: SelfCare.sensitivities; placeholderText: "ör. parfüm, alkol, sülfat"; Layout.fillWidth: true; onEditingFinished: SelfCare.sensitivities = text }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 140
                    radius: 10
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        Text { text: "Rapor & Yedekleme"; color: root.textPrimary; font.pixelSize: 15; font.bold: true }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: scReportPath; text: SelfCare.defaultExportDirectory() + "/selfcare-ozet.html"; Layout.fillWidth: true }
                            Button { text: "HTML Özet Dışa Aktar"; highlighted: true; onClicked: SelfCare.exportRoutineReportHtml(scReportPath.text) }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            TextField { id: scBackupPath; text: SelfCare.defaultExportDirectory() + "/selfcare-yedek.zsc-backup"; Layout.fillWidth: true }
                            Button { text: "Yedek Al"; onClicked: SelfCare.exportBackupJson(scBackupPath.text) }
                            Button { text: "Geri Yükle"; onClicked: SelfCare.importBackupJson(scBackupPath.text) }
                        }
                    }
                }

                Item { Layout.fillHeight: true }
            }
        }

        // Footer
        Text {
            text: SelfCare.statusMessage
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
                source: "qrc:/icons/zethropol-self-care.png"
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
                text: "Zethropol SelfCare"
                color: root.textPrimary
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Cilt · Saç · Vücut Bakım Rutinleri & İçerik Uyumluluğu"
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

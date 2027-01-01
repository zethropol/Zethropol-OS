import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    width: 1120
    height: 740
    minimumWidth: 860
    minimumHeight: 600
    visible: true
    title: "Zethropol PetCare — Evcil Hayvan Bakım, Aşı, Irk Tanıma & Ön Değerlendirme"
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
            accent: "#38BDF8", accentText: "#06101D", shadowColor: "#5938BDF8"
        },
        "Amber Night": {
            gradTop: "#140E08", gradMid: "#1C140C", gradBot: "#120C07",
            bgHeader: "#20170E", bgCard: "#231910", bgCardAlt: "#2B1F14",
            borderSubtle: "#4A3522", textPrimary: "#FEF3C7", textSecondary: "#D6B892",
            accent: "#F59E0B", accentText: "#1A1106", shadowColor: "#59F59E0B"
        },
        "Slate Mist": {
            gradTop: "#28303B", gradMid: "#2C3440", gradBot: "#252C36",
            bgHeader: "#323C4A", bgCard: "#36404E", bgCardAlt: "#252C36",
            borderSubtle: "#485466", textPrimary: "#E2E7EE", textSecondary: "#A5B2C4",
            accent: "#5BA8B8", accentText: "#142029", shadowColor: "#595BA8B8"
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
    readonly property color accent: activeTheme.accent
    readonly property color accentText: activeTheme.accentText
    readonly property color shadowColor: activeTheme.shadowColor
    readonly property color accentEmerald: "#10B981"
    readonly property color accentAmber: "#F59E0B"
    readonly property color accentDanger: "#EF4444"

    property int rightTab: 0
    property var checkedSymptoms: []
    property string triageSpecies: PetCare.selectedPet.speciesGroup || "Kuş"

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.activeTheme.gradTop }
            GradientStop { position: 0.5; color: root.activeTheme.gradMid }
            GradientStop { position: 1.0; color: root.activeTheme.gradBot }
        }
    }

    FileDialog {
        id: passportSaveDialog
        fileMode: FileDialog.SaveFile
        title: "Sağlık Pasaportunu Kaydet (Markdown)"
        nameFilters: ["Markdown (*.md)"]
        onAccepted: PetCare.exportPassport("md", selectedFile)
    }

    FileDialog {
        id: petPhotoDialog
        title: "Evcil Hayvan Fotoğrafı Seç"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: PetCare.setSelectedPetPhoto(selectedFile)
    }

    Dialog {
        id: confirmDeletePetDialog
        title: "Evcil Hayvan Kaydını Sil"
        modal: true
        anchors.centerIn: parent
        width: 390
        standardButtons: Dialog.Yes | Dialog.No
        Text {
            width: parent.width
            text: "\"" + (PetCare.selectedPet.name || "") + "\" kaydını ve tüm aşı/sağlık geçmişini silmek istediğinize emin misiniz?"
            color: root.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        onAccepted: PetCare.deleteSelectedPet()
    }

    Dialog {
        id: addPetDialog
        title: "Yeni Evcil Hayvan Ekle"
        modal: true
        anchors.centerIn: parent
        width: 500
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            var mm = String(pBirthMonth.currentIndex + 1).padStart(2, "0")
            var dd = String(pBirthDay.value).padStart(2, "0")
            var iso = pBirthYear.value + "-" + mm + "-" + dd
            PetCare.addPet(pName.text, pGroup.currentText, pBreed.text, iso, pChip.text, pAllergy.text, pVet.text, pPhone.text, pFood.text)
            pName.text = ""; pBreed.text = ""
        }
        ColumnLayout {
            anchors.fill: parent; spacing: 6
            TextField { id: pName; Layout.fillWidth: true; placeholderText: "Adı (örn. Maviş)" }
            RowLayout {
                Layout.fillWidth: true
                ComboBox { id: pGroup; model: ["Kedi", "Köpek", "Kuş", "Tavşan"]; Layout.fillWidth: true }
                TextField { id: pBreed; Layout.fillWidth: true; placeholderText: "Irk / Tür" }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Text { text: "Doğum:"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: pBirthDay; from: 1; to: 31; value: 1; implicitWidth: 86 }
                ComboBox { id: pBirthMonth; model: ["Ocak", "Şubat", "Mart", "Nisan", "Mayıs", "Haziran", "Temmuz", "Ağustos", "Eylül", "Ekim", "Kasım", "Aralık"]; implicitWidth: 110 }
                SpinBox { id: pBirthYear; from: 2005; to: 2030; value: 2024; implicitWidth: 96 }
            }
            TextField { id: pChip; Layout.fillWidth: true; placeholderText: "Mikroçip No (opsiyonel)" }
            TextField { id: pAllergy; Layout.fillWidth: true; placeholderText: "Alerji / Hassasiyet" }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: pVet; Layout.fillWidth: true; placeholderText: "Veteriner Kliniği" }
                TextField { id: pPhone; Layout.fillWidth: true; placeholderText: "Telefon" }
            }
            TextField { id: pFood; Layout.fillWidth: true; placeholderText: "Beslenme / Mama notu" }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 72; radius: 12; color: root.bgHeader; border.width: 1; border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
            RowLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 10
                Image {
                    source: "qrc:/icons/zethropol-pet-care.png"
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 42
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 2
                    RowLayout {
                        spacing: 8
                        Text { text: "Zethropol PetCare"; color: root.textPrimary; font.pixelSize: 19; font.bold: true }
                        Rectangle {
                            radius: 6; color: root.bgCardAlt; border.width: 1; border.color: root.borderSubtle
                            implicitWidth: pcVerLbl.implicitWidth + 12; implicitHeight: 20
                            Text { id: pcVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accent; font.pixelSize: 10; font.bold: true }
                        }
                    }
                    Text { text: "Aşı & Parazit · Randevu · Irk Tanıma · Zoonoz & Belirti Ön Değerlendirme"; color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                }
                ComboBox {
                    id: themeCombo
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                    implicitWidth: 124
                    font.pixelSize: 11
                    onActivated: uiSettings.themeName = currentText
                }
                Button { text: "Fotoğraf"; onClicked: petPhotoDialog.open() }
                Button { text: "Pasaport (.md)"; onClicked: passportSaveDialog.open() }
                Button { text: "+ Yeni Hayvan"; onClicked: addPetDialog.open() }
                Button { text: "Sil"; onClicked: confirmDeletePetDialog.open() }
            }
        }

        // Main Split
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 14

            // Left: Pet List
            Rectangle {
                Layout.preferredWidth: 280; Layout.fillHeight: true; radius: 12; color: root.bgCard; border.width: 1; border.color: root.borderSubtle
                layer.enabled: true
                layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 10; spacing: 8
                    TextField {
                        Layout.fillWidth: true
                        placeholderText: "Hayvan, tür veya ırk ara..."
                        onTextChanged: PetCare.searchQuery = text
                    }
                    ListView {
                        Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8; clip: true
                        model: PetCare.pets
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            width: ListView.view.width; height: 66; radius: 8
                            color: index === PetCare.selectedIndex ? root.bgCardAlt : root.bgHeader
                            border.width: 1
                            border.color: modelData.dueCount > 0 ? root.accentAmber : (index === PetCare.selectedIndex ? root.accent : root.borderSubtle)
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: { PetCare.selectedIndex = index; root.triageSpecies = modelData.speciesGroup } }
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 8; spacing: 8
                                Image {
                                    visible: modelData.photoUrl && modelData.photoUrl.length > 0
                                    source: modelData.photoUrl || ""
                                    Layout.preferredWidth: 44; Layout.preferredHeight: 44
                                    fillMode: Image.PreserveAspectCrop; clip: true
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 2
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.name; color: root.textPrimary; font.bold: true; font.pixelSize: 13; Layout.fillWidth: true; elide: Text.ElideRight }
                                        Text { visible: modelData.dueCount > 0; text: modelData.dueCount + " bakım"; color: root.accentAmber; font.bold: true; font.pixelSize: 10 }
                                    }
                                    Text { text: modelData.speciesGroup + " · " + modelData.breed; color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                }
                            }
                        }
                    }
                }
            }

            // Right: 4 Tabs
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; radius: 12; color: root.bgCard; border.width: 1; border.color: root.borderSubtle
                layer.enabled: true
                layer.effect: MultiEffect { shadowEnabled: true; shadowBlur: 0.72; shadowVerticalOffset: 4; shadowColor: root.shadowColor }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 16; spacing: 12

                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Repeater {
                            model: [
                                { idx: 0, label: "Kimlik & Aşılar" },
                                { idx: 1, label: "Randevu & Kilo" },
                                { idx: 2, label: "Ön Değerlendirme (Triyaj)" },
                                { idx: 3, label: "Irk Tanı" }
                            ]
                            delegate: Button {
                                text: modelData.label
                                onClicked: root.rightTab = modelData.idx
                                background: Rectangle { radius: 8; color: root.rightTab === modelData.idx ? root.accent : root.bgCardAlt; border.color: root.borderSubtle }
                                contentItem: Text { text: parent.text; color: root.textPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                    }

                    // Tab 0: Identity & Vaccines
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; visible: root.rightTab === 0; spacing: 10
                        Rectangle {
                            Layout.fillWidth: true; implicitHeight: 88; radius: 10; color: root.bgCardAlt; border.color: root.bgCardAlt
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 12; spacing: 3
                                Text { text: (PetCare.selectedPet.name || "") + " — " + (PetCare.selectedPet.breed || ""); color: root.textPrimary; font.bold: true; font.pixelSize: 16 }
                                Text { text: "Mikroçip: " + (PetCare.selectedPet.microchip || "-") + " · Veteriner: " + (PetCare.selectedPet.vetClinic || "-") + " (" + (PetCare.selectedPet.vetPhone || "-") + ")"; color: root.textSecondary; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: "Alerji/Hassasiyet: " + (PetCare.selectedPet.allergies || "-") + " · Beslenme: " + (PetCare.selectedPet.foodNote || "-"); color: root.accentEmerald; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: PetCare.selectedPet.vaccines || []
                            delegate: Rectangle {
                                width: ListView.view.width; height: 48; radius: 8; color: root.bgCardAlt
                                border.color: modelData.urgent ? root.accentAmber : root.borderSubtle
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 1
                                        Text { text: modelData.name; color: root.textPrimary; font.bold: true; font.pixelSize: 13 }
                                        Text { text: "Son: " + modelData.lastDone + " · " + modelData.statusText; color: modelData.urgent ? root.accentAmber : root.textSecondary; font.pixelSize: 11 }
                                    }
                                    Button {
                                        text: "Yapıldı"
                                        onClicked: PetCare.markVaccineDone(index)
                                        background: Rectangle { radius: 6; color: root.accentEmerald; border.color: root.accentEmerald }
                                        contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }
                    }

                    // Tab 1: Appointments & Weight/Health Logs
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; visible: root.rightTab === 1; spacing: 10
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            TextField { id: appDate; placeholderText: "Tarih (2026-12-30 14:00)"; Layout.preferredWidth: 165; color: root.textPrimary; background: Rectangle { radius: 6; color: root.bgCardAlt; border.color: root.borderSubtle } }
                            TextField { id: appReason; placeholderText: "Randevu nedeni (Kontrol / Aşı...)"; Layout.fillWidth: true; color: root.textPrimary; background: Rectangle { radius: 6; color: root.bgCardAlt; border.color: root.borderSubtle } }
                            Button {
                                text: "Randevu Ekle"
                                onClicked: { PetCare.addAppointment(appDate.text, PetCare.selectedPet.vetClinic || "Klinik", appReason.text); appDate.text = ""; appReason.text = "" }
                                background: Rectangle { radius: 6; color: root.accent }
                                contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            TextField { id: weightField; placeholderText: "Kilo (kg)"; Layout.preferredWidth: 90; color: root.textPrimary; background: Rectangle { radius: 6; color: root.bgCardAlt; border.color: root.borderSubtle } }
                            TextField { id: logNote; placeholderText: "Muayene / ilaç / sağlık notu..."; Layout.fillWidth: true; color: root.textPrimary; background: Rectangle { radius: 6; color: root.bgCardAlt; border.color: root.borderSubtle } }
                            Button {
                                text: "Kayıt Ekle"
                                onClicked: { PetCare.addHealthLog(parseFloat(weightField.text) || 0, logNote.text); logNote.text = "" }
                                background: Rectangle { radius: 6; color: root.bgCardAlt; border.color: root.borderSubtle }
                                contentItem: Text { text: parent.text; color: root.accent; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: PetCare.selectedPet.healthLogs || []
                            delegate: Rectangle {
                                width: ListView.view.width; height: 40; radius: 8; color: root.bgCardAlt
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    Text { text: modelData.date; color: root.textSecondary; font.pixelSize: 11 }
                                    Text { text: modelData.note; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { visible: modelData.weightKg > 0; text: modelData.weightKg + " kg"; color: root.accent; font.bold: true; font.pixelSize: 11 }
                                }
                            }
                        }
                    }

                    // Tab 2: Symptom Triage & Zoonosis Safety
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; visible: root.rightTab === 2; spacing: 10
                        RowLayout {
                            Layout.fillWidth: true; spacing: 10
                            ComboBox {
                                id: triageGroupBox
                                model: ["Kuş", "Kedi", "Köpek", "Tavşan"]
                                onActivated: { root.triageSpecies = currentText; root.checkedSymptoms = [] }
                            }
                            Button {
                                text: "Ön Değerlendirme Yap"
                                onClicked: PetCare.evaluateSymptoms(triageGroupBox.currentText, root.checkedSymptoms)
                                background: Rectangle { radius: 8; color: root.accentEmerald; border.color: root.accentEmerald }
                                contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                            Button {
                                text: "Veteriner Özetini Kopyala"
                                onClicked: PetCare.copyVetSummaryToClipboard()
                                background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.borderSubtle }
                                contentItem: Text { text: parent.text; color: root.accent; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true; Layout.preferredHeight: 170; spacing: 4; clip: true
                            model: PetCare.symptomsForSpecies(triageGroupBox.currentText)
                            delegate: CheckBox {
                                text: modelData.label
                                onToggled: {
                                    var arr = root.checkedSymptoms.slice()
                                    var pos = arr.indexOf(modelData.id)
                                    if (checked && pos < 0) arr.push(modelData.id)
                                    if (!checked && pos >= 0) arr.splice(pos, 1)
                                    root.checkedSymptoms = arr
                                }
                                contentItem: Text { text: parent.text; color: root.textPrimary; font.pixelSize: 12; leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter; wrapMode: Text.Wrap }
                            }
                        }

                        Rectangle {
                            visible: PetCare.triageResult.zoonosisRisk === true
                            Layout.fillWidth: true; implicitHeight: 68; radius: 8; color: "#450A0A"; border.color: root.accentDanger
                            Text {
                                anchors.fill: parent; anchors.margins: 10
                                text: PetCare.triageResult.zoonosisMessage || ""
                                color: "#FECACA"; font.bold: true; font.pixelSize: 12; wrapMode: Text.Wrap
                            }
                        }

                        ScrollView {
                            Layout.fillWidth: true; Layout.fillHeight: true
                            TextArea {
                                readOnly: true; wrapMode: TextArea.Wrap
                                text: PetCare.triageResult.vetSummary || "Belirtileri işaretleyip 'Ön Değerlendirme Yap' düğmesine basın. Kesin tanı için her zaman veteriner hekime başvurun."
                                color: root.textSecondary; font.pixelSize: 12
                                background: Rectangle { radius: 8; color: root.bgCardAlt; border.color: root.bgCardAlt }
                            }
                        }
                    }

                    // Tab 3: Breed Identification
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; visible: root.rightTab === 3; spacing: 10
                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 12; rowSpacing: 8
                            Text { text: "Tür Grubu"; color: root.textSecondary; font.pixelSize: 12 }
                            ComboBox { id: bGroup; Layout.fillWidth: true; model: ["Kedi", "Köpek", "Kuş", "Tavşan"] }
                            Text { text: "Tüy Uzunluğu"; color: root.textSecondary; font.pixelSize: 12 }
                            ComboBox { id: bCoat; Layout.fillWidth: true; model: ["Kısa", "Orta", "Uzun"] }
                            Text { text: "Renk / Desen"; color: root.textSecondary; font.pixelSize: 12 }
                            ComboBox { id: bColor; Layout.fillWidth: true; model: ["Tekir / Çizgili", "Gri / Mavi", "Beyaz", "Sarman / Altın", "Renkli / Yeşil-Mavi", "Renkli / Siyah Maskeli", "Gri / Sarı Yanak", "Benekli / Alacalı"] }
                            Text { text: "Kulak / Gaga"; color: root.textSecondary; font.pixelSize: 12 }
                            ComboBox { id: bEar; Layout.fillWidth: true; model: ["Dik Kulak", "Kıvrık / Düşük Kulak", "Kıvrık Gaga"] }
                            Text { text: "Boyut"; color: root.textSecondary; font.pixelSize: 12 }
                            ComboBox { id: bSize; Layout.fillWidth: true; model: ["Küçük", "Orta", "Büyük"] }
                        }
                        Button {
                            text: "Irk / Tür Eşleştir"
                            onClicked: PetCare.identifyBreed(bGroup.currentText, bCoat.currentText, bColor.currentText, bEar.currentText, bSize.currentText)
                            background: Rectangle { radius: 8; color: root.accentEmerald; border.color: root.accentEmerald }
                            contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: PetCare.breedResults
                            delegate: Rectangle {
                                width: ListView.view.width; height: 58; radius: 8; color: root.bgCardAlt; border.color: root.accentEmerald
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 2
                                        Text { text: modelData.breed + " (%" + modelData.matchScore + " eşleşme)"; color: root.textPrimary; font.bold: true; font.pixelSize: 13 }
                                        Text { text: modelData.careTip; color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button {
                                        text: "Hayvanım Olarak Ekle"
                                        onClicked: {
                                            PetCare.addPet(modelData.breed, modelData.speciesGroup, modelData.breed, "", "-", "-", "-", "-", modelData.careTip)
                                            root.rightTab = 0
                                        }
                                        background: Rectangle { radius: 6; color: root.accent }
                                        contentItem: Text { text: parent.text; color: root.textPrimary; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Text { text: PetCare.statusMessage; color: root.accent; font.pixelSize: 12 }
    }

    // Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 9999
        color: root.bgCanvas
        visible: opacity > 0.01
        opacity: 1.0

        ColumnLayout {
            anchors.centerIn: parent
            spacing: 16

            Image {
                id: splashLogo
                source: "qrc:/icons/zethropol-pet-care.png"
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
                text: "Zethropol PetCare"
                color: root.textPrimary
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Evcil Hayvan Bakımı · Aşı Takvimi · Irk Tanıma"
                color: root.textSecondary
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

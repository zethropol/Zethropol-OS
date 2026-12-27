import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1080
    height: 720
    minimumWidth: 840
    minimumHeight: 580
    visible: true
    title: "Zethropol PetCare — Evcil Hayvan Bakım, Aşı, Irk Tanıma & Ön Değerlendirme"
    color: "#0B1020"

    property int rightTab: 0
    property var checkedSymptoms: []
    property string triageSpecies: PetCare.selectedPet.speciesGroup || "Kuş"

    FileDialog {
        id: passportSaveDialog
        fileMode: FileDialog.SaveFile
        title: "Sağlık Pasaportunu Kaydet (Markdown)"
        onAccepted: PetCare.exportPassport("md", selectedFile)
    }

    Dialog {
        id: addPetDialog
        title: "Yeni Evcil Hayvan Ekle"
        modal: true
        anchors.centerIn: parent
        width: 480
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            PetCare.addPet(pName.text, pGroup.currentText, pBreed.text, pBirth.text, pChip.text, pAllergy.text, pVet.text, pPhone.text, pFood.text)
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
                TextField { id: pBirth; Layout.fillWidth: true; placeholderText: "Doğum (YYYY-AA-GG)" }
                TextField { id: pChip; Layout.fillWidth: true; placeholderText: "Mikroçip No" }
            }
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
            Layout.fillWidth: true; implicitHeight: 68; radius: 12; color: "#131B2E"; border.color: "#1E293B"
            RowLayout {
                anchors.fill: parent; anchors.margins: 14; spacing: 10
                Image {
                    source: "qrc:/icons/zethropol-pet-care.png"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }
                ColumnLayout {
                    spacing: 2
                    Text { text: "Zethropol PetCare"; color: "#F8FAFC"; font.pixelSize: 20; font.bold: true }
                    Text { text: "Aşı & Parazit · Randevu · Irk Tanıma · Zoonoz & Belirti Ön Değerlendirme"; color: "#94A3B8"; font.pixelSize: 11 }
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: "Pasaport Dışa Aktar"
                    onClicked: passportSaveDialog.open()
                    background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                    contentItem: Text { text: parent.text; color: "#38BDF8"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
                Button {
                    text: "+ Yeni Hayvan"
                    onClicked: addPetDialog.open()
                    background: Rectangle { radius: 8; color: "#0284C7"; border.color: "#38BDF8" }
                    contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Main Split
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 14

            // Left: Pet List
            Rectangle {
                Layout.preferredWidth: 270; Layout.fillHeight: true; radius: 12; color: "#131B2E"; border.color: "#1E293B"
                ListView {
                    anchors.fill: parent; anchors.margins: 12; spacing: 8; clip: true
                    model: PetCare.pets
                    delegate: Rectangle {
                        width: ListView.view.width; height: 64; radius: 8
                        color: index === PetCare.selectedIndex ? "#1E3A8A" : "#0F172A"
                        border.color: modelData.dueCount > 0 ? "#F59E0B" : (index === PetCare.selectedIndex ? "#38BDF8" : "#1E293B")
                        MouseArea { anchors.fill: parent; onClicked: { PetCare.selectedIndex = index; root.triageSpecies = modelData.speciesGroup } }
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 10; spacing: 2
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: modelData.name; color: "#F8FAFC"; font.bold: true; font.pixelSize: 14; Layout.fillWidth: true }
                                Text { visible: modelData.dueCount > 0; text: modelData.dueCount + " bakım"; color: "#FCD34D"; font.bold: true; font.pixelSize: 11 }
                            }
                            Text { text: modelData.speciesGroup + " · " + modelData.breed; color: "#94A3B8"; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                        }
                    }
                }
            }

            // Right: 4 Tabs
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; radius: 12; color: "#131B2E"; border.color: "#1E293B"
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
                                background: Rectangle { radius: 8; color: root.rightTab === modelData.idx ? "#1D4ED8" : "#0F172A"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                    }

                    // Tab 0: Identity & Vaccines
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; visible: root.rightTab === 0; spacing: 10
                        Rectangle {
                            Layout.fillWidth: true; implicitHeight: 88; radius: 10; color: "#0F172A"; border.color: "#1E293B"
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 12; spacing: 3
                                Text { text: (PetCare.selectedPet.name || "") + " — " + (PetCare.selectedPet.breed || ""); color: "#F8FAFC"; font.bold: true; font.pixelSize: 16 }
                                Text { text: "Mikroçip: " + (PetCare.selectedPet.microchip || "-") + " · Veteriner: " + (PetCare.selectedPet.vetClinic || "-") + " (" + (PetCare.selectedPet.vetPhone || "-") + ")"; color: "#94A3B8"; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: "Alerji/Hassasiyet: " + (PetCare.selectedPet.allergies || "-") + " · Beslenme: " + (PetCare.selectedPet.foodNote || "-"); color: "#6EE7B7"; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: PetCare.selectedPet.vaccines || []
                            delegate: Rectangle {
                                width: ListView.view.width; height: 48; radius: 8; color: "#0F172A"
                                border.color: modelData.urgent ? "#F59E0B" : "#1E293B"
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 1
                                        Text { text: modelData.name; color: "#F8FAFC"; font.bold: true; font.pixelSize: 13 }
                                        Text { text: "Son: " + modelData.lastDone + " · " + modelData.statusText; color: modelData.urgent ? "#FCD34D" : "#94A3B8"; font.pixelSize: 11 }
                                    }
                                    Button {
                                        text: "Yapıldı"
                                        onClicked: PetCare.markVaccineDone(index)
                                        background: Rectangle { radius: 6; color: "#065F46"; border.color: "#10B981" }
                                        contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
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
                            TextField { id: appDate; placeholderText: "Tarih (2026-12-30 14:00)"; Layout.preferredWidth: 165; color: "#F8FAFC"; background: Rectangle { radius: 6; color: "#0F172A"; border.color: "#334155" } }
                            TextField { id: appReason; placeholderText: "Randevu nedeni (Kontrol / Aşı...)"; Layout.fillWidth: true; color: "#F8FAFC"; background: Rectangle { radius: 6; color: "#0F172A"; border.color: "#334155" } }
                            Button {
                                text: "Randevu Ekle"
                                onClicked: { PetCare.addAppointment(appDate.text, PetCare.selectedPet.vetClinic || "Klinik", appReason.text); appDate.text = ""; appReason.text = "" }
                                background: Rectangle { radius: 6; color: "#0284C7" }
                                contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            TextField { id: weightField; placeholderText: "Kilo (kg)"; Layout.preferredWidth: 90; color: "#F8FAFC"; background: Rectangle { radius: 6; color: "#0F172A"; border.color: "#334155" } }
                            TextField { id: logNote; placeholderText: "Muayene / ilaç / sağlık notu..."; Layout.fillWidth: true; color: "#F8FAFC"; background: Rectangle { radius: 6; color: "#0F172A"; border.color: "#334155" } }
                            Button {
                                text: "Kayıt Ekle"
                                onClicked: { PetCare.addHealthLog(parseFloat(weightField.text) || 0, logNote.text); logNote.text = "" }
                                background: Rectangle { radius: 6; color: "#1E293B"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#38BDF8"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: PetCare.selectedPet.healthLogs || []
                            delegate: Rectangle {
                                width: ListView.view.width; height: 40; radius: 8; color: "#0F172A"
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    Text { text: modelData.date; color: "#64748B"; font.pixelSize: 11 }
                                    Text { text: modelData.note; color: "#E2E8F0"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { visible: modelData.weightKg > 0; text: modelData.weightKg + " kg"; color: "#38BDF8"; font.bold: true; font.pixelSize: 11 }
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
                                background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                                contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                            Button {
                                text: "Veteriner Özetini Kopyala"
                                onClicked: PetCare.copyVetSummaryToClipboard()
                                background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#38BDF8"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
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
                                contentItem: Text { text: parent.text; color: "#E2E8F0"; font.pixelSize: 12; leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter; wrapMode: Text.Wrap }
                            }
                        }

                        Rectangle {
                            visible: PetCare.triageResult.zoonosisRisk === true
                            Layout.fillWidth: true; implicitHeight: 68; radius: 8; color: "#450A0A"; border.color: "#EF4444"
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
                                color: "#CBD5E1"; font.pixelSize: 12
                                background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#1E293B" }
                            }
                        }
                    }

                    // Tab 3: Breed Identification
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; visible: root.rightTab === 3; spacing: 10
                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 12; rowSpacing: 8
                            Text { text: "Tür Grubu"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: bGroup; Layout.fillWidth: true; model: ["Kedi", "Köpek", "Kuş", "Tavşan"] }
                            Text { text: "Tüy Uzunluğu"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: bCoat; Layout.fillWidth: true; model: ["Kısa", "Orta", "Uzun"] }
                            Text { text: "Renk / Desen"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: bColor; Layout.fillWidth: true; model: ["Tekir / Çizgili", "Gri / Mavi", "Beyaz", "Sarman / Altın", "Renkli / Yeşil-Mavi", "Renkli / Siyah Maskeli", "Gri / Sarı Yanak", "Benekli / Alacalı"] }
                            Text { text: "Kulak / Gaga"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: bEar; Layout.fillWidth: true; model: ["Dik Kulak", "Kıvrık / Düşük Kulak", "Kıvrık Gaga"] }
                            Text { text: "Boyut"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: bSize; Layout.fillWidth: true; model: ["Küçük", "Orta", "Büyük"] }
                        }
                        Button {
                            text: "Irk / Tür Eşleştir"
                            onClicked: PetCare.identifyBreed(bGroup.currentText, bCoat.currentText, bColor.currentText, bEar.currentText, bSize.currentText)
                            background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                            contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: PetCare.breedResults
                            delegate: Rectangle {
                                width: ListView.view.width; height: 58; radius: 8; color: "#0F172A"; border.color: "#10B981"
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 2
                                        Text { text: modelData.breed + " (%" + modelData.matchScore + " eşleşme)"; color: "#F8FAFC"; font.bold: true; font.pixelSize: 13 }
                                        Text { text: modelData.careTip; color: "#94A3B8"; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button {
                                        text: "Hayvanım Olarak Ekle"
                                        onClicked: {
                                            PetCare.addPet(modelData.breed, modelData.speciesGroup, modelData.breed, "", "-", "-", "-", "-", modelData.careTip)
                                            root.rightTab = 0
                                        }
                                        background: Rectangle { radius: 6; color: "#0284C7" }
                                        contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Text { text: PetCare.statusMessage; color: "#38BDF8"; font.pixelSize: 12 }
    }

    // Startup Logo Splash Overlay
    Rectangle {
        id: splashOverlay
        anchors.fill: parent
        z: 9999
        color: "#0B1020"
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
                color: "#F8FAFC"
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Evcil Hayvan Bakımı · Aşı Takvimi · Irk Tanıma"
                color: "#94A3B8"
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

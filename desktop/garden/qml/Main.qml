import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1060
    height: 700
    minimumWidth: 820
    minimumHeight: 560
    visible: true
    title: "Zethropol Garden — Bitki Bakımı, Tanıma & Gelişim Takibi"
    color: "#0B1020"

    property int rightTab: 0

    FileDialog {
        id: photoDialog
        title: "Bitki Fotoğrafı Seç"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)", "Tüm Dosyalar (*)"]
        onAccepted: {
            var color = Garden.analyzePlantPhoto(selectedFile)
            var idx = flowerBox.find(color)
            if (idx >= 0) flowerBox.currentIndex = idx
            Garden.identifyByTraits(leafBox.currentText, flowerBox.currentText, formBox.currentText, traitBox.currentText)
        }
    }

    Dialog {
        id: newSpeciesDialog
        title: "Yeni Bitki Türünü Kataloga & Bahçeye Ekle"
        modal: true
        anchors.centerIn: parent
        width: 460
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (Garden.addSpeciesToCatalog(spName.text, leafBox.currentText, flowerBox.currentText,
                                           formBox.currentText, traitBox.currentText, spDays.value,
                                           spLight.currentText, spTip.text)) {
                Garden.addPlant(spName.text, spName.text, "Salon", spLight.currentText, spDays.value, spTip.text)
                spName.text = ""
                spTip.text = ""
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: spName; Layout.fillWidth: true; placeholderText: "Yeni bitki türü adı (örn. Begonya)" }
            RowLayout {
                Layout.fillWidth: true
                ComboBox { id: spLight; model: ["Az Işık", "Yarı Gölge", "Aydınlık Dolaylı", "Direkt Güneş"]; Layout.fillWidth: true }
                SpinBox { id: spDays; from: 1; to: 45; value: 5 }
            }
            TextField { id: spTip; Layout.fillWidth: true; placeholderText: "Bakım notu..." }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 68
            radius: 12
            color: "#131B2E"
            border.color: "#1E293B"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-garden.png"
                    Layout.preferredWidth: 44
                    Layout.preferredHeight: 44
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    spacing: 2
                    Text { text: "Zethropol Garden"; color: "#F8FAFC"; font.pixelSize: 20; font.bold: true }
                    Text { text: "Bitki Bakımı · Sulama Takibi · Özellik & Fotoğraf ile Tür Tanıma"; color: "#94A3B8"; font.pixelSize: 11 }
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "Bitki Tanı (Sihirbaz)"
                    onClicked: root.rightTab = 1
                    background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                    contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Main Split
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            // Left: My Plants
            Rectangle {
                Layout.preferredWidth: 310
                Layout.fillHeight: true
                radius: 12
                color: "#131B2E"
                border.color: "#1E293B"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    CheckBox {
                        text: "Yalnızca Bugün Sulanacaklar"
                        checked: Garden.onlyDueWatering
                        onToggled: Garden.onlyDueWatering = checked
                        contentItem: Text {
                            text: parent.text; color: "#E2E8F0"; font.pixelSize: 12
                            leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 6
                        clip: true
                        model: Garden.plants
                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 60
                            radius: 8
                            color: index === Garden.selectedIndex ? "#064E3B" : "#0F172A"
                            border.color: modelData.due ? "#F59E0B" : (index === Garden.selectedIndex ? "#10B981" : "#1E293B")

                            MouseArea {
                                anchors.fill: parent
                                onClicked: { Garden.selectedIndex = index; root.rightTab = 0 }
                            }

                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 10; spacing: 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text { text: modelData.name; color: "#F8FAFC"; font.bold: true; font.pixelSize: 13; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { text: modelData.wateringBadge; color: modelData.due ? "#FCD34D" : "#6EE7B7"; font.pixelSize: 11; font.bold: true }
                                }
                                Text { text: modelData.species + " · " + modelData.location; color: "#94A3B8"; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }
                    }
                }
            }

            // Right: Care & Identify Tabs
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: "#131B2E"
                border.color: "#1E293B"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Button {
                            text: "Bakım & Gelişim"
                            onClicked: root.rightTab = 0
                            background: Rectangle { radius: 8; color: root.rightTab === 0 ? "#047857" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: "Bitki Tanı & Katalog"
                            onClicked: root.rightTab = 1
                            background: Rectangle { radius: 8; color: root.rightTab === 1 ? "#047857" : "#0F172A"; border.color: "#334155" }
                            contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                    }

                    // Tab 0: Plant Care & Growth Log
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        visible: root.rightTab === 0
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 2
                                Text { text: Garden.selectedPlant.name || "Bitki Seçin"; color: "#F8FAFC"; font.pixelSize: 18; font.bold: true }
                                Text {
                                    text: (Garden.selectedPlant.species || "") + " · Işık: " + (Garden.selectedPlant.lightNeed || "-") + " · Her " + (Garden.selectedPlant.wateringDays || 0) + " günde bir"
                                    color: "#94A3B8"; font.pixelSize: 12
                                }
                            }
                            Button {
                                text: "Suladım"
                                onClicked: Garden.waterSelectedPlant()
                                background: Rectangle { radius: 8; color: "#0284C7"; border.color: "#38BDF8" }
                                contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }

                        Text {
                            text: "Bakım İpucu: " + (Garden.selectedPlant.careTip || "-")
                            color: "#6EE7B7"; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            TextField {
                                id: logNoteField
                                Layout.fillWidth: true
                                placeholderText: "Gelişim notu (örn. 2 yeni yaprak açtı)..."
                                color: "#F8FAFC"; placeholderTextColor: "#64748B"
                                background: Rectangle { radius: 8; color: "#0F172A"; border.color: "#334155" }
                            }
                            SpinBox { id: heightSpin; from: 0; to: 300; value: 0 }
                            Button {
                                text: "Not Ekle"
                                onClicked: {
                                    Garden.addGrowthLog(logNoteField.text, heightSpin.value)
                                    logNoteField.text = ""
                                }
                                background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#38BDF8"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: Garden.selectedPlant.logs || []
                            delegate: Rectangle {
                                width: ListView.view.width; height: 40; radius: 8
                                color: "#0F172A"; border.color: "#1E293B"
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    Text { text: modelData.date; color: "#64748B"; font.pixelSize: 11 }
                                    Text { text: modelData.note; color: "#E2E8F0"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { visible: modelData.heightCm > 0; text: modelData.heightCm + " cm"; color: "#34D399"; font.bold: true; font.pixelSize: 11 }
                                }
                            }
                        }
                    }

                    // Tab 1: Identify by Traits & Photo
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        visible: root.rightTab === 1
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true; spacing: 10
                            Button {
                                text: "Fotoğraftan Analiz Et"
                                onClicked: photoDialog.open()
                                background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#38BDF8" }
                                contentItem: Text { text: parent.text; color: "#38BDF8"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                            Button {
                                text: "Özelliklerden Tür Bul"
                                onClicked: Garden.identifyByTraits(leafBox.currentText, flowerBox.currentText, formBox.currentText, traitBox.currentText)
                                background: Rectangle { radius: 8; color: "#065F46"; border.color: "#10B981" }
                                contentItem: Text { text: parent.text; color: "#ECFDF5"; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                            Item { Layout.fillWidth: true }
                            Button {
                                text: "+ Listede Yoksa Kataloga Ekle"
                                onClicked: newSpeciesDialog.open()
                                background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                                contentItem: Text { text: parent.text; color: "#FCD34D"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            }
                        }

                        GridLayout {
                            Layout.fillWidth: true; columns: 2; columnSpacing: 12; rowSpacing: 8
                            Text { text: "Yaprak Şekli"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: leafBox; Layout.fillWidth: true; model: ["Delikli / Parçalı", "İnce Uzun / Kılıç", "Büyük Oval", "Küçük Oval", "Etli / Kalın", "Kalp Şeklinde", "Dikenli / Gövde"] }

                            Text { text: "Çiçek Rengi"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: flowerBox; Layout.fillWidth: true; model: ["Çiçeksiz", "Beyaz", "Pembe / Mor", "Sarı / Turuncu", "Kırmızı"] }

                            Text { text: "Bitki Formu"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: formBox; Layout.fillWidth: true; model: ["Dik / Gövdeli", "Rozet / Bodur", "Sarmaşık / Sarkıcı"] }

                            Text { text: "Özel İpucu"; color: "#CBD5E1"; font.pixelSize: 12 }
                            ComboBox { id: traitBox; Layout.fillWidth: true; model: ["Yok", "Kokulu / Aromatik", "Alacalı / Benekli", "Dikenli"] }
                        }

                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8; clip: true
                            model: Garden.identifyResults
                            delegate: Rectangle {
                                width: ListView.view.width; height: 62; radius: 8
                                color: "#0F172A"; border.color: "#10B981"
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 2
                                        Text { text: modelData.species + " (%" + modelData.matchScore + " eşleşme)"; color: "#F8FAFC"; font.bold: true; font.pixelSize: 13 }
                                        Text { text: "Işık: " + modelData.lightNeed + " · Sulama: " + modelData.wateringDays + " günde bir · " + modelData.careTip; color: "#94A3B8"; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button {
                                        text: "Bahçeme Ekle"
                                        onClicked: {
                                            Garden.addPlant(modelData.species, modelData.species, "Salon", modelData.lightNeed, modelData.wateringDays, modelData.careTip)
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

        Text { text: Garden.statusMessage; color: "#34D399"; font.pixelSize: 12 }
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
                source: "qrc:/icons/zethropol-garden.png"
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
                text: "Zethropol Garden"
                color: "#F8FAFC"
                font.pixelSize: 26
                font.bold: true
                Layout.alignment: Qt.AlignHCenter
                opacity: 0.0
            }

            Text {
                id: splashSubtitle
                text: "Bitki Bakımı · Sulama Takibi · Tür Tanıma"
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

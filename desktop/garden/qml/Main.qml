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
    title: "Zethropol Garden — Bitki Bakımı, Tanıma & Gelişim Takibi"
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
        id: photoDialog
        title: "Bitki Fotoğrafı Seç (Tür Analizi)"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)", "Tüm Dosyalar (*)"]
        onAccepted: {
            var color = Garden.analyzePlantPhoto(selectedFile)
            var idx = flowerBox.find(color)
            if (idx >= 0) flowerBox.currentIndex = idx
            Garden.identifyByTraits(leafBox.currentText, flowerBox.currentText, formBox.currentText, traitBox.currentText)
        }
    }

    FileDialog {
        id: plantPhotoDialog
        title: "Bitki Profil Fotoğrafı Seç"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: Garden.setSelectedPlantPhoto(selectedFile)
    }

    Dialog {
        id: addPlantDialog
        title: "Yeni Bitki Ekle"
        modal: true
        anchors.centerIn: parent
        width: 460
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            if (Garden.addPlant(apName.text, apSpecies.text, apLocation.text, apLight.currentText, apWater.value, apTip.text, apFert.value)) {
                apName.text = ""; apSpecies.text = ""; apTip.text = ""
            }
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: apName; Layout.fillWidth: true; placeholderText: "Bitki adı (örn. Salon Monstera)" }
            TextField { id: apSpecies; Layout.fillWidth: true; placeholderText: "Tür (örn. Monstera Deliciosa)" }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: apLocation; Layout.fillWidth: true; text: "Salon"; placeholderText: "Konum" }
                ComboBox { id: apLight; model: ["Az Işık", "Yarı Gölge", "Aydınlık Dolaylı", "Direkt Güneş"]; Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Sulama (gün):"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: apWater; from: 1; to: 60; value: 7 }
                Text { text: "Gübre (gün):"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: apFert; from: 7; to: 180; value: 30 }
            }
            TextField { id: apTip; Layout.fillWidth: true; placeholderText: "Bakım ipucu..." }
        }
    }

    Dialog {
        id: editPlantDialog
        title: "Bitki Bilgilerini Düzenle"
        modal: true
        anchors.centerIn: parent
        width: 460
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: {
            Garden.updateSelectedPlant(epName.text, epSpecies.text, epLocation.text, epLight.currentText, epWater.value, epFert.value, epTip.text)
        }
        ColumnLayout {
            anchors.fill: parent
            spacing: 8
            TextField { id: epName; Layout.fillWidth: true; placeholderText: "Bitki adı" }
            TextField { id: epSpecies; Layout.fillWidth: true; placeholderText: "Tür" }
            RowLayout {
                Layout.fillWidth: true
                TextField { id: epLocation; Layout.fillWidth: true; placeholderText: "Konum" }
                ComboBox { id: epLight; model: ["Az Işık", "Yarı Gölge", "Aydınlık Dolaylı", "Direkt Güneş"]; Layout.fillWidth: true }
            }
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Sulama (gün):"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: epWater; from: 1; to: 60; value: 7 }
                Text { text: "Gübre (gün):"; color: root.textSecondary; font.pixelSize: 11 }
                SpinBox { id: epFert; from: 7; to: 180; value: 30 }
            }
            TextField { id: epTip; Layout.fillWidth: true; placeholderText: "Bakım ipucu..." }
        }
    }

    Dialog {
        id: confirmDeletePlantDialog
        title: "Bitkiyi Sil"
        modal: true
        anchors.centerIn: parent
        width: 380
        standardButtons: Dialog.Yes | Dialog.No
        Text {
            width: parent.width
            text: "\"" + (Garden.selectedPlant.name || "") + "\" bitkisini ve tüm gelişim kayıtlarını silmek istediğinize emin misiniz?"
            color: root.textPrimary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        onAccepted: Garden.deleteSelectedPlant()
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
        anchors.margins: 16
        spacing: 12

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 68
            radius: 12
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

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Image {
                    source: "qrc:/icons/zethropol-garden.png"
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 42
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    spacing: 2
                    RowLayout {
                        spacing: 8
                        Text { text: "Zethropol Garden"; color: root.textPrimary; font.pixelSize: 19; font.bold: true }
                        Rectangle {
                            radius: 6
                            color: root.bgCardAlt
                            border.width: 1
                            border.color: root.borderSubtle
                            implicitWidth: verLbl.implicitWidth + 12
                            implicitHeight: 20
                            Text { id: verLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accent; font.pixelSize: 10; font.bold: true }
                        }
                    }
                    Text { text: "Bitki Bakımı · Sulama & Gübreleme Takibi · Tür Tanıma & Gelişim Grafiği"; color: root.textSecondary; font.pixelSize: 11 }
                }

                Item { Layout.fillWidth: true }

                ComboBox {
                    id: themeCombo
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: Math.max(0, model.indexOf(uiSettings.themeName))
                    implicitWidth: 126
                    font.pixelSize: 11
                    onActivated: uiSettings.themeName = currentText
                }

                Button {
                    text: "Bitki Tanı (Sihirbaz)"
                    onClicked: root.rightTab = 1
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
                Layout.preferredWidth: 326
                Layout.fillHeight: true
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
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: "Bitki, tür veya konum ara..."
                            onTextChanged: Garden.searchQuery = text
                        }
                        Button {
                            text: "+ Ekle"
                            onClicked: addPlantDialog.open()
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        CheckBox {
                            id: dueOnlyCheck
                            text: "Yalnızca Sulanacaklar"
                            checked: Garden.onlyDueWatering
                            onToggled: Garden.onlyDueWatering = checked
                            Layout.fillWidth: true
                            contentItem: Text {
                                text: dueOnlyCheck.text; color: root.textPrimary; font.pixelSize: 11
                                leftPadding: dueOnlyCheck.indicator.width + 6; verticalAlignment: Text.AlignVCenter
                            }
                        }
                        Button {
                            visible: Garden.dueCount > 0
                            text: "Hepsini Sula (" + Garden.dueCount + ")"
                            font.pixelSize: 11
                            onClicked: Garden.waterAllDuePlants()
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 6
                        clip: true
                        model: Garden.plants
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            width: ListView.view.width
                            height: 66
                            radius: 8
                            color: index === Garden.selectedIndex ? root.bgCardAlt : root.bgHeader
                            border.width: 1
                            border.color: modelData.due ? root.accentAmber : (index === Garden.selectedIndex ? root.accent : root.borderSubtle)

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: { Garden.selectedIndex = index; root.rightTab = 0 }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 8

                                Image {
                                    visible: modelData.photoUrl && modelData.photoUrl.length > 0
                                    source: modelData.photoUrl || ""
                                    Layout.preferredWidth: 44
                                    Layout.preferredHeight: 44
                                    fillMode: Image.PreserveAspectCrop
                                    clip: true
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 2
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.name; color: root.textPrimary; font.bold: true; font.pixelSize: 13; Layout.fillWidth: true; elide: Text.ElideRight }
                                        Text { text: modelData.wateringBadge; color: modelData.due ? root.accentAmber : root.accentEmerald; font.pixelSize: 10; font.bold: true }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: modelData.species + " · " + modelData.location; color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                        Text { text: modelData.fertilizeBadge || ""; color: modelData.fertilizeDue ? root.accentAmber : root.textSecondary; font.pixelSize: 10 }
                                    }
                                }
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
                    anchors.margins: 16
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: [{ title: "Bakım & Gelişim", idx: 0 }, { title: "Bitki Tanı & Katalog", idx: 1 }]
                            delegate: Rectangle {
                                required property var modelData
                                readonly property bool sel: root.rightTab === modelData.idx
                                implicitHeight: 32
                                implicitWidth: 160
                                radius: 8
                                color: sel ? root.accent : root.bgCardAlt
                                border.width: 1
                                border.color: sel ? root.accent : root.borderSubtle
                                Text { anchors.centerIn: parent; text: modelData.title; color: sel ? root.accentText : root.textPrimary; font.pixelSize: 12; font.bold: sel }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.rightTab = modelData.idx }
                            }
                        }
                    }

                    // Seasonal Tip Banner
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: seasonTxt.implicitHeight + 12
                        radius: 8
                        color: root.bgCardAlt
                        border.width: 1
                        border.color: root.borderSubtle
                        Text {
                            id: seasonTxt
                            anchors.fill: parent
                            anchors.margins: 6
                            text: Garden.seasonalTip
                            color: root.accent
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }
                    }

                    // Tab 0: Plant Care & Growth Log
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: root.rightTab === 0
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Image {
                                visible: Garden.selectedPlant.photoUrl && Garden.selectedPlant.photoUrl.length > 0
                                source: Garden.selectedPlant.photoUrl || ""
                                Layout.preferredWidth: 58
                                Layout.preferredHeight: 58
                                fillMode: Image.PreserveAspectCrop
                                clip: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 2
                                Text { text: Garden.selectedPlant.name || "Bitki Seçin"; color: root.textPrimary; font.pixelSize: 18; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text {
                                    text: (Garden.selectedPlant.species || "") + " · Işık: " + (Garden.selectedPlant.lightNeed || "-")
                                          + " · Sulama: " + (Garden.selectedPlant.wateringDays || 0) + "g · Gübre: " + (Garden.selectedPlant.fertilizeDays || 30) + "g"
                                    color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true
                                }
                            }

                            Button { text: "Suladım"; onClicked: Garden.waterSelectedPlant() }
                            Button { text: "Gübreledim"; onClicked: Garden.fertilizeSelectedPlant() }
                            Button { text: "Fotoğraf"; onClicked: plantPhotoDialog.open() }
                            Button {
                                text: "Düzenle"
                                onClicked: {
                                    epName.text = Garden.selectedPlant.name || ""
                                    epSpecies.text = Garden.selectedPlant.species || ""
                                    epLocation.text = Garden.selectedPlant.location || "Salon"
                                    var li = epLight.find(Garden.selectedPlant.lightNeed || "Yarı Gölge")
                                    if (li >= 0) epLight.currentIndex = li
                                    epWater.value = Garden.selectedPlant.wateringDays || 7
                                    epFert.value = Garden.selectedPlant.fertilizeDays || 30
                                    epTip.text = Garden.selectedPlant.careTip || ""
                                    editPlantDialog.open()
                                }
                            }
                            Button { text: "Sil"; onClicked: confirmDeletePlantDialog.open() }
                        }

                        Text {
                            text: "Bakım İpucu: " + (Garden.selectedPlant.careTip || "-")
                            color: root.accentEmerald; font.pixelSize: 12; wrapMode: Text.Wrap; Layout.fillWidth: true
                        }

                        // Height Growth Chart (Canvas)
                        Rectangle {
                            id: growthChartCard
                            property var heightPoints: {
                                var logs = Garden.selectedPlant.logs || []
                                var pts = []
                                for (var i = logs.length - 1; i >= 0; i--) {
                                    if (Number(logs[i].heightCm) > 0) pts.push(logs[i])
                                }
                                return pts
                            }
                            visible: heightPoints.length >= 2
                            Layout.fillWidth: true
                            implicitHeight: 120
                            radius: 8
                            color: root.bgCardAlt
                            border.width: 1
                            border.color: root.borderSubtle

                            Canvas {
                                id: growthCanvas
                                anchors.fill: parent
                                anchors.margins: 8
                                antialiasing: true
                                property var pts: growthChartCard.heightPoints
                                onPtsChanged: requestPaint()
                                onWidthChanged: requestPaint()
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    if (!pts || pts.length < 2 || width <= 20 || height <= 20) return
                                    var mn = pts[0].heightCm, mx = pts[0].heightCm
                                    for (var i = 1; i < pts.length; i++) {
                                        if (pts[i].heightCm < mn) mn = pts[i].heightCm
                                        if (pts[i].heightCm > mx) mx = pts[i].heightCm
                                    }
                                    if (mx - mn < 1) { mn -= 1; mx += 1 }
                                    var padL = 24, padR = 12, padT = 14, padB = 18
                                    var gw = width - padL - padR, gh = height - padT - padB

                                    ctx.strokeStyle = root.accentEmerald.toString()
                                    ctx.lineWidth = 2.4
                                    ctx.beginPath()
                                    for (var j = 0; j < pts.length; j++) {
                                        var x = padL + (gw * j / (pts.length - 1))
                                        var y = padT + gh - ((pts[j].heightCm - mn) / (mx - mn)) * gh
                                        if (j === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                                    }
                                    ctx.stroke()

                                    ctx.fillStyle = root.accent.toString()
                                    ctx.font = "10px sans-serif"
                                    for (var k = 0; k < pts.length; k++) {
                                        var px = padL + (gw * k / (pts.length - 1))
                                        var py = padT + gh - ((pts[k].heightCm - mn) / (mx - mn)) * gh
                                        ctx.beginPath(); ctx.arc(px, py, 3.2, 0, Math.PI * 2); ctx.fill()
                                    }
                                    ctx.fillStyle = root.textSecondary.toString()
                                    ctx.fillText("Boy Gelişimi: " + pts[0].heightCm + " cm → " + pts[pts.length - 1].heightCm + " cm", padL, 10)
                                    ctx.fillText(pts[0].date, padL, height - 2)
                                    ctx.fillText(pts[pts.length - 1].date, Math.max(padL, width - padR - 64), height - 2)
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            TextField {
                                id: logNoteField
                                Layout.fillWidth: true
                                placeholderText: "Gelişim notu (örn. 2 yeni yaprak açtı)..."
                            }
                            Text { text: "Boy (cm):"; color: root.textSecondary; font.pixelSize: 11 }
                            SpinBox { id: heightSpin; from: 0; to: 300; value: 0; implicitWidth: 100 }
                            Button {
                                text: "Not Ekle"
                                onClicked: {
                                    Garden.addGrowthLog(logNoteField.text, heightSpin.value)
                                    logNoteField.text = ""
                                }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                            model: Garden.selectedPlant.logs || []
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width; height: 40; radius: 8
                                color: root.bgCardAlt; border.width: 1; border.color: root.borderSubtle
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 10
                                    Text { text: modelData.date; color: root.textSecondary; font.pixelSize: 11 }
                                    Text { text: modelData.note; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                                    Text { visible: modelData.heightCm > 0; text: modelData.heightCm + " cm"; color: root.accentEmerald; font.bold: true; font.pixelSize: 11 }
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
                            Button { text: "Fotoğraftan Analiz Et"; onClicked: photoDialog.open() }
                            Button {
                                text: "Özelliklerden Tür Bul"
                                onClicked: Garden.identifyByTraits(leafBox.currentText, flowerBox.currentText, formBox.currentText, traitBox.currentText)
                            }
                            Item { Layout.fillWidth: true }
                            Button { text: "+ Listede Yoksa Kataloga Ekle"; onClicked: newSpeciesDialog.open() }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Image {
                                visible: Garden.identifyPhotoUrl && Garden.identifyPhotoUrl.length > 0
                                source: Garden.identifyPhotoUrl
                                Layout.preferredWidth: 110
                                Layout.preferredHeight: 110
                                fillMode: Image.PreserveAspectCrop
                                clip: true
                            }

                            GridLayout {
                                Layout.fillWidth: true; columns: 2; columnSpacing: 12; rowSpacing: 8
                                Text { text: "Yaprak Şekli"; color: root.textSecondary; font.pixelSize: 12 }
                                ComboBox { id: leafBox; Layout.fillWidth: true; model: ["Delikli / Parçalı", "İnce Uzun / Kılıç", "Büyük Oval", "Küçük Oval", "Etli / Kalın", "Kalp Şeklinde", "Dikenli / Gövde"] }

                                Text { text: "Çiçek Rengi"; color: root.textSecondary; font.pixelSize: 12 }
                                ComboBox { id: flowerBox; Layout.fillWidth: true; model: ["Çiçeksiz", "Beyaz", "Pembe / Mor", "Sarı / Turuncu", "Kırmızı"] }

                                Text { text: "Bitki Formu"; color: root.textSecondary; font.pixelSize: 12 }
                                ComboBox { id: formBox; Layout.fillWidth: true; model: ["Dik / Gövdeli", "Rozet / Bodur", "Sarmaşık / Sarkıcı"] }

                                Text { text: "Özel İpucu"; color: root.textSecondary; font.pixelSize: 12 }
                                ComboBox { id: traitBox; Layout.fillWidth: true; model: ["Yok", "Kokulu / Aromatik", "Alacalı / Benekli", "Dikenli"] }
                            }
                        }

                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8; clip: true
                            model: Garden.identifyResults
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width; height: 64; radius: 8
                                color: root.bgCardAlt; border.width: 1; border.color: root.accentEmerald
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 10; spacing: 12
                                    ColumnLayout {
                                        Layout.fillWidth: true; spacing: 2
                                        Text { text: modelData.species + " (%" + modelData.matchScore + " eşleşme)"; color: root.textPrimary; font.bold: true; font.pixelSize: 13 }
                                        Text { text: "Işık: " + modelData.lightNeed + " · Sulama: " + modelData.wateringDays + " günde bir · " + modelData.careTip; color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                    }
                                    Button {
                                        text: "Bahçeme Ekle"
                                        onClicked: {
                                            Garden.addPlant(modelData.species, modelData.species, "Salon", modelData.lightNeed, modelData.wateringDays, modelData.careTip)
                                            root.rightTab = 0
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        Text { text: Garden.statusMessage; color: root.accentEmerald; font.pixelSize: 12 }
    }
}

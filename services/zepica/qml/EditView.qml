import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: editView
    objectName: "zepicaEditView"

    readonly property var designer: ZepicaBridge.designer
    property int previewBgMode: 0 // 0: Checkerboard, 1: Dark Navy, 2: Black, 3: White

    FileDialog {
        id: baseFileDialog
        title: "Alt Katman (Base Layer) Görseli Seç"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: designer.loadBaseLayer(selectedFile)
    }

    FileDialog {
        id: overlayFileDialog
        title: "Üst Katman (Overlay Layer) Görseli Seç"
        nameFilters: ["Görseller (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: designer.loadOverlayLayer(selectedFile)
    }

    FileDialog {
        id: exportPngDialog
        title: "PNG Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: ["PNG Görsel (*.png)"]
        onAccepted: designer.exportPng(selectedFile)
    }

    FolderDialog {
        id: iconPackFolderDialog
        title: "512/256/128/64 İkon Paketi Klasörü Seç"
        onAccepted: designer.exportHicolorIconPack(selectedFolder, iconBaseNameField.text)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: ZepicaTheme.spacingSm

        // Top Designer Header
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            radius: ZepicaTheme.radiusLg
            color: ZepicaTheme.bgSurface
            border.width: 1
            border.color: ZepicaTheme.borderSubtle

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: ZepicaTheme.spacingMd
                anchors.rightMargin: ZepicaTheme.spacingMd
                spacing: ZepicaTheme.spacingSm

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "ZEPICA Designer — Katman, Alfa & Seçici Renk Stüdyosu"
                        textFormat: Text.PlainText
                        color: ZepicaTheme.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                    }
                    Text {
                        text: designer.canvasInfo
                        textFormat: Text.PlainText
                        color: ZepicaTheme.accentPrimary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                ZethropolButton {
                    text: "Son Üretileni Yükle"
                    enabled: ZepicaBridge.lastGeneratedImagePath.length > 0
                    onClicked: designer.loadBaseLayer(ZepicaBridge.lastGeneratedImagePath)
                }

                ZethropolButton {
                    text: "Sıfırla"
                    onClicked: designer.resetAdjustments()
                }
            }
        }

        // Main Split: Preview Canvas (Left) + Fireworks-Style Inspector (Right)
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: ZepicaTheme.spacingMd

            // Left: Live Preview Canvas + Export Bar
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: ZepicaTheme.spacingSm

                // Canvas Preview Card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: ZepicaTheme.radiusLg
                    color: editView.previewBgMode === 1 ? "#060B18"
                         : (editView.previewBgMode === 2 ? "#000000"
                         : (editView.previewBgMode === 3 ? "#F8FAFC" : "#1E293B"))
                    border.width: 1
                    border.color: ZepicaTheme.borderStrong
                    clip: true

                    // Checkerboard for Alpha transparency inspection
                    Canvas {
                        anchors.fill: parent
                        visible: editView.previewBgMode === 0
                        onPaint: {
                            var ctx = getContext("2d")
                            var cell = 16
                            for (var y = 0; y < height; y += cell) {
                                for (var x = 0; x < width; x += cell) {
                                    ctx.fillStyle = (((x / cell) + (y / cell)) % 2 === 0) ? "#1A2234" : "#26324A"
                                    ctx.fillRect(x, y, cell, cell)
                                }
                            }
                        }
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                    }

                    Image {
                        anchors.fill: parent
                        anchors.margins: 16
                        source: designer.previewDataUrl
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                        cache: false
                        visible: designer.previewDataUrl.length > 0
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: designer.previewDataUrl.length === 0
                        text: "Başlamak için sağdan bir Alt Katman (Base) görseli seçin\nveya 'Son Üretileni Yükle' butonuna tıklayın."
                        color: ZepicaTheme.textMuted
                        font.pixelSize: 13
                        horizontalAlignment: Text.AlignHCenter
                    }
                }

                // Canvas Backdrop Switcher & Export Bar
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: bottomBarCol.implicitHeight + 20
                    radius: ZepicaTheme.radiusLg
                    color: ZepicaTheme.bgSurface
                    border.width: 1
                    border.color: ZepicaTheme.borderSubtle

                    ColumnLayout {
                        id: bottomBarCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                text: "Tuval:"
                                color: ZepicaTheme.textMuted
                                font.pixelSize: 11
                                Layout.alignment: Qt.AlignVCenter
                            }
                            Repeater {
                                model: ["Dama", "Lacivert", "Siyah", "Beyaz"]
                                delegate: ZethropolButton {
                                    required property int index
                                    required property string modelData
                                    text: modelData
                                    checkable: true
                                    checked: editView.previewBgMode === index
                                    Layout.preferredHeight: 32
                                    Layout.alignment: Qt.AlignVCenter
                                    onClicked: editView.previewBgMode = index
                                }
                            }
                            Item { Layout.fillWidth: true }
                            ZethropolButton {
                                text: "PNG Kaydet"
                                highlighted: true
                                Layout.preferredHeight: 32
                                Layout.alignment: Qt.AlignVCenter
                                enabled: designer.previewDataUrl.length > 0
                                onClicked: exportPngDialog.open()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                text: "İkon Adı:"
                                color: ZepicaTheme.textMuted
                                font.pixelSize: 11
                                Layout.alignment: Qt.AlignVCenter
                            }
                            TextField {
                                id: iconBaseNameField
                                text: "zethropol-icon"
                                placeholderText: "ör. zethropol-my-app"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 32
                                Layout.alignment: Qt.AlignVCenter
                            }
                            ZethropolButton {
                                text: "İkon Paketi (64–512)"
                                Layout.preferredHeight: 32
                                Layout.alignment: Qt.AlignVCenter
                                enabled: designer.previewDataUrl.length > 0
                                onClicked: iconPackFolderDialog.open()
                            }
                        }
                    }
                }
            }

            // Right: Fireworks-Style Layers, Alpha & Color Inspector
            Rectangle {
                Layout.preferredWidth: 380
                Layout.fillHeight: true
                radius: ZepicaTheme.radiusLg
                color: ZepicaTheme.bgSurface
                border.width: 1
                border.color: ZepicaTheme.borderSubtle

                ScrollView {
                    id: inspectorScroll
                    anchors.fill: parent
                    anchors.margins: 10
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                    ColumnLayout {
                        width: Math.max(0, inspectorScroll.availableWidth - 8)
                        spacing: 12

                        // 1) Layers Section
                        Text { text: "1. Katmanlar (Layers)"; color: ZepicaTheme.accentPrimary; font.pixelSize: 13; font.bold: true }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ZethropolButton { text: "Alt Katman (Base) Seç"; Layout.fillWidth: true; onClicked: baseFileDialog.open() }
                            CheckBox {
                                text: "Arka Plan Sil"
                                checked: designer.baseRemoveBg
                                onToggled: designer.baseRemoveBg = checked
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            ZethropolButton { text: "Üst Katman (Overlay) Ekle"; Layout.fillWidth: true; onClicked: overlayFileDialog.open() }
                            ZethropolButton {
                                text: "Kaldır"
                                enabled: designer.hasOverlayLayer
                                onClicked: designer.clearOverlayLayer()
                            }
                        }

                        // Overlay Controls (enabled when overlay loaded)
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            enabled: designer.hasOverlayLayer
                            opacity: enabled ? 1.0 : 0.45

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Karışım:"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 58 }
                                ComboBox {
                                    model: designer.blendModes
                                    currentIndex: Math.max(0, model.indexOf(designer.overlayBlendMode))
                                    Layout.fillWidth: true
                                    onActivated: designer.overlayBlendMode = currentText
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                CheckBox { text: "Üst Katman BG Sil"; checked: designer.overlayRemoveBg; onToggled: designer.overlayRemoveBg = checked }
                                CheckBox { text: "3D Drop Shadow"; checked: designer.overlayDropShadow; onToggled: designer.overlayDropShadow = checked }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Ölçek (" + designer.overlayScalePct + "%)"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                                Slider { from: 10; to: 150; stepSize: 2; value: designer.overlayScalePct; Layout.fillWidth: true; onMoved: designer.overlayScalePct = Math.round(value) }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Opaklık (" + designer.overlayOpacityPct + "%)"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                                Slider { from: 0; to: 100; stepSize: 2; value: designer.overlayOpacityPct; Layout.fillWidth: true; onMoved: designer.overlayOpacityPct = Math.round(value) }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Ofset X (" + designer.overlayOffsetX + ")"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                                Slider { from: -250; to: 250; stepSize: 2; value: designer.overlayOffsetX; Layout.fillWidth: true; onMoved: designer.overlayOffsetX = Math.round(value) }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Ofset Y (" + designer.overlayOffsetY + ")"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                                Slider { from: -250; to: 250; stepSize: 2; value: designer.overlayOffsetY; Layout.fillWidth: true; onMoved: designer.overlayOffsetY = Math.round(value) }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Döndür (" + designer.overlayRotationDeg + "°)"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                                Slider { from: -180; to: 180; stepSize: 5; value: designer.overlayRotationDeg; Layout.fillWidth: true; onMoved: designer.overlayRotationDeg = Math.round(value) }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: ZepicaTheme.borderSubtle }

                        // 2) Fireworks-Style Selective Hue / Saturation / Gamma / Levels
                        Text { text: "2. Seçici Renk & Ton Filtreleri (HSV / Gamma)"; color: ZepicaTheme.accentPrimary; font.pixelSize: 13; font.bold: true }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Hedef:"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 58 }
                            ComboBox {
                                model: designer.filterTargets
                                currentIndex: Math.max(0, model.indexOf(designer.filterTarget))
                                Layout.fillWidth: true
                                onActivated: designer.filterTarget = currentText
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Renk:"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 58 }
                            ComboBox {
                                model: designer.selectiveColorRanges
                                currentIndex: Math.max(0, model.indexOf(designer.selectiveColorRange))
                                Layout.fillWidth: true
                                onActivated: designer.selectiveColorRange = currentText
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Ton (" + designer.hueShiftDeg + "°)"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                            Slider { from: -180; to: 180; stepSize: 2; value: designer.hueShiftDeg; Layout.fillWidth: true; onMoved: designer.hueShiftDeg = Math.round(value) }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Doygun (" + designer.saturationPct + "%)"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                            Slider { from: 0; to: 200; stepSize: 2; value: designer.saturationPct; Layout.fillWidth: true; onMoved: designer.saturationPct = Math.round(value) }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Koyuluk (" + Number(designer.gamma).toFixed(2) + ")"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                            Slider { from: 0.40; to: 2.40; stepSize: 0.05; value: designer.gamma; Layout.fillWidth: true; onMoved: designer.gamma = value }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Parlaklık (" + designer.brightness + ")"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                            Slider { from: -80; to: 80; stepSize: 2; value: designer.brightness; Layout.fillWidth: true; onMoved: designer.brightness = Math.round(value) }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Kontrast (" + designer.contrast + ")"; color: ZepicaTheme.textMuted; font.pixelSize: 11; Layout.preferredWidth: 88 }
                            Slider { from: -80; to: 80; stepSize: 2; value: designer.contrast; Layout.fillWidth: true; onMoved: designer.contrast = Math.round(value) }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: ZepicaTheme.borderSubtle }

                        // 3) Alpha & Trim
                        Text { text: "3. Alfa & Kırpma"; color: ZepicaTheme.accentPrimary; font.pixelSize: 13; font.bold: true }
                        CheckBox {
                            text: "Auto-Trim (Şeffaf boşlukları sıkı kırp)"
                            checked: designer.autoTrimAlpha
                            onToggled: designer.autoTrimAlpha = checked
                        }
                    }
                }
            }
        }

        // Footer Status
        Text {
            text: designer.statusMessage
            color: ZepicaTheme.textSecondary
            font.pixelSize: 11
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
}

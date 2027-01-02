import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    objectName: "windowGlowMainWindow"

    visible: true
    width: 860
    height: 600
    minimumWidth: 540
    minimumHeight: 440
    title: "Zethropol Window Effect v0.2.0"

    // 0 = Neon Navy (default), 1 = Amber Night, 2 = Slate Mist
    property int themeMode: 0
    readonly property bool amberMode: themeMode === 1
    readonly property bool slateMode: themeMode === 2
    Settings {
        category: "Appearance"
        property alias themeMode: root.themeMode
    }

    readonly property color bgBase: slateMode ? "#2C3440" : (amberMode ? "#070606" : "#070C18")
    readonly property color bgGradMid: slateMode ? "#313A47" : (amberMode ? "#120D0B" : "#0B1326")
    readonly property color bgCard: slateMode ? "#36404E" : (amberMode ? "#140F0D" : "#0E172A")
    readonly property color bgInput: slateMode ? "#252C36" : (amberMode ? "#1B1412" : "#101D38")
    readonly property color borderSubtle: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color accentPrimary: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color neonShadow: slateMode ? "#47141A22" : (amberMode ? "#4AD97706" : "#4538BDF8")
    readonly property color textPrimary: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#FFFFFF")
    readonly property color textMuted: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#B8D8FF")

    color: bgBase

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.bgBase }
            GradientStop { position: 0.5; color: root.bgGradMid }
            GradientStop { position: 1.0; color: root.bgBase }
        }
    }

    property real previewPhase: 0.0

    Timer {
        interval: GlowBridge.lowResourceMode ? 48 : 33
        running: GlowBridge.enabled && GlowBridge.mode !== "static"
        repeat: true
        onTriggered: {
            root.previewPhase = (root.previewPhase + 0.08 * GlowBridge.speed) % (Math.PI * 2)
        }
    }

    readonly property real livePreviewOpacity: {
        if (!GlowBridge.enabled) return 0.0
        if (GlowBridge.mode === "breathe") {
            return GlowBridge.intensity * (0.62 + 0.38 * (0.5 + 0.5 * Math.sin(root.previewPhase)))
        }
        return GlowBridge.intensity
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerRow.implicitHeight + 18
            radius: 14
            color: root.bgCard
            border.width: 1
            border.color: root.borderSubtle
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.70
                shadowVerticalOffset: 4
                shadowColor: root.neonShadow
            }

            RowLayout {
                id: headerRow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                Rectangle {
                    width: 40
                    height: 40
                    radius: 10
                    color: root.bgInput
                    border.width: 1
                    border.color: root.accentPrimary
                    clip: true

                    Image {
                        anchors.fill: parent
                        anchors.margins: 3
                        source: "qrc:/icons/zethropol-window-glow-256.png"
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 2

                    Text {
                        text: "Zethropol Window Effect (KWin / Plasma 6)"
                        textFormat: Text.PlainText
                        color: root.textPrimary
                        font.pixelSize: 16
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    Text {
                        objectName: "glowStatusBanner"
                        text: GlowBridge.statusBanner
                        textFormat: Text.PlainText
                        color: root.textMuted
                        font.pixelSize: 12
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                ComboBox {
                    id: themeSelectorCombo
                    Layout.preferredWidth: 126
                    implicitHeight: 32
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: root.themeMode
                    onActivated: root.themeMode = currentIndex
                    contentItem: Text {
                        leftPadding: 10
                        rightPadding: themeSelectorCombo.indicator.width + 6
                        text: themeSelectorCombo.displayText
                        color: root.textPrimary
                        font.pixelSize: 12
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    background: Rectangle {
                        radius: 8
                        color: root.bgInput
                        border.width: 1
                        border.color: themeSelectorCombo.activeFocus || themeSelectorCombo.hovered ? root.accentPrimary : root.borderSubtle
                    }
                }

                ZethropolButton {
                    objectName: "glowToggleButton"
                    text: GlowBridge.enabled ? "Efekt: Açık" : "Efekt: Kapalı"
                    tone: GlowBridge.enabled ? "primary" : ""
                    onClicked: GlowBridge.setEnabled(!GlowBridge.enabled)
                }

                ZethropolButton {
                    objectName: "glowApplyKwinButton"
                    text: "KWin'e Uygula"
                    onClicked: GlowBridge.applyToKWin(false)
                }
            }
        }

        // Scrollable controls + live preview
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: bodyCol.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: bodyCol
                width: parent.width
                spacing: 12

                // Live Preview Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 150
                    radius: 12
                    color: root.bgCard
                    border.width: 1
                    border.color: root.borderSubtle

                    // Outer ambient glow
                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 40, 380)
                        height: 98
                        radius: 14
                        color: "transparent"
                        opacity: root.livePreviewOpacity * 0.45
                        border.width: GlowBridge.thicknessPx + 3
                        border.color: GlowBridge.mode === "flow"
                            ? (Math.sin(root.previewPhase) >= 0 ? GlowBridge.primaryColor : GlowBridge.accentColor)
                            : GlowBridge.secondaryColor
                    }

                        // Simulated active window
                    Rectangle {
                        objectName: "glowPreviewWindow"
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 48, 370)
                        height: 88
                        radius: 11
                        color: root.bgInput
                        border.width: GlowBridge.enabled ? Math.max(2, GlowBridge.thicknessPx) : 1
                        border.color: GlowBridge.enabled
                            ? (GlowBridge.mode === "flow"
                                ? (Math.cos(root.previewPhase) >= 0 ? GlowBridge.primaryColor : GlowBridge.secondaryColor)
                                : GlowBridge.primaryColor)
                            : root.borderSubtle

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 4

                            Text {
                                text: "Aktif Pencere Önizlemesi — " + GlowBridge.primaryColor + " / " + GlowBridge.secondaryColor
                                textFormat: Text.PlainText
                                color: "#FFFFFF"
                                font.pixelSize: 13
                                font.bold: true
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "Mod: " + GlowBridge.mode + "  •  Yoğunluk: " + Math.round(GlowBridge.intensity * 100)
                                      + "%  •  Kalınlık: " + GlowBridge.thicknessPx + "px  •  Hız: " + GlowBridge.speed.toFixed(2) + "x"
                                textFormat: Text.PlainText
                                color: root.textMuted
                                font.pixelSize: 11
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                    }
                }

                // Color Selection Card (Presets + Custom #RRGGBB)
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: colorCol.implicitHeight + 20
                    radius: 12
                    color: root.bgCard
                    border.width: 1
                    border.color: root.borderSubtle

                    ColumnLayout {
                        id: colorCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 8

                        Flow {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "Hazır Renkler:"
                                textFormat: Text.PlainText
                                color: root.textPrimary
                                font.pixelSize: 12
                                font.bold: true
                                height: 32
                                verticalAlignment: Text.AlignVCenter
                            }

                            ZethropolButton {
                                objectName: "presetCyanButton"
                                text: "Camgöbeği"
                                checked: GlowBridge.primaryColor === "#00E5FF"
                                onClicked: GlowBridge.applyColorPreset("cyan")
                            }

                            ZethropolButton {
                                objectName: "presetVioletButton"
                                text: "Mor"
                                checked: GlowBridge.primaryColor === "#7C4DFF"
                                onClicked: GlowBridge.applyColorPreset("violet")
                            }

                            ZethropolButton {
                                objectName: "presetEmeraldButton"
                                text: "Zümrüt"
                                checked: GlowBridge.primaryColor === "#00E676"
                                onClicked: GlowBridge.applyColorPreset("emerald")
                            }

                            ZethropolButton {
                                objectName: "presetCrimsonButton"
                                text: "Kızıl"
                                checked: GlowBridge.primaryColor === "#FF1744"
                                onClicked: GlowBridge.applyColorPreset("crimson")
                            }

                            ZethropolButton {
                                objectName: "presetAmberButton"
                                text: "Kehribar"
                                checked: GlowBridge.primaryColor === "#FFB300"
                                onClicked: GlowBridge.applyColorPreset("amber")
                            }

                            ZethropolButton {
                                objectName: "presetWhiteButton"
                                text: "Buz Beyazı"
                                checked: GlowBridge.primaryColor === "#FFFFFF"
                                onClicked: GlowBridge.applyColorPreset("white")
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "Ana (#RRGGBB):"
                                textFormat: Text.PlainText
                                color: root.textMuted
                                font.pixelSize: 12
                            }

                            TextField {
                                id: primaryColorField
                                objectName: "primaryColorInput"
                                Layout.preferredWidth: 110
                                text: GlowBridge.primaryColor
                                color: "#FFFFFF"
                                background: Rectangle {
                                    radius: 7
                                    color: root.bgInput
                                    border.width: 1
                                    border.color: GlowBridge.primaryColor
                                }
                            }

                            Text {
                                text: "İkincil (#RRGGBB):"
                                textFormat: Text.PlainText
                                color: root.textMuted
                                font.pixelSize: 12
                            }

                            TextField {
                                id: secondaryColorField
                                objectName: "secondaryColorInput"
                                Layout.preferredWidth: 110
                                text: GlowBridge.secondaryColor
                                color: "#FFFFFF"
                                background: Rectangle {
                                    radius: 7
                                    color: root.bgInput
                                    border.width: 1
                                    border.color: GlowBridge.secondaryColor
                                }
                            }

                            ZethropolButton {
                                objectName: "applyCustomColorButton"
                                text: "Renkleri Uygula"
                                tone: "primary"
                                onClicked: {
                                    const p = primaryColorField.text
                                    const s = secondaryColorField.text
                                    GlowBridge.setPrimaryColor(p)
                                    GlowBridge.setSecondaryColor(s)
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                // Mode & Fullscreen Policy Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: modeCol.implicitHeight + 20
                    radius: 12
                    color: root.bgCard
                    border.width: 1
                    border.color: root.borderSubtle

                    ColumnLayout {
                        id: modeCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        Flow {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "Animasyon Modu:"
                                textFormat: Text.PlainText
                                color: root.textPrimary
                                font.pixelSize: 12
                                font.bold: true
                                height: 32
                                verticalAlignment: Text.AlignVCenter
                            }

                            ZethropolButton {
                                objectName: "modeStaticButton"
                                text: "Statik"
                                checked: GlowBridge.mode === "static"
                                onClicked: GlowBridge.setMode("static")
                            }

                            ZethropolButton {
                                objectName: "modeBreatheButton"
                                text: "Nefes"
                                checked: GlowBridge.mode === "breathe"
                                onClicked: GlowBridge.setMode("breathe")
                            }

                            ZethropolButton {
                                objectName: "modeFlowButton"
                                text: "Akış"
                                checked: GlowBridge.mode === "flow"
                                onClicked: GlowBridge.setMode("flow")
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: "Tam Ekran Politikası:"
                                textFormat: Text.PlainText
                                color: root.textPrimary
                                font.pixelSize: 12
                                font.bold: true
                                height: 32
                                verticalAlignment: Text.AlignVCenter
                            }

                            ZethropolButton {
                                objectName: "fsDisableButton"
                                text: "Otomatik Kapat"
                                checked: GlowBridge.fullscreenPolicy === "disable"
                                onClicked: GlowBridge.setFullscreenPolicy("disable")
                            }

                            ZethropolButton {
                                objectName: "fsDimButton"
                                text: "Yoğunluğu Azalt"
                                checked: GlowBridge.fullscreenPolicy === "dim"
                                onClicked: GlowBridge.setFullscreenPolicy("dim")
                            }

                            ZethropolButton {
                                objectName: "fsKeepButton"
                                text: "Koru"
                                checked: GlowBridge.fullscreenPolicy === "keep"
                                onClicked: GlowBridge.setFullscreenPolicy("keep")
                            }

                            ZethropolButton {
                                objectName: "lowResToggleButton"
                                text: GlowBridge.lowResourceMode ? "Düşük Kaynak Modu: Açık" : "Düşük Kaynak Modu: Kapalı"
                                checked: GlowBridge.lowResourceMode
                                onClicked: GlowBridge.setLowResourceMode(!GlowBridge.lowResourceMode)
                            }
                        }
                    }
                }

                // Sliders Card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: sliderCol.implicitHeight + 20
                    radius: 12
                    color: root.bgCard
                    border.width: 1
                    border.color: root.borderSubtle

                    ColumnLayout {
                        id: sliderCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text { text: "Işık yoğunluğu:"; color: root.textPrimary; font.pixelSize: 12; Layout.preferredWidth: 130 }
                            Slider {
                                objectName: "intensitySlider"
                                Layout.fillWidth: true
                                from: 10; to: 100; stepSize: 5
                                value: Math.round(GlowBridge.intensity * 100)
                                onMoved: GlowBridge.setIntensity(value / 100.0)
                            }
                            Text { text: Math.round(GlowBridge.intensity * 100) + "%"; color: root.accentPrimary; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 45 }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text { text: "Kenar kalınlığı:"; color: root.textPrimary; font.pixelSize: 12; Layout.preferredWidth: 130 }
                            Slider {
                                objectName: "thicknessSlider"
                                Layout.fillWidth: true
                                from: 1; to: 12; stepSize: 1
                                value: GlowBridge.thicknessPx
                                onMoved: GlowBridge.setThicknessPx(Math.round(value))
                            }
                            Text { text: GlowBridge.thicknessPx + " px"; color: root.accentPrimary; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 45 }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            Text { text: "Animasyon hızı:"; color: root.textPrimary; font.pixelSize: 12; Layout.preferredWidth: 130 }
                            Slider {
                                objectName: "speedSlider"
                                Layout.fillWidth: true
                                from: 25; to: 300; stepSize: 25
                                value: Math.round(GlowBridge.speed * 100)
                                onMoved: GlowBridge.setSpeed(value / 100.0)
                            }
                            Text { text: GlowBridge.speed.toFixed(2) + "x"; color: root.accentPrimary; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 45 }
                        }
                    }
                }
            }
        }
    }
}

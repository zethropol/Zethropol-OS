import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts
import QtCore

ApplicationWindow {
    id: root
    width: 1020
    height: 700
    minimumWidth: 780
    minimumHeight: 540
    visible: true
    title: "Zethropol NetWatch — Canlı Ağ İzleme & Güvenlik"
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

    property int activeTab: 0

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
        onActivated: NetWatch.refresh()
    }

    FileDialog {
        id: exportCsvDialog
        title: "Bağlantı Raporunu CSV Olarak Kaydet"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CSV (*.csv)"]
        onAccepted: NetWatch.exportConnectionsCsv(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        // Header & Network Profile Bar
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: headerCol.implicitHeight + 22
            radius: 12
            color: root.bgHeader
            border.color: NetWatch.autoStrictRecommended ? root.accentAmber : root.borderSubtle
            border.width: 1
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.72
                shadowVerticalOffset: 4
                shadowColor: root.shadowColor
            }

            ColumnLayout {
                id: headerCol
                anchors.fill: parent
                anchors.margins: 11
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    Image {
                        source: "qrc:/icons/zethropol-netwatch.png"
                        Layout.preferredWidth: 40
                        Layout.preferredHeight: 40
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2

                        RowLayout {
                            spacing: 8
                            Text { text: "Zethropol NetWatch"; color: root.textPrimary; font.pixelSize: 18; font.bold: true }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: root.borderSubtle
                                implicitWidth: nwVerLbl.implicitWidth + 12
                                implicitHeight: 20
                                Text { id: nwVerLbl; anchors.centerIn: parent; text: "v0.2.0"; color: root.accent; font.pixelSize: 10; font.bold: true }
                            }
                            Rectangle {
                                radius: 6
                                color: root.bgCardAlt
                                border.width: 1
                                border.color: NetWatch.serviceAvailable ? root.accentEmerald : root.accentDanger
                                implicitWidth: statusLabel.implicitWidth + 14
                                implicitHeight: 20
                                Text {
                                    id: statusLabel
                                    anchors.centerIn: parent
                                    text: NetWatch.serviceAvailable ? "SERVİS AKTİF" : "ÇEVRİMDIŞI"
                                    color: NetWatch.serviceAvailable ? root.accentEmerald : root.accentDanger
                                    font.pixelSize: 10
                                    font.bold: true
                                }
                            }
                        }

                        Text {
                            text: NetWatch.policySummary
                            color: NetWatch.autoStrictRecommended ? root.accentAmber : root.textSecondary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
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
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: [
                            { id: "standard", label: "Standard" },
                            { id: "strict", label: "Strict" },
                            { id: "offline_ai", label: "Offline-AI" }
                        ]
                        delegate: Rectangle {
                            required property var modelData
                            readonly property bool active: NetWatch.activeProfile === modelData.id
                            implicitWidth: profLbl.implicitWidth + 24
                            implicitHeight: 30
                            radius: 8
                            color: active ? root.accent : root.bgCardAlt
                            border.width: 1
                            border.color: active ? root.accent : root.borderSubtle
                            Text { id: profLbl; anchors.centerIn: parent; text: modelData.label; color: active ? root.accentText : root.textPrimary; font.pixelSize: 11; font.bold: active }
                            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: NetWatch.setNetworkProfile(modelData.id) }
                        }
                    }
                }
            }
        }

        // Summary Metric Cards
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Repeater {
                model: [
                    { title: "Aktif Bağlantı", value: NetWatch.totalConnectionCount.toString(), accent: root.accent },
                    { title: "Bilinmeyen / Uyarı", value: NetWatch.unknownConnectionCount.toString(), accent: NetWatch.unknownConnectionCount > 0 ? root.accentDanger : root.accentEmerald },
                    { title: "Toplam İndirme (RX)", value: NetWatch.totalRxFormatted, accent: root.accent },
                    { title: "Toplam Gönderme (TX)", value: NetWatch.totalTxFormatted, accent: root.accentAmber }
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
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 2
                        Text { text: modelData.title; color: root.textSecondary; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                        Text { text: modelData.value; color: modelData.accent; font.pixelSize: 19; font.bold: true }
                    }
                }
            }
        }

        // Filter & Tab Controls (Flow-safe)
        Flow {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: [
                    { title: "Canlı Bağlantılar", idx: 0 },
                    { title: "Uygulamalar (" + NetWatch.apps.length + ")", idx: 1 }
                ]
                delegate: Rectangle {
                    required property var modelData
                    readonly property bool sel: root.activeTab === modelData.idx
                    implicitWidth: tabLbl.implicitWidth + 24
                    implicitHeight: 32
                    radius: 8
                    color: sel ? root.accent : root.bgCardAlt
                    border.width: 1
                    border.color: sel ? root.accent : root.borderSubtle
                    Text { id: tabLbl; anchors.centerIn: parent; text: modelData.title; color: sel ? root.accentText : root.textPrimary; font.pixelSize: 11; font.bold: sel }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.activeTab = modelData.idx }
                }
            }

            CheckBox {
                id: unkCheck
                text: "Yalnızca Bilinmeyenler"
                checked: NetWatch.onlyUnknown
                onToggled: NetWatch.onlyUnknown = checked
                contentItem: Text {
                    text: unkCheck.text; color: root.textPrimary; font.pixelSize: 11
                    leftPadding: unkCheck.indicator.width + 6; verticalAlignment: Text.AlignVCenter
                }
            }

            TextField {
                width: 210
                placeholderText: "Uygulama veya hedef IP ara..."
                text: NetWatch.searchQuery
                onTextChanged: NetWatch.searchQuery = text
            }

            Button {
                text: NetWatch.autoRefresh ? "Duraklat" : "Devam Et"
                onClicked: NetWatch.autoRefresh = !NetWatch.autoRefresh
            }
            Button { text: "Yenile"; onClicked: NetWatch.refresh() }
            Button { text: "CSV Dışa Aktar"; onClicked: exportCsvDialog.open() }
        }

        // List Area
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

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                clip: true
                visible: root.activeTab === 0
                model: NetWatch.connections

                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: modelData.isUnknown ? 62 : 46
                    radius: 8
                    color: root.bgCardAlt
                    border.width: 1
                    border.color: modelData.isUnknown ? root.accentDanger : root.borderSubtle

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 9
                        spacing: 3

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Text {
                                text: modelData.processName + (modelData.pid > 0 ? " (PID " + modelData.pid + ")" : "")
                                color: root.textPrimary
                                font.bold: true
                                font.pixelSize: 12
                                Layout.preferredWidth: 200
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.protocol + " · " + modelData.state
                                color: root.accent
                                font.pixelSize: 11
                                Layout.preferredWidth: 110
                            }
                            Text {
                                text: modelData.remoteAddr
                                color: root.textSecondary
                                font.pixelSize: 11
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                        }

                        Text {
                            visible: modelData.isUnknown
                            text: "⚠ Bilinmeyen / doğrulanmamış bağlantı"
                            color: root.accentDanger
                            font.pixelSize: 10
                            font.bold: true
                        }
                    }
                }
            }

            ListView {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8
                clip: true
                visible: root.activeTab === 1
                model: NetWatch.apps

                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: 54
                    radius: 8
                    color: root.bgCardAlt
                    border.width: 1
                    border.color: root.borderSubtle

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 10
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 2
                            Text { text: modelData.processName; color: root.textPrimary; font.bold: true; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text {
                                text: "Bağlantı: " + modelData.connectionCount + " · Kural: " + (modelData.rule || "default")
                                color: root.textSecondary
                                font.pixelSize: 11
                            }
                        }
                        Button { text: "İzin Ver"; onClicked: NetWatch.setAppNetworkRule(modelData.processName, "allow", modelData.cgroupPath || "") }
                        Button { text: "Engelle"; onClicked: NetWatch.setAppNetworkRule(modelData.processName, "block", modelData.cgroupPath || "") }
                    }
                }
            }
        }

        Text {
            visible: NetWatch.statusMessage.length > 0
            text: NetWatch.statusMessage
            color: root.accentEmerald
            font.pixelSize: 11
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }
}

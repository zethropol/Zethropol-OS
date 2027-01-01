import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1060
    height: 700
    minimumWidth: 840
    minimumHeight: 560
    visible: true
    title: "Zethropol DeviceDoctor v0.2.0 — Donanım Tanılama & Bakım Merkezi"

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
    readonly property color bgRow: slateMode ? "#252C36" : (amberMode ? "#1B1412" : "#101D38")
    readonly property color borderSubtle: slateMode ? "#485466" : (amberMode ? "#55D97706" : "#4438BDF8")
    readonly property color accentPrimary: slateMode ? "#5BA8B8" : (amberMode ? "#F59E0B" : "#38BDF8")
    readonly property color accentBtn: slateMode ? "#5BA8B8" : (amberMode ? "#D97706" : "#0284C7")
    readonly property color neonShadow: slateMode ? "#47141A22" : (amberMode ? "#4AD97706" : "#4538BDF8")
    readonly property color textPrimary: slateMode ? "#E2E7EE" : (amberMode ? "#E7D5C9" : "#F8FAFC")
    readonly property color textMuted: slateMode ? "#A5B2C4" : (amberMode ? "#9C8577" : "#94A3B8")

    color: bgBase
    property int activeTab: 0
    property string reportFormat: "md"

    Rectangle {
        anchors.fill: parent
        z: -10
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.bgBase }
            GradientStop { position: 0.5; color: root.bgGradMid }
            GradientStop { position: 1.0; color: root.bgBase }
        }
    }

    FileDialog {
        id: saveReportDialog
        fileMode: FileDialog.SaveFile
        title: "Tanılama Raporunu Kaydet"
        nameFilters: root.reportFormat === "json" ? ["JSON (*.json)"] : ["Markdown (*.md)"]
        onAccepted: DeviceDoctor.exportReport(root.reportFormat, selectedFile)
    }

    Dialog {
        id: confirmClearHistoryDialog
        title: "Geçmişi Temizle"
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: DeviceDoctor.clearHistory()
        Label {
            text: "Tüm donanım tarama geçmişini silmek istediğinize emin misiniz?"
            wrapMode: Text.WordWrap
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 74
            radius: 14
            color: root.bgCard
            border.color: root.borderSubtle
            border.width: 1
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowBlur: 0.70
                shadowVerticalOffset: 4
                shadowColor: root.neonShadow
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                Image {
                    source: "qrc:/icons/zethropol-device-doctor.png"
                    Layout.preferredWidth: 46
                    Layout.preferredHeight: 46
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                }

                ColumnLayout {
                    spacing: 2
                    RowLayout {
                        spacing: 10
                        Text {
                            text: "Zethropol DeviceDoctor"
                            color: root.textPrimary
                            font.pixelSize: 20
                            font.bold: true
                        }
                        Rectangle {
                            radius: 6
                            color: DeviceDoctor.overallHealth === "Sağlıklı" ? "#064E3B" : (DeviceDoctor.overallHealth === "Kritik" ? "#7F1D1D" : "#78350F")
                            implicitWidth: healthLbl.implicitWidth + 14
                            implicitHeight: 22
                            Text {
                                id: healthLbl
                                anchors.centerIn: parent
                                text: DeviceDoctor.overallHealth.toUpperCase()
                                color: DeviceDoctor.overallHealth === "Sağlıklı" ? "#6EE7B7" : (DeviceDoctor.overallHealth === "Kritik" ? "#FCA5A5" : "#FCD34D")
                                font.pixelSize: 11
                                font.bold: true
                            }
                        }
                    }
                    Text {
                        text: "Donanım Sağlığı · Sürücü Denetimi · Sıcaklık & Bellek · Arıza Raporlama"
                        color: root.textMuted
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                ComboBox {
                    id: themeSelectorCombo
                    Layout.preferredWidth: 126
                    model: ["Neon Navy", "Amber Night", "Slate Mist"]
                    currentIndex: root.themeMode
                    onActivated: root.themeMode = currentIndex
                }

                Button {
                    text: "MD Rapor"
                    onClicked: { root.reportFormat = "md"; saveReportDialog.open() }
                    background: Rectangle { radius: 8; color: root.bgRow; border.color: root.borderSubtle }
                    contentItem: Text { text: parent.text; color: root.textPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "JSON Rapor"
                    onClicked: { root.reportFormat = "json"; saveReportDialog.open() }
                    background: Rectangle { radius: 8; color: root.bgRow; border.color: root.borderSubtle }
                    contentItem: Text { text: parent.text; color: root.accentPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Yeniden Tara"
                    onClicked: DeviceDoctor.runFullScan()
                    background: Rectangle { radius: 8; color: root.accentBtn; border.color: root.accentPrimary }
                    contentItem: Text { text: parent.text; color: "#FFFFFF"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Metric Cards
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Repeater {
                model: [
                    { title: "Diskler", value: DeviceDoctor.disks.length.toString(), accent: root.accentPrimary },
                    { title: "PCI / Sürücüsüz", value: DeviceDoctor.pciDevices.length + " / " + DeviceDoctor.missingDriverCount, accent: DeviceDoctor.missingDriverCount > 0 ? "#F59E0B" : "#10B981" },
                    { title: "Bellek", value: DeviceDoctor.memorySummary, accent: "#A78BFA" },
                    { title: "Maks. Sıcaklık", value: DeviceDoctor.maxTempC > 0 ? (DeviceDoctor.maxTempC.toFixed(1) + " °C") : "-", accent: DeviceDoctor.maxTempC >= 80 ? "#EF4444" : "#10B981" }
                ]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 68
                    radius: 12
                    color: root.bgCard
                    border.color: root.borderSubtle
                    border.width: 1
                    layer.enabled: true
                    layer.effect: MultiEffect {
                        shadowEnabled: true
                        shadowBlur: 0.65
                        shadowVerticalOffset: 3
                        shadowColor: root.neonShadow
                    }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 2
                        Text { text: modelData.title; color: root.textMuted; font.pixelSize: 11 }
                        Text { text: modelData.value; color: modelData.accent; font.pixelSize: 17; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                }
            }
        }

        // Tabs
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Repeater {
                model: [
                    { idx: 0, label: "Uyarılar (" + DeviceDoctor.alerts.length + ")" },
                    { idx: 1, label: "Diskler (" + DeviceDoctor.disks.length + ")" },
                    { idx: 2, label: "PCI & Sürücüler (" + DeviceDoctor.pciDevices.length + ")" },
                    { idx: 3, label: "USB & Sıcaklık (" + DeviceDoctor.usbDevices.length + ")" },
                    { idx: 4, label: "Geçmiş (" + DeviceDoctor.historyEntries.length + ")" }
                ]
                delegate: Button {
                    text: modelData.label
                    onClicked: root.activeTab = modelData.idx
                    background: Rectangle { radius: 8; color: root.activeTab === modelData.idx ? root.accentBtn : root.bgCard; border.color: root.borderSubtle }
                    contentItem: Text { text: parent.text; color: root.activeTab === modelData.idx ? "#FFFFFF" : root.textPrimary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Content Area
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 14
            color: root.bgCard
            border.color: root.borderSubtle
            border.width: 1
            clip: true

            // Tab 0: Alerts
            ListView {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                visible: root.activeTab === 0
                model: DeviceDoctor.alerts
                delegate: Rectangle {
                    width: ListView.view.width; height: 58; radius: 8
                    color: root.bgRow; border.color: root.borderSubtle
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 2
                        Text { text: "[" + modelData.severity + "] " + modelData.title; color: root.textPrimary; font.bold: true; font.pixelSize: 13 }
                        Text { text: modelData.detail; color: root.textMuted; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                    }
                }
            }

            // Tab 1: Disks
            ListView {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                visible: root.activeTab === 1
                model: DeviceDoctor.disks
                delegate: Rectangle {
                    width: ListView.view.width; height: 50; radius: 8
                    color: root.bgRow; border.color: root.borderSubtle
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 12; spacing: 12
                        Text { text: "/dev/" + modelData.name; color: root.accentPrimary; font.bold: true; Layout.preferredWidth: 110 }
                        Text { text: modelData.model; color: root.textPrimary; Layout.fillWidth: true; elide: Text.ElideRight }
                        Text { text: modelData.transport + " · " + modelData.size; color: root.textMuted }
                        Text { text: modelData.health; color: "#6EE7B7"; font.bold: true }
                    }
                }
            }

            // Tab 2: PCI & Drivers
            ListView {
                anchors.fill: parent; anchors.margins: 10; spacing: 6
                visible: root.activeTab === 2
                model: DeviceDoctor.pciDevices
                delegate: Rectangle {
                    width: ListView.view.width; height: 44; radius: 8
                    color: modelData.driverMissing ? "#2A1520" : root.bgRow
                    border.color: modelData.driverMissing ? "#F59E0B" : root.borderSubtle
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 10
                        Text { text: modelData.slot; color: root.textMuted; Layout.preferredWidth: 70; font.pixelSize: 11 }
                        Text { text: modelData.name; color: root.textPrimary; Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 12 }
                        Text {
                            text: modelData.driverMissing ? "SÜRÜCÜ YOK" : modelData.driver
                            color: modelData.driverMissing ? "#FCD34D" : "#6EE7B7"
                            font.pixelSize: 11; font.bold: true
                        }
                    }
                }
            }

            // Tab 3: USB & Thermals
            ListView {
                anchors.fill: parent; anchors.margins: 10; spacing: 6
                visible: root.activeTab === 3
                model: DeviceDoctor.usbDevices
                delegate: Rectangle {
                    width: ListView.view.width; height: 42; radius: 8
                    color: root.bgRow; border.color: root.borderSubtle
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 10
                        Text { text: modelData.bus; color: root.accentPrimary; font.pixelSize: 11; Layout.preferredWidth: 120 }
                        Text { text: modelData.description; color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                }
            }

            // Tab 4: Hardware History
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                visible: root.activeTab === 4

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: DeviceDoctor.diffSummary
                        color: root.accentPrimary
                        font.pixelSize: 12
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    Button {
                        text: "Geçmişi Temizle"
                        onClicked: confirmClearHistoryDialog.open()
                        background: Rectangle { radius: 6; color: root.bgRow; border.color: root.borderSubtle }
                        contentItem: Text { text: parent.text; color: "#FCA5A5"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }

                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                    model: DeviceDoctor.historyEntries
                    delegate: Rectangle {
                        width: ListView.view.width; height: 44; radius: 8
                        color: root.bgRow; border.color: root.borderSubtle
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 10; spacing: 12
                            Text { text: modelData.timestamp; color: root.textMuted; font.pixelSize: 11; Layout.preferredWidth: 145 }
                            Text { text: modelData.health; color: modelData.health === "Sağlıklı" ? "#6EE7B7" : "#FCD34D"; font.bold: true; font.pixelSize: 12; Layout.preferredWidth: 80 }
                            Text {
                                text: "Disk: " + modelData.diskCount + " · PCI: " + modelData.pciCount + " · USB: " + modelData.usbCount + " · RAM: %" + modelData.memoryPercent
                                color: root.textPrimary; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        // Footer
        Text {
            text: DeviceDoctor.statusMessage
            color: root.accentPrimary
            font.pixelSize: 12
        }
    }
}

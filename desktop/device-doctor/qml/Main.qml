import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1020
    height: 680
    minimumWidth: 800
    minimumHeight: 540
    visible: true
    title: "Zethropol DeviceDoctor — Donanım Tanılama & Bakım Merkezi"
    color: "#0B1020"

    property int activeTab: 0
    property string reportFormat: "md"

    FileDialog {
        id: saveReportDialog
        fileMode: FileDialog.SaveFile
        title: "Tanılama Raporunu Kaydet"
        onAccepted: DeviceDoctor.exportReport(root.reportFormat, selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        // Header
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 74
            radius: 12
            color: "#131B2E"
            border.color: "#1E293B"

            RowLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 12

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
                            color: "#F8FAFC"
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
                        color: "#94A3B8"
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: "MD Rapor"
                    onClicked: { root.reportFormat = "md"; saveReportDialog.open() }
                    background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                    contentItem: Text { text: parent.text; color: "#E2E8F0"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "JSON Rapor"
                    onClicked: { root.reportFormat = "json"; saveReportDialog.open() }
                    background: Rectangle { radius: 8; color: "#1E293B"; border.color: "#334155" }
                    contentItem: Text { text: parent.text; color: "#A78BFA"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "Yeniden Tara"
                    onClicked: DeviceDoctor.runFullScan()
                    background: Rectangle { radius: 8; color: "#0284C7"; border.color: "#38BDF8" }
                    contentItem: Text { text: parent.text; color: "#F8FAFC"; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Metric Cards
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Repeater {
                model: [
                    { title: "Diskler", value: DeviceDoctor.disks.length.toString(), accent: "#38BDF8" },
                    { title: "PCI / Sürücüsüz", value: DeviceDoctor.pciDevices.length + " / " + DeviceDoctor.missingDriverCount, accent: DeviceDoctor.missingDriverCount > 0 ? "#F59E0B" : "#10B981" },
                    { title: "Bellek", value: DeviceDoctor.memorySummary, accent: "#A78BFA" },
                    { title: "Maks. Sıcaklık", value: DeviceDoctor.maxTempC > 0 ? (DeviceDoctor.maxTempC.toFixed(1) + " °C") : "-", accent: DeviceDoctor.maxTempC >= 80 ? "#EF4444" : "#10B981" }
                ]
                delegate: Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 68
                    radius: 10
                    color: "#131B2E"
                    border.color: "#1E293B"
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 2
                        Text { text: modelData.title; color: "#94A3B8"; font.pixelSize: 11 }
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
                    background: Rectangle { radius: 8; color: root.activeTab === modelData.idx ? "#1D4ED8" : "#131B2E"; border.color: "#334155" }
                    contentItem: Text { text: parent.text; color: "#F8FAFC"; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }
            }
        }

        // Content Area
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 12
            color: "#131B2E"
            border.color: "#1E293B"
            clip: true

            // Tab 0: Alerts
            ListView {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                visible: root.activeTab === 0
                model: DeviceDoctor.alerts
                delegate: Rectangle {
                    width: ListView.view.width; height: 58; radius: 8
                    color: "#0F172A"; border.color: "#1E293B"
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 2
                        Text { text: "[" + modelData.severity + "] " + modelData.title; color: "#F8FAFC"; font.bold: true; font.pixelSize: 13 }
                        Text { text: modelData.detail; color: "#94A3B8"; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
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
                    color: "#0F172A"; border.color: "#1E293B"
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 12; spacing: 12
                        Text { text: "/dev/" + modelData.name; color: "#38BDF8"; font.bold: true; Layout.preferredWidth: 110 }
                        Text { text: modelData.model; color: "#F8FAFC"; Layout.fillWidth: true; elide: Text.ElideRight }
                        Text { text: modelData.transport + " · " + modelData.size; color: "#CBD5E1" }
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
                    color: modelData.driverMissing ? "#2A1520" : "#0F172A"
                    border.color: modelData.driverMissing ? "#F59E0B" : "#1E293B"
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 10
                        Text { text: modelData.slot; color: "#64748B"; Layout.preferredWidth: 70; font.pixelSize: 11 }
                        Text { text: modelData.name; color: "#F8FAFC"; Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 12 }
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
                    color: "#0F172A"; border.color: "#1E293B"
                    RowLayout {
                        anchors.fill: parent; anchors.margins: 10; spacing: 10
                        Text { text: modelData.bus; color: "#38BDF8"; font.pixelSize: 11; Layout.preferredWidth: 120 }
                        Text { text: modelData.description; color: "#E2E8F0"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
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
                        color: "#38BDF8"
                        font.pixelSize: 12
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    Button {
                        text: "Geçmişi Temizle"
                        onClicked: DeviceDoctor.clearHistory()
                        background: Rectangle { radius: 6; color: "#1E293B"; border.color: "#334155" }
                        contentItem: Text { text: parent.text; color: "#FCA5A5"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    }
                }

                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6; clip: true
                    model: DeviceDoctor.historyEntries
                    delegate: Rectangle {
                        width: ListView.view.width; height: 44; radius: 8
                        color: "#0F172A"; border.color: "#1E293B"
                        RowLayout {
                            anchors.fill: parent; anchors.margins: 10; spacing: 12
                            Text { text: modelData.timestamp; color: "#94A3B8"; font.pixelSize: 11; Layout.preferredWidth: 145 }
                            Text { text: modelData.health; color: modelData.health === "Sağlıklı" ? "#6EE7B7" : "#FCD34D"; font.bold: true; font.pixelSize: 12; Layout.preferredWidth: 80 }
                            Text {
                                text: "Disk: " + modelData.diskCount + " · PCI: " + modelData.pciCount + " · USB: " + modelData.usbCount + " · RAM: %" + modelData.memoryPercent
                                color: "#CBD5E1"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        // Footer
        Text {
            text: DeviceDoctor.statusMessage
            color: "#38BDF8"
            font.pixelSize: 12
        }
    }
}

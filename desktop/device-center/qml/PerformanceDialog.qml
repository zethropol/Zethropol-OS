import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: perfDialog
    objectName: "performanceDialog"
    title: "Performans ve Optimizasyon"
    modal: true
    width: Math.min(720, parent ? parent.width - 40 : 720)
    height: Math.min(540, parent ? parent.height - 40 : 540)
    anchors.centerIn: Overlay.overlay
    padding: 16

    required property var controller
    property string targetDeviceId: ""
    property string activeTab: "live" // "live" | "analysis" | "optimization"
    property int refreshIntervalSec: 5
    property var snap: ({})
    property var alerts: []
    property var recommendations: []

    function reloadPerf() {
        if (controller && targetDeviceId.length > 0) {
            snap = controller.devicePerformanceSnapshot(targetDeviceId)
            alerts = controller.devicePerformanceAlerts(targetDeviceId)
            recommendations = controller.deviceOptimizationRecommendations(targetDeviceId)
        }
    }

    onOpened: {
        reloadPerf()
        if (controller && targetDeviceId.length > 0) {
            controller.startPerformanceMonitoring(targetDeviceId, refreshIntervalSec)
        }
    }
    onClosed: {
        if (controller) {
            controller.stopPerformanceMonitoring()
        }
    }

    Connections {
        target: perfDialog.controller
        function onPerformanceChanged(devId) {
            if (devId === perfDialog.targetDeviceId) {
                perfDialog.reloadPerf()
            }
        }
    }

    background: Rectangle {
        radius: 14
        color: "#080E29"
        border.width: 1
        border.color: "#2A448A"
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // 3-section selector
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ZethropolButton {
                text: "1. Canlı İzleme"
                tone: perfDialog.activeTab === "live" ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: perfDialog.activeTab = "live"
            }
            ZethropolButton {
                text: "2. Analiz Merkezi (" + perfDialog.alerts.length + ")"
                tone: perfDialog.activeTab === "analysis" ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: perfDialog.activeTab = "analysis"
            }
            ZethropolButton {
                text: "3. Optimizasyon (" + perfDialog.recommendations.length + ")"
                tone: perfDialog.activeTab === "optimization" ? "primary" : "secondary"
                Layout.fillWidth: true
                onClicked: perfDialog.activeTab = "optimization"
            }
        }

        // Content area
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: 10
            color: "#050818"
            border.width: 1
            border.color: "#2A448A"
            clip: true

            // A. Live Monitoring
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                visible: perfDialog.activeTab === "live"
                spacing: 8

                Text {
                    text: "Platform: " + (perfDialog.snap.platformName || "Bilinmiyor")
                          + (perfDialog.snap.isStale ? " [Çevrimdışı / Eski Veri]" : "")
                    textFormat: Text.PlainText
                    color: "#00E5FF"; font.pixelSize: 13; font.bold: true
                }
                Text {
                    text: "CPU: " + (perfDialog.snap.cpuPercent >= 0 ? ("%" + perfDialog.snap.cpuPercent.toFixed(1)) : "Desteklenmiyor / Bilinmiyor")
                    textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 12
                }
                Text {
                    text: "RAM: " + (perfDialog.snap.ramTotalMb > 0 ? (perfDialog.snap.ramUsedMb + " / " + perfDialog.snap.ramTotalMb + " MB") : "Desteklenmiyor / Bilinmiyor")
                    textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 12
                }
                Text {
                    text: "Pil: " + (perfDialog.snap.batteryPercent >= 0
                          ? ("%" + perfDialog.snap.batteryPercent + (perfDialog.snap.batteryChargingKnown ? (perfDialog.snap.batteryCharging ? " (Şarj oluyor)" : " (Pilde)") : ""))
                          : "Bilinmiyor")
                    textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 12
                }
                Text {
                    text: "Pil Sıcaklığı: " + (perfDialog.snap.batteryTempC >= 0 ? (perfDialog.snap.batteryTempC.toFixed(1) + " °C") : "Desteklenmiyor / Bilinmiyor")
                    textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 12
                }
                Text {
                    text: "Çalışma Süresi: " + (perfDialog.snap.uptimeSeconds >= 0 ? (Math.floor(perfDialog.snap.uptimeSeconds / 60) + " dk") : "Desteklenmiyor / Bilinmiyor")
                    textFormat: Text.PlainText; color: "#C6D8F0"; font.pixelSize: 12
                }
                Item { Layout.fillHeight: true }
            }

            // B. Analysis Center
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                visible: perfDialog.activeTab === "analysis"
                spacing: 8

                Text {
                    visible: perfDialog.alerts.length === 0
                    text: "Doğrulanmış kalıcı performans uyarısı yok."
                    textFormat: Text.PlainText; color: "#9BB8DE"; font.pixelSize: 12
                }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    spacing: 6; model: perfDialog.alerts
                    delegate: Rectangle {
                        width: ListView.view.width; height: 52; radius: 8
                        color: "#0E173D"; border.width: 1
                        border.color: modelData.severity === "critical" ? "#EF4444" : "#FFB74D"
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 8; spacing: 2
                            Text { text: modelData.title; textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 12; font.bold: true }
                            Text { text: modelData.description; textFormat: Text.PlainText; color: "#C6D8F0"; font.pixelSize: 11 }
                        }
                    }
                }
            }

            // C. Optimization Center (informational only; no automatic system modification)
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                visible: perfDialog.activeTab === "optimization"
                spacing: 8

                Text {
                    visible: perfDialog.recommendations.length === 0
                    text: "Şu anda önerilen optimizasyon bulunmuyor."
                    textFormat: Text.PlainText; color: "#9BB8DE"; font.pixelSize: 12
                }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    spacing: 6; model: perfDialog.recommendations
                    delegate: Rectangle {
                        width: ListView.view.width; height: 92; radius: 8
                        color: "#0E173D"; border.width: 1; border.color: "#2A448A"
                        ColumnLayout {
                            anchors.fill: parent; anchors.margins: 8; spacing: 2
                            Text { text: modelData.title; textFormat: Text.PlainText; color: "#00E5FF"; font.pixelSize: 12; font.bold: true }
                            Text { text: modelData.proposedAction; textFormat: Text.PlainText; color: "#EAF2FF"; font.pixelSize: 11; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            Text { text: "Fayda: " + modelData.expectedBenefit + " • Risk: " + modelData.riskNote; textFormat: Text.PlainText; color: "#9BB8DE"; font.pixelSize: 10; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            ZethropolButton {
                text: "Şimdi Ölç"
                tone: "primary"
                onClicked: if (perfDialog.controller && perfDialog.targetDeviceId.length > 0) perfDialog.controller.refreshDevicePerformance(perfDialog.targetDeviceId)
            }
            Item { Layout.fillWidth: true }
            ZethropolButton {
                text: "Kapat"
                onClicked: perfDialog.close()
            }
        }
    }
}

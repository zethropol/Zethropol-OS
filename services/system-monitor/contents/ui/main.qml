import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.zethropol.monitoring 1.0

PlasmoidItem {
    id: root
    objectName: "zethropolSystemMonitorRoot"
    Plasmoid.title: "Zethropol System Monitor"
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    readonly property real refWidth: 948
    readonly property real refTopologyHeight: 96
    readonly property real refHeight: 288
    readonly property real refCardSize: 180
    readonly property real refCardRadius: 24
    readonly property real refCardSpacing: 12
    readonly property real minReadableScale: 0.55

    implicitWidth: 948
    implicitHeight: 288
    Layout.preferredWidth: 948
    Layout.preferredHeight: 288
    Layout.minimumWidth: 522
    Layout.minimumHeight: 159
    clip: true

    readonly property real fitScale: Math.min(
        (root.width > 0 ? root.width : root.refWidth) / root.refWidth,
        (root.height > 0 ? root.height : root.refHeight) / root.refHeight)
    readonly property bool belowMinimumReadableSize: root.fitScale < root.minReadableScale
    readonly property real uiScale: Math.max(root.minReadableScale, root.fitScale)

    readonly property real cardSize: root.refCardSize * root.uiScale
    readonly property real cardRadius: root.refCardRadius * root.uiScale
    readonly property real cardSpacing: root.refCardSpacing * root.uiScale
    readonly property real gaugeMargin: 14 * root.uiScale
    readonly property real titleTopMargin: 38 * root.uiScale
    readonly property real accentWidth: root.cardSize * 0.42
    readonly property real accentHeight: Math.max(1, 2 * root.uiScale)
    readonly property real accentRadius: root.accentHeight / 2
    readonly property real accentBottomMargin: 14 * root.uiScale
    readonly property real cardBorderWidth: Math.max(1, Math.round(root.uiScale))

    readonly property int configuredBackgroundOpacity: {
        if (!Plasmoid.configuration)
            return 60
        var raw = Plasmoid.configuration.backgroundOpacity
        if (raw === undefined || raw === null || raw === "" || typeof raw === "boolean")
            return 60
        var num = Number(raw)
        return Number.isFinite(num) ? Math.round(Math.max(0, Math.min(100, num))) : 60
    }
    readonly property real cardOpacity: root.configuredBackgroundOpacity / 100
    readonly property color themeBg: Kirigami.Theme.backgroundColor
    readonly property color themeAltBg: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeText: Kirigami.Theme.textColor
    readonly property color themeSubtext: Kirigami.Theme.disabledTextColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeAccentSoft: Qt.darker(Kirigami.Theme.highlightColor, 1.25)
    readonly property color cardBackgroundColor: Qt.rgba(root.themeBg.r, root.themeBg.g, root.themeBg.b, root.cardOpacity)
    readonly property color cardShadowColor: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.28)

    MonitoringBridge {
        id: monitoringBridge
        objectName: "systemMonitorBridge"
    }

    readonly property bool telemetryConnected: monitoringBridge.connected
    readonly property bool telemetryAvailable: monitoringBridge.connected && monitoringBridge.stateAvailable
    readonly property string telemetryReadiness: monitoringBridge.readiness
    readonly property string telemetryErrorCode: monitoringBridge.errorCode
    readonly property var activeMetrics: (root.telemetryAvailable && monitoringBridge.metrics)
        ? monitoringBridge.metrics
        : ({})

    function validNumber(metricsMap, key) {
        if (!metricsMap || metricsMap[key] === undefined || metricsMap[key] === null)
            return null
        var raw = metricsMap[key]
        if (typeof raw !== "number" || !Number.isFinite(raw))
            return null
        return raw === 0 ? 0 : raw
    }

    function validPercent(metricsMap, key) {
        var value = root.validNumber(metricsMap, key)
        if (value === null || value < 0 || value > 100)
            return null
        return value
    }

    function validNonNegative(metricsMap, key) {
        var value = root.validNumber(metricsMap, key)
        if (value === null || value < 0)
            return null
        return value
    }

    function validTemperature(metricsMap, key) {
        var value = root.validNumber(metricsMap, key)
        if (value === null || value < -100 || value > 250)
            return null
        return value
    }

    function scaledPx(basePx, minPx) {
        return Math.max(minPx, Math.round(basePx * root.uiScale))
    }

    function blendRgbHex(r1, g1, b1, r2, g2, b2, t) {
        var k = Math.max(0, Math.min(1, t))
        var r = Math.round(r1 + (r2 - r1) * k)
        var g = Math.round(g1 + (g2 - g1) * k)
        var b = Math.round(b1 + (b2 - b1) * k)
        var hr = (r < 16 ? "0" : "") + r.toString(16)
        var hg = (g < 16 ? "0" : "") + g.toString(16)
        var hb = (b < 16 ? "0" : "") + b.toString(16)
        return "#" + hr + hg + hb
    }

    // Dynamic load color ramp:
    // Active Theme Accent -> Semantic Amber (#FFB300) -> Semantic Crimson (#FF1744)
    function loadColorHex(percent) {
        var p = Math.max(0, Math.min(100, Number(percent))) / 100
        var ar = Math.round(root.themeAccent.r * 255)
        var ag = Math.round(root.themeAccent.g * 255)
        var ab = Math.round(root.themeAccent.b * 255)
        var sr = Math.round(root.themeAccentSoft.r * 255)
        var sg = Math.round(root.themeAccentSoft.g * 255)
        var sb = Math.round(root.themeAccentSoft.b * 255)
        if (p < 0.35)
            return root.blendRgbHex(ar, ag, ab, sr, sg, sb, (p / 0.35) * 0.45)
        if (p < 0.62)
            return root.blendRgbHex(sr, sg, sb, ar, ag, ab, (p - 0.35) / 0.27)
        if (p < 0.82)
            return root.blendRgbHex(ar, ag, ab, 255, 179, 0, (p - 0.62) / 0.20)
        return root.blendRgbHex(255, 179, 0, 255, 23, 68, (p - 0.82) / 0.18)
    }

    function podBorderColor(hasValue, percent) {
        if (!root.telemetryAvailable || !hasValue || percent === null || percent === undefined)
            return root.themeAccentSoft
        return root.loadColorHex(percent)
    }

    function drawGaugeArc(ctx, canvasWidth, canvasHeight, scaleFactor, hasValue, valuePercent) {
        if (!ctx || canvasWidth <= 0 || canvasHeight <= 0)
            return
        ctx.reset()

        var s = Math.max(0.5, scaleFactor)
        var cx = canvasWidth / 2
        var cy = canvasHeight / 2
        var radius = Math.max(4, Math.min(canvasWidth, canvasHeight) / 2 - 10 * s)
        var start = Math.PI * 0.75
        var sweep = Math.PI * 1.5

        ctx.lineWidth = Math.max(1, 7 * s)
        ctx.lineCap = "round"
        ctx.strokeStyle = root.themeAltBg.toString()
        ctx.beginPath()
        ctx.arc(cx, cy, radius, start, start + sweep)
        ctx.stroke()

        ctx.lineWidth = Math.max(1, 2 * s)
        ctx.strokeStyle = root.themeAccentSoft.toString()
        for (var i = 0; i <= 20; i++) {
            var a = start + sweep * (i / 20)
            var r1 = radius - 6 * s
            var r2 = radius - 2 * s
            ctx.beginPath()
            ctx.moveTo(cx + Math.cos(a) * r1, cy + Math.sin(a) * r1)
            ctx.lineTo(cx + Math.cos(a) * r2, cy + Math.sin(a) * r2)
            ctx.stroke()
        }

        if (hasValue && typeof valuePercent === "number" && Number.isFinite(valuePercent)) {
            var clamped = Math.max(0, Math.min(100, valuePercent))
            var dynamicColor = root.loadColorHex(clamped)
            ctx.lineWidth = Math.max(1, 7 * s)
            ctx.strokeStyle = dynamicColor
            ctx.beginPath()
            ctx.arc(cx, cy, radius, start, start + sweep * (clamped / 100))
            ctx.stroke()

            ctx.lineWidth = Math.max(1, 2 * s)
            ctx.strokeStyle = clamped >= 62 ? dynamicColor : root.themeAccent.toString()
            ctx.beginPath()
            ctx.arc(cx, cy, radius + 6 * s, start, start + sweep * (clamped / 100))
            ctx.stroke()
        }
    }

    // Pod 1 — CPU LOAD
    readonly property var cpuUsage: root.validPercent(root.activeMetrics, "cpu_usage_percent")
    readonly property bool hasCpuUsage: root.cpuUsage !== null
    readonly property var cpuTemperature: root.validTemperature(root.activeMetrics, "cpu_temperature_c")
    readonly property var cpuFrequencyGHz: root.validNonNegative(root.activeMetrics, "cpu_frequency_ghz")
    readonly property var cpuFrequencyMHz: root.cpuFrequencyGHz !== null ? Number(root.cpuFrequencyGHz) * 1000 : null

    // Pod 2 — RAM USAGE (values in GiB under legacy `_gb` keys)
    readonly property var ramUsedGiB: root.validNonNegative(root.activeMetrics, "memory_used_gb")
    readonly property var ramTotalGiB: root.validNonNegative(root.activeMetrics, "memory_total_gb")
    readonly property bool ramCapacityValid: root.ramTotalGiB !== null
        && Number(root.ramTotalGiB) > 0
        && (root.ramUsedGiB === null || Number(root.ramUsedGiB) <= Number(root.ramTotalGiB))
    readonly property bool ramPairValid: root.ramUsedGiB !== null
        && root.ramTotalGiB !== null
        && Number(root.ramTotalGiB) > 0
        && Number(root.ramUsedGiB) <= Number(root.ramTotalGiB)
    readonly property var ramUsage: root.ramPairValid
        ? Math.max(0, Math.min(100, (Number(root.ramUsedGiB) / Number(root.ramTotalGiB)) * 100))
        : null
    readonly property bool hasRamUsage: root.ramUsage !== null

    // Pod 3 — GPU LOAD (VRAM in GiB)
    readonly property var gpuUsage: root.validPercent(root.activeMetrics, "gpu_usage_percent")
    readonly property bool hasGpuUsage: root.gpuUsage !== null
    readonly property var gpuTemperature: root.validTemperature(root.activeMetrics, "gpu_temperature_c")
    readonly property var gpuCoreClockMHz: root.validNonNegative(root.activeMetrics, "gpu_core_clock_mhz")
    readonly property var gpuVramUsedGiB: root.validNonNegative(root.activeMetrics, "gpu_vram_used_gb")
    readonly property var gpuVramTotalGiB: root.validNonNegative(root.activeMetrics, "gpu_vram_total_gb")
    readonly property bool gpuVramValid: root.gpuVramUsedGiB !== null
        && root.gpuVramTotalGiB !== null
        && Number(root.gpuVramTotalGiB) > 0
        && Number(root.gpuVramUsedGiB) <= Number(root.gpuVramTotalGiB)

    // Pod 4 — NETWORK (decimal Mbps, optional ping ms)
    readonly property var networkDownloadMbps: root.validNonNegative(root.activeMetrics, "network_download_mbps")
    readonly property var networkUploadMbps: root.validNonNegative(root.activeMetrics, "network_upload_mbps")
    readonly property var networkPingMs: root.validNonNegative(root.activeMetrics, "network_ping_ms")
    readonly property real networkActivityPercent: Math.min(
        100,
        ((root.networkDownloadMbps !== null ? Number(root.networkDownloadMbps) : 0)
            + (root.networkUploadMbps !== null ? Number(root.networkUploadMbps) : 0))
    )

    // Pod 5 — STORAGE (direct filesystem usage % and decimal GB; never falls back to physical capacity)
    readonly property var storageUsage: root.validPercent(root.activeMetrics, "storage_filesystem_usage_percent")
    readonly property bool hasStorageUsage: root.storageUsage !== null
    readonly property var storageFilesystemUsedGB: root.validNonNegative(root.activeMetrics, "storage_filesystem_used_gb")
    readonly property var storageFilesystemTotalGB: root.validNonNegative(root.activeMetrics, "storage_filesystem_total_gb")
    readonly property bool storageFilesystemCapacityValid: root.storageFilesystemUsedGB !== null
        && root.storageFilesystemTotalGB !== null
        && Number(root.storageFilesystemTotalGB) > 0
        && Number(root.storageFilesystemUsedGB) <= Number(root.storageFilesystemTotalGB)
    readonly property var storageTemperature: root.validTemperature(root.activeMetrics, "storage_temperature_c")
    readonly property var storageReadMbps: root.validNonNegative(root.activeMetrics, "storage_read_mbps")
    readonly property var storageWriteMbps: root.validNonNegative(root.activeMetrics, "storage_write_mbps")

    // ResourcePulse — unified bottleneck diagnosis across CPU, RAM, GPU, Storage, Network, and Thermals
    readonly property var resourcePulseDiagnosis: {
        if (!root.telemetryAvailable) {
            return {
                source: "none",
                badge: "BEKLENİYOR",
                summary: "ResourcePulse: Canlı telemetri verisi bekleniyor...",
                accentColor: root.themeSubtext
            }
        }
        const cpu = root.hasCpuUsage ? Number(root.cpuUsage) : 0
        const ram = root.ramUsage !== null ? Number(root.ramUsage) : 0
        const gpu = root.hasGpuUsage ? Number(root.gpuUsage) : 0
        const cpuTemp = root.cpuTemperature !== null ? Number(root.cpuTemperature) : 0
        const gpuTemp = root.gpuTemperature !== null ? Number(root.gpuTemperature) : 0
        const diskIo = (root.storageReadMbps !== null ? Number(root.storageReadMbps) : 0)
            + (root.storageWriteMbps !== null ? Number(root.storageWriteMbps) : 0)
        const diskFull = root.hasStorageUsage ? Number(root.storageUsage) : 0
        const netPct = Number(root.networkActivityPercent)

        if (cpuTemp >= 88 || gpuTemp >= 88) {
            const maxT = Math.max(cpuTemp, gpuTemp).toFixed(0)
            return {
                source: "thermal",
                badge: "ISIL DARBOĞAZ",
                summary: "Yavaşlama nedeni: Yüksek sıcaklık (" + maxT + "°C) — ısıl kısma riski.",
                accentColor: "#EF4444"
            }
        }
        if (ram >= 85) {
            return {
                source: "ram",
                badge: "RAM BASKISI",
                summary: "Yavaşlama nedeni: RAM kullanımı %" + ram.toFixed(0) + " — bellek darboğazı.",
                accentColor: ram >= 92 ? "#EF4444" : "#F59E0B"
            }
        }
        if (cpu >= 85) {
            return {
                source: "cpu",
                badge: "CPU DARBOĞAZI",
                summary: "Yavaşlama nedeni: İşlemci yükü %" + cpu.toFixed(0) + " — CPU kuyruğu yoğun.",
                accentColor: cpu >= 92 ? "#EF4444" : "#F59E0B"
            }
        }
        if (diskIo >= 150 || diskFull >= 92) {
            return {
                source: "disk",
                badge: "DİSK DARBOĞAZI",
                summary: diskIo >= 150
                    ? ("Yavaşlama nedeni: Yoğun disk I/O (" + diskIo.toFixed(0) + " MB/s).")
                    : ("Dikkat: Disk doluluğu %" + diskFull.toFixed(0) + " seviyesinde."),
                accentColor: "#F59E0B"
            }
        }
        if (gpu >= 88) {
            return {
                source: "gpu",
                badge: "GPU YÜKÜ",
                summary: "Yavaşlama nedeni: GPU kullanımı %" + gpu.toFixed(0) + " — grafik işleme yoğun.",
                accentColor: "#F59E0B"
            }
        }
        if (netPct >= 85) {
            return {
                source: "network",
                badge: "AĞ YOĞUNLUĞU",
                summary: "Ağ trafiği yüksek — bant genişliği yoğun kullanılıyor.",
                accentColor: root.themeAccent
            }
        }
        return {
            source: "balanced",
            badge: "DENGELİ",
            summary: "ResourcePulse: Sistem dengeli — aktif kaynak darboğazı yok.",
            accentColor: "#10B981"
        }
    }

    Column {
        objectName: "monitorMainColumn"
        anchors.centerIn: parent
        spacing: root.cardSpacing

        HardwareTopologyPanel {
            id: topologyPanel
            uiScale: root.uiScale
            cardSize: root.cardSize
            cardSpacing: root.cardSpacing
            cardRadius: root.cardRadius
            cardBorderWidth: root.cardBorderWidth
            cardBackgroundColor: root.cardBackgroundColor
            telemetryAvailable: root.telemetryAvailable
            topology: monitoringBridge.topology
            cpuUsage: root.cpuUsage
            cpuTemperature: root.cpuTemperature
            cpuFrequencyGHz: root.cpuFrequencyGHz
            ramUsage: root.ramUsage
            ramUsedGiB: root.ramUsedGiB
            ramTotalGiB: root.ramTotalGiB
            gpuUsage: root.gpuUsage
            gpuTemperature: root.gpuTemperature
            gpuVramUsedGiB: root.gpuVramUsedGiB
            gpuVramTotalGiB: root.gpuVramTotalGiB
            storageUsage: root.storageUsage
            storageTemperature: root.storageTemperature
            storageReadMbps: root.storageReadMbps
            storageWriteMbps: root.storageWriteMbps
            networkDownloadMbps: root.networkDownloadMbps
            networkUploadMbps: root.networkUploadMbps
        }

        // ResourcePulse — live bottleneck diagnosis bar
        Rectangle {
            objectName: "resourcePulseBar"
            width: 5 * root.cardSize + 4 * root.cardSpacing
            height: Math.round(34 * root.uiScale)
            radius: Math.round(root.cardRadius * 0.65)
            color: root.cardBackgroundColor
            border.width: root.cardBorderWidth
            border.color: root.resourcePulseDiagnosis.accentColor

            Rectangle {
                id: pulseShadowSrc
                anchors.fill: parent
                radius: parent.radius
                color: root.cardBackgroundColor
                visible: false
            }
            MultiEffect {
                anchors.fill: parent
                source: pulseShadowSrc
                z: -1
                visible: root.cardOpacity > 0.05
                shadowEnabled: true
                shadowBlur: 0.65
                shadowVerticalOffset: 3
                shadowColor: root.cardShadowColor
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: Math.round(12 * root.uiScale)
                anchors.rightMargin: Math.round(12 * root.uiScale)
                spacing: Math.round(10 * root.uiScale)

                Rectangle {
                    objectName: "resourcePulseBadge"
                    anchors.verticalCenter: parent.verticalCenter
                    radius: Math.round(5 * root.uiScale)
                    color: root.resourcePulseDiagnosis.accentColor
                    width: pulseBadgeLabel.implicitWidth + Math.round(14 * root.uiScale)
                    height: Math.round(20 * root.uiScale)

                    Text {
                        id: pulseBadgeLabel
                        anchors.centerIn: parent
                        text: root.resourcePulseDiagnosis.badge
                        color: root.themeBg
                        font.pixelSize: Math.max(9, Math.round(10 * root.uiScale))
                        font.bold: true
                    }
                }

                Text {
                    objectName: "resourcePulseSummary"
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.resourcePulseDiagnosis.summary
                    color: root.themeText
                    font.pixelSize: Math.max(10, Math.round(11 * root.uiScale))
                    elide: Text.ElideRight
                    width: parent.width - pulseBadgeLabel.implicitWidth - Math.round(30 * root.uiScale)
                }
            }
        }

        Row {
            objectName: "podsRow"
            spacing: root.cardSpacing

        // Pod 1: CPU LOAD
        Rectangle {
            objectName: "cpuPod"
            width: root.cardSize
            height: root.cardSize
            radius: root.cardRadius
            color: root.cardBackgroundColor
            border.width: root.cardBorderWidth
            border.color: root.podBorderColor(root.hasCpuUsage, root.cpuUsage)

            Rectangle { id: cpuShadowSrc; anchors.fill: parent; radius: parent.radius; color: root.cardBackgroundColor; visible: false }
            MultiEffect { anchors.fill: parent; source: cpuShadowSrc; z: -1; visible: root.cardOpacity > 0.05; shadowEnabled: true; shadowBlur: 0.7; shadowVerticalOffset: 4; shadowColor: root.cardShadowColor }

            Canvas {
                id: gauge
                objectName: "cpuGauge"
                anchors.fill: parent
                anchors.margins: root.gaugeMargin

                property int paintCount: 0
                property bool lastPaintedActive: false
                property real lastPaintedValue: -1

                onPaint: {
                    var active = root.hasCpuUsage
                    var val = active ? Number(root.cpuUsage) : -1
                    root.drawGaugeArc(getContext("2d"), width, height, root.uiScale, active, val)
                    lastPaintedActive = active
                    lastPaintedValue = active ? Math.max(0, Math.min(100, val)) : -1
                    paintCount += 1
                }

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                Connections {
                    target: root
                    function onCpuUsageChanged() { gauge.requestPaint() }
                    function onHasCpuUsageChanged() { gauge.requestPaint() }
                }
            }

            Label {
                id: cpuTitle
                objectName: "cpuTitleLabel"
                anchors.top: parent.top
                anchors.topMargin: root.titleTopMargin
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.56
                horizontalAlignment: Text.AlignHCenter
                text: "CPU LOAD"
                color: root.themeSubtext
                font.pixelSize: root.scaledPx(10, 6)
                font.letterSpacing: 1.5 * root.uiScale
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 6
            }

            Column {
                anchors.top: cpuTitle.bottom
                anchors.topMargin: 1 * root.uiScale
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.68
                spacing: 1 * root.uiScale

                Label {
                    objectName: "cpuUsageLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.hasCpuUsage ? Number(root.cpuUsage).toFixed(1) : "—"
                    color: root.themeText
                    font.pixelSize: root.scaledPx(34, 16)
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: root.scaledPx(18, 11)
                }

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "%"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(13, 8)
                    font.bold: true
                }

                Label {
                    objectName: "cpuTempLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.cpuTemperature !== null ? Number(root.cpuTemperature).toFixed(0) + " °C" : "— °C"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(12, 7)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }

                Label {
                    objectName: "cpuFreqLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.cpuFrequencyMHz !== null ? Number(root.cpuFrequencyMHz).toFixed(0) + " MHz" : "— MHz"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(12, 7)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                objectName: "cpuAccentBar"
                width: root.accentWidth
                height: root.accentHeight
                radius: root.accentRadius
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.accentBottomMargin
                color: root.themeAccent
            }
        }

        // Pod 2: RAM USAGE
        Rectangle {
            objectName: "ramPod"
            width: root.cardSize
            height: root.cardSize
            radius: root.cardRadius
            color: root.cardBackgroundColor
            border.width: root.cardBorderWidth
            border.color: root.podBorderColor(root.hasRamUsage, root.ramUsage)

            Rectangle { id: ramShadowSrc; anchors.fill: parent; radius: parent.radius; color: root.cardBackgroundColor; visible: false }
            MultiEffect { anchors.fill: parent; source: ramShadowSrc; z: -1; visible: root.cardOpacity > 0.05; shadowEnabled: true; shadowBlur: 0.7; shadowVerticalOffset: 4; shadowColor: root.cardShadowColor }

            Canvas {
                id: ramGauge
                objectName: "ramGauge"
                anchors.fill: parent
                anchors.margins: root.gaugeMargin

                property int paintCount: 0
                property bool lastPaintedActive: false
                property real lastPaintedValue: -1

                onPaint: {
                    var active = root.hasRamUsage
                    var val = active ? Number(root.ramUsage) : -1
                    root.drawGaugeArc(getContext("2d"), width, height, root.uiScale, active, val)
                    lastPaintedActive = active
                    lastPaintedValue = active ? Math.max(0, Math.min(100, val)) : -1
                    paintCount += 1
                }

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                Connections {
                    target: root
                    function onRamUsageChanged() { ramGauge.requestPaint() }
                    function onHasRamUsageChanged() { ramGauge.requestPaint() }
                }
            }

            Label {
                id: ramTitle
                objectName: "ramTitleLabel"
                anchors.top: parent.top
                anchors.topMargin: root.titleTopMargin
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.56
                horizontalAlignment: Text.AlignHCenter
                text: "RAM USAGE"
                color: root.themeSubtext
                font.pixelSize: root.scaledPx(10, 6)
                font.letterSpacing: 1.5 * root.uiScale
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 6
            }

            Column {
                anchors.top: ramTitle.bottom
                anchors.topMargin: 1 * root.uiScale
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.68
                spacing: 1 * root.uiScale

                Label {
                    objectName: "ramUsageLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.hasRamUsage ? Number(root.ramUsage).toFixed(1) : "—"
                    color: root.themeText
                    font.pixelSize: root.scaledPx(34, 16)
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: root.scaledPx(18, 11)
                }

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "%"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(13, 8)
                    font.bold: true
                }

                Label {
                    objectName: "ramTotalLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.ramCapacityValid ? Number(root.ramTotalGiB).toFixed(1) + " GiB RAM" : "— GiB RAM"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(12, 7)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                objectName: "ramAccentBar"
                width: root.accentWidth
                height: root.accentHeight
                radius: root.accentRadius
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.accentBottomMargin
                color: root.themeAccent
            }
        }

        // Pod 3: GPU LOAD
        Rectangle {
            objectName: "gpuPod"
            width: root.cardSize
            height: root.cardSize
            radius: root.cardRadius
            color: root.cardBackgroundColor
            border.width: root.cardBorderWidth
            border.color: root.podBorderColor(root.hasGpuUsage, root.gpuUsage)

            Rectangle { id: gpuShadowSrc; anchors.fill: parent; radius: parent.radius; color: root.cardBackgroundColor; visible: false }
            MultiEffect { anchors.fill: parent; source: gpuShadowSrc; z: -1; visible: root.cardOpacity > 0.05; shadowEnabled: true; shadowBlur: 0.7; shadowVerticalOffset: 4; shadowColor: root.cardShadowColor }

            Canvas {
                id: gpuGauge
                objectName: "gpuGauge"
                anchors.fill: parent
                anchors.margins: root.gaugeMargin

                property int paintCount: 0
                property bool lastPaintedActive: false
                property real lastPaintedValue: -1

                onPaint: {
                    var active = root.hasGpuUsage
                    var val = active ? Number(root.gpuUsage) : -1
                    root.drawGaugeArc(getContext("2d"), width, height, root.uiScale, active, val)
                    lastPaintedActive = active
                    lastPaintedValue = active ? Math.max(0, Math.min(100, val)) : -1
                    paintCount += 1
                }

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                Connections {
                    target: root
                    function onGpuUsageChanged() { gpuGauge.requestPaint() }
                    function onHasGpuUsageChanged() { gpuGauge.requestPaint() }
                }
            }

            Label {
                id: gpuTitle
                objectName: "gpuTitleLabel"
                anchors.top: parent.top
                anchors.topMargin: root.titleTopMargin
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.56
                horizontalAlignment: Text.AlignHCenter
                text: "GPU LOAD"
                color: root.themeSubtext
                font.pixelSize: root.scaledPx(10, 6)
                font.letterSpacing: 1.5 * root.uiScale
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 6
            }

            Column {
                anchors.top: gpuTitle.bottom
                anchors.topMargin: 1 * root.uiScale
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.62
                spacing: 1 * root.uiScale

                Label {
                    objectName: "gpuUsageLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.hasGpuUsage ? Number(root.gpuUsage).toFixed(1) : "—"
                    color: root.themeText
                    font.pixelSize: root.scaledPx(34, 16)
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: root.scaledPx(18, 11)
                }

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "%"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(13, 8)
                    font.bold: true
                }

                Label {
                    objectName: "gpuMetaLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: (root.gpuTemperature !== null ? Number(root.gpuTemperature).toFixed(0) + " °C" : "— °C")
                          + "  •  "
                          + (root.gpuVramValid
                             ? Number(root.gpuVramUsedGiB).toFixed(1) + "/" + Number(root.gpuVramTotalGiB).toFixed(1) + " GiB"
                             : "—/— GiB")
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(10, 6)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }

                Label {
                    objectName: "gpuClockLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.gpuCoreClockMHz !== null ? Number(root.gpuCoreClockMHz).toFixed(0) + " MHz" : "— MHz"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(11, 6)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                objectName: "gpuAccentBar"
                width: root.accentWidth
                height: root.accentHeight
                radius: root.accentRadius
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.accentBottomMargin
                color: root.themeAccent
            }
        }

        // Pod 4: STORAGE
        Rectangle {
            objectName: "storagePod"
            width: root.cardSize
            height: root.cardSize
            radius: root.cardRadius
            color: root.cardBackgroundColor
            border.color: root.podBorderColor(root.hasStorageUsage, root.storageUsage)
            border.width: root.cardBorderWidth

            Rectangle { id: storageShadowSrc; anchors.fill: parent; radius: parent.radius; color: root.cardBackgroundColor; visible: false }
            MultiEffect { anchors.fill: parent; source: storageShadowSrc; z: -1; visible: root.cardOpacity > 0.05; shadowEnabled: true; shadowBlur: 0.7; shadowVerticalOffset: 4; shadowColor: root.cardShadowColor }

            Canvas {
                id: storageGauge
                objectName: "storageGauge"
                anchors.fill: parent
                anchors.margins: root.gaugeMargin

                property int paintCount: 0
                property bool lastPaintedActive: false
                property real lastPaintedValue: -1

                onPaint: {
                    var active = root.hasStorageUsage
                    var val = active ? Number(root.storageUsage) : -1
                    root.drawGaugeArc(getContext("2d"), width, height, root.uiScale, active, val)
                    lastPaintedActive = active
                    lastPaintedValue = active ? Math.max(0, Math.min(100, val)) : -1
                    paintCount += 1
                }

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                Connections {
                    target: root
                    function onStorageUsageChanged() { storageGauge.requestPaint() }
                    function onHasStorageUsageChanged() { storageGauge.requestPaint() }
                }
            }

            Label {
                id: storageTitle
                objectName: "storageTitleLabel"
                anchors.top: parent.top
                anchors.topMargin: root.titleTopMargin
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.56
                horizontalAlignment: Text.AlignHCenter
                text: "STORAGE"
                color: root.themeSubtext
                font.pixelSize: root.scaledPx(10, 6)
                font.letterSpacing: 1.5 * root.uiScale
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 6
            }

            Column {
                anchors.top: storageTitle.bottom
                anchors.topMargin: 1 * root.uiScale
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.62
                spacing: 1 * root.uiScale

                Label {
                    objectName: "storageUsageLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.hasStorageUsage ? Number(root.storageUsage).toFixed(1) : "—"
                    color: root.themeText
                    font.pixelSize: root.scaledPx(34, 16)
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: root.scaledPx(18, 11)
                }

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: "%"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(13, 8)
                    font.bold: true
                }

                Label {
                    objectName: "storageCapacityLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.storageFilesystemCapacityValid
                        ? Number(root.storageFilesystemUsedGB).toFixed(1) + " / " + Number(root.storageFilesystemTotalGB).toFixed(1) + " GB"
                        : "— / — GB"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(10, 6)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }

                Label {
                    objectName: "storageTempLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: root.storageTemperature !== null
                        ? Number(root.storageTemperature).toFixed(0) + " °C"
                        : "— °C"
                    color: root.themeAccent
                    font.pixelSize: root.scaledPx(11, 6)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }

                Label {
                    objectName: "storageIoLabel"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: (root.storageReadMbps !== null || root.storageWriteMbps !== null)
                        ? ("R " + Number(root.storageReadMbps || 0).toFixed(1) + " / W " + Number(root.storageWriteMbps || 0).toFixed(1) + " MB/s")
                        : "R — / W — MB/s"
                    color: root.themeSubtext
                    font.pixelSize: root.scaledPx(9, 6)
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 6
                    elide: Text.ElideRight
                }
            }

            Rectangle {
                objectName: "storageAccentBar"
                width: root.accentWidth
                height: root.accentHeight
                radius: root.accentRadius
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.accentBottomMargin
                color: root.themeAccent
            }
        }

        // Pod 5: NETWORK
        Rectangle {
            objectName: "networkPod"
            width: root.cardSize
            height: root.cardSize
            radius: root.cardRadius
            color: root.cardBackgroundColor
            border.color: root.podBorderColor(root.networkActivityPercent > 0, root.networkActivityPercent)
            border.width: root.cardBorderWidth

            Rectangle { id: networkShadowSrc; anchors.fill: parent; radius: parent.radius; color: root.cardBackgroundColor; visible: false }
            MultiEffect { anchors.fill: parent; source: networkShadowSrc; z: -1; visible: root.cardOpacity > 0.05; shadowEnabled: true; shadowBlur: 0.7; shadowVerticalOffset: 4; shadowColor: root.cardShadowColor }

            Label {
                id: networkTitle
                objectName: "networkTitleLabel"
                anchors.top: parent.top
                anchors.topMargin: root.titleTopMargin
                anchors.horizontalCenter: parent.horizontalCenter
                width: root.cardSize * 0.72
                horizontalAlignment: Text.AlignHCenter
                text: "NETWORK"
                color: root.themeSubtext
                font.pixelSize: root.scaledPx(10, 6)
                font.letterSpacing: 1.5 * root.uiScale
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 6
            }

            Item {
                anchors.top: networkTitle.bottom
                anchors.topMargin: 4 * root.uiScale
                anchors.bottom: networkAccent.top
                anchors.bottomMargin: 4 * root.uiScale
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 12 * root.uiScale
                anchors.rightMargin: 12 * root.uiScale

                Column {
                    anchors.centerIn: parent
                    width: parent.width
                    spacing: 2 * root.uiScale

                    Label {
                        objectName: "networkDownloadTitleLabel"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: "↓  DOWNLOAD"
                        color: root.themeAccent
                        font.pixelSize: root.scaledPx(9, 6)
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 6
                    }

                    Label {
                        objectName: "networkDownloadLabel"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.networkDownloadMbps !== null
                            ? Number(root.networkDownloadMbps).toFixed(2) + " Mbps"
                            : "— Mbps"
                        color: root.themeText
                        font.pixelSize: root.scaledPx(18, 10)
                        font.bold: true
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: root.scaledPx(10, 7)
                        elide: Text.ElideRight
                    }

                    Label {
                        objectName: "networkUploadTitleLabel"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: "↑  UPLOAD"
                        color: root.themeAccent
                        font.pixelSize: root.scaledPx(9, 6)
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 6
                    }

                    Label {
                        objectName: "networkUploadLabel"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.networkUploadMbps !== null
                            ? Number(root.networkUploadMbps).toFixed(2) + " Mbps"
                            : "— Mbps"
                        color: root.themeText
                        font.pixelSize: root.scaledPx(18, 10)
                        font.bold: true
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: root.scaledPx(10, 7)
                        elide: Text.ElideRight
                    }

                    Label {
                        objectName: "networkPingLabel"
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.networkPingMs !== null
                            ? Number(root.networkPingMs).toFixed(1) + " ms  •  PING"
                            : "— ms  •  PING"
                        color: root.themeAccent
                        font.pixelSize: root.scaledPx(10, 6)
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 6
                        elide: Text.ElideRight
                    }
                }
            }

            Rectangle {
                id: networkAccent
                objectName: "networkAccentBar"
                width: root.accentWidth
                height: root.accentHeight
                radius: root.accentRadius
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.accentBottomMargin
                color: root.themeAccent
            }
        }
        }
    }
}

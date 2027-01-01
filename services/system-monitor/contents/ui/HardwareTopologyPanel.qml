import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import org.kde.kirigami as Kirigami

Rectangle {
    id: panel
    objectName: "hardwareTopologyPanel"

    property real uiScale: 1.0
    property real cardSize: 180
    property real cardSpacing: 12
    property real cardRadius: 24
    property real cardBorderWidth: 1
    property color cardBackgroundColor: Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, 0.6)

    property bool telemetryAvailable: false
    property var topology: ({})

    property var cpuUsage: null
    property var cpuTemperature: null
    property var cpuFrequencyGHz: null
    property var ramUsage: null
    property var ramUsedGiB: null
    property var ramTotalGiB: null
    property var gpuUsage: null
    property var gpuTemperature: null
    property var gpuVramUsedGiB: null
    property var gpuVramTotalGiB: null
    property var storageUsage: null
    property var storageTemperature: null
    property var storageReadMbps: null
    property var storageWriteMbps: null
    property var networkDownloadMbps: null
    property var networkUploadMbps: null

    property string selectedNode: ""
    property string hoveredNode: ""
    readonly property string activeDetailNode: panel.hoveredNode !== "" ? panel.hoveredNode : panel.selectedNode

    // Active Plasma 6 system theme palette tokens (semantic amber/crimson preserved)
    readonly property color colorCyan: Kirigami.Theme.highlightColor
    readonly property color colorNeonBlue: Qt.darker(Kirigami.Theme.highlightColor, 1.2)
    readonly property color colorCyberViolet: Qt.tint(Kirigami.Theme.highlightColor, Qt.rgba(0.48, 0.30, 1.0, 0.35))
    readonly property color colorChrome: Kirigami.Theme.disabledTextColor
    readonly property color colorChromeBright: Kirigami.Theme.textColor
    readonly property color colorAmber: "#FFB300"
    readonly property color colorCrimson: "#FF1744"
    readonly property color colorNavyDim: Kirigami.Theme.alternateBackgroundColor

    readonly property string activeDetailText: {
        var n = panel.activeDetailNode
        if (n === "cpu") {
            var cpuModel = (panel.topology && panel.topology.cpuModel) ? String(panel.topology.cpuModel) : "CPU"
            var parts = [cpuModel]
            if (panel.cpuFrequencyGHz !== null)
                parts.push(Number(panel.cpuFrequencyGHz).toFixed(2) + " GHz")
            if (panel.cpuTemperature !== null)
                parts.push(Number(panel.cpuTemperature).toFixed(0) + "°C")
            return parts.join(" · ")
        }
        if (n === "ram") {
            var rParts = ["RAM (" + panel.ramLinkText + ")"]
            if (panel.ramUsedGiB !== null && panel.ramTotalGiB !== null)
                rParts.push(Number(panel.ramUsedGiB).toFixed(1) + " / " + Number(panel.ramTotalGiB).toFixed(1) + " GiB")
            return rParts.join(" · ")
        }
        if (n === "gpu") {
            var drv = (panel.topology && panel.topology.gpuDriver) ? String(panel.topology.gpuDriver) : "GPU"
            var gParts = [drv + " (" + panel.gpuLinkText + ")"]
            if (panel.gpuVramUsedGiB !== null && panel.gpuVramTotalGiB !== null)
                gParts.push(Number(panel.gpuVramUsedGiB).toFixed(1) + " / " + Number(panel.gpuVramTotalGiB).toFixed(1) + " GiB VRAM")
            if (panel.gpuTemperature !== null)
                gParts.push(Number(panel.gpuTemperature).toFixed(0) + "°C")
            return gParts.join(" · ")
        }
        if (n === "storage") {
            var nvmeModel = (panel.topology && panel.topology.nvmeModel) ? String(panel.topology.nvmeModel) : "NVMe"
            var sParts = [nvmeModel + " (" + panel.nvmeLinkText + ")"]
            if (panel.hasStorageIo)
                sParts.push("R " + Number(panel.storageReadMbps || 0).toFixed(1) + " / W " + Number(panel.storageWriteMbps || 0).toFixed(1) + " MB/s")
            if (panel.storageTemperature !== null)
                sParts.push(Number(panel.storageTemperature).toFixed(0) + "°C")
            return sParts.join(" · ")
        }
        if (n === "network") {
            var iface = (panel.topology && panel.topology.netInterface) ? String(panel.topology.netInterface) : "NET"
            var nParts = [iface + " (" + panel.netLinkText + ")"]
            if (panel.telemetryAvailable)
                nParts.push("↓ " + Number(panel.networkDownloadMbps || 0).toFixed(1) + " / ↑ " + Number(panel.networkUploadMbps || 0).toFixed(1) + " Mbps")
            return nParts.join(" · ")
        }
        return panel.telemetryAvailable ? "LIVE BUS TELEMETRY" : "STANDBY"
    }

    function scaledPx(basePx, minPx) {
        return Math.max(minPx, Math.round(basePx * panel.uiScale))
    }

    function pulseDurationMs(activityRatio, minMs, maxMs) {
        var clamped = Math.max(0, Math.min(1, activityRatio))
        return Math.round(maxMs - clamped * (maxMs - minMs))
    }

    function blendColor(c1, c2, t) {
        var k = Math.max(0, Math.min(1, t))
        return Qt.rgba(
            c1.r + (c2.r - c1.r) * k,
            c1.g + (c2.g - c1.g) * k,
            c1.b + (c2.b - c1.b) * k,
            1.0
        )
    }

    // Dynamic thermal & load color ramp:
    // Cyan (#00E5FF) -> Neon Blue/Violet (#7C4DFF) -> Cyber Amber (#FFB300) -> Neon Crimson (#FF1744)
    function thermalAccent(usageRatio, tempC, coolTemp, hotTemp, baseColor) {
        if (!panel.telemetryAvailable)
            return panel.colorNavyDim

        var loadScore = Math.max(0, Math.min(1, usageRatio))
        var tempScore = 0
        if (tempC !== null && tempC !== undefined && !isNaN(Number(tempC))) {
            tempScore = Math.max(0, Math.min(1, (Number(tempC) - coolTemp) / Math.max(1, hotTemp - coolTemp)))
        }
        var heat = Math.max(loadScore * 0.85, tempScore)

        if (heat < 0.35)
            return panel.blendColor(baseColor, panel.colorNeonBlue, heat / 0.35 * 0.45)
        if (heat < 0.62)
            return panel.blendColor(panel.colorNeonBlue, panel.colorCyberViolet, (heat - 0.35) / 0.27)
        if (heat < 0.82)
            return panel.blendColor(panel.colorCyberViolet, panel.colorAmber, (heat - 0.62) / 0.20)
        return panel.blendColor(panel.colorAmber, panel.colorCrimson, (heat - 0.82) / 0.18)
    }

    readonly property real cpuActivity: panel.cpuUsage !== null ? Math.min(1, Number(panel.cpuUsage) / 100) : 0
    readonly property real ramActivity: panel.ramUsage !== null ? Math.min(1, Number(panel.ramUsage) / 100) : 0
    readonly property real gpuActivity: panel.gpuUsage !== null ? Math.min(1, Number(panel.gpuUsage) / 100) : 0
    readonly property real storageTotalIo: (panel.storageReadMbps !== null ? Number(panel.storageReadMbps) : 0)
        + (panel.storageWriteMbps !== null ? Number(panel.storageWriteMbps) : 0)
    readonly property bool hasStorageIo: panel.storageReadMbps !== null || panel.storageWriteMbps !== null
    readonly property real storageActivity: panel.hasStorageIo
        ? Math.min(1, panel.storageTotalIo / 250)
        : (panel.storageUsage !== null ? 0.15 : 0)
    readonly property real netTotalMbps: (panel.networkDownloadMbps !== null ? Number(panel.networkDownloadMbps) : 0)
        + (panel.networkUploadMbps !== null ? Number(panel.networkUploadMbps) : 0)
    readonly property real netActivity: Math.min(1, panel.netTotalMbps / 100)

    readonly property color cpuAccent: panel.thermalAccent(panel.cpuActivity, panel.cpuTemperature, 42, 88, panel.colorCyan)
    readonly property color ramAccent: panel.thermalAccent(panel.ramActivity, null, 40, 85, panel.colorNeonBlue)
    readonly property color gpuAccent: panel.thermalAccent(panel.gpuActivity, panel.gpuTemperature, 42, 86, panel.colorCyberViolet)
    readonly property color storageAccent: panel.thermalAccent(panel.storageActivity, panel.storageTemperature, 36, 72, panel.colorCyan)
    readonly property color netAccent: panel.thermalAccent(panel.netActivity, null, 40, 85, panel.colorCyan)

    readonly property string ramLinkText: (panel.topology && panel.topology.ramLink) ? String(panel.topology.ramLink) : "IMC"
    readonly property string gpuLinkText: (panel.topology && panel.topology.gpuLink) ? String(panel.topology.gpuLink) : "PCIe"
    readonly property string nvmeLinkText: (panel.topology && panel.topology.nvmeLink) ? String(panel.topology.nvmeLink) : "PCIe"
    readonly property bool netViaChipset: Boolean(panel.topology && panel.topology.netViaChipset)
    readonly property string netLinkText: {
        var link = (panel.topology && panel.topology.netLink) ? String(panel.topology.netLink) : "ETH"
        return panel.netViaChipset ? ("PCH · " + link) : link
    }

    width: panel.cardSize * 5 + panel.cardSpacing * 4
    height: Math.round(98 * panel.uiScale)
    radius: panel.cardRadius
    color: panel.cardBackgroundColor
    border.width: panel.cardBorderWidth
    border.color: panel.telemetryAvailable ? panel.colorNeonBlue : panel.colorNavyDim
    clip: true

    // Cyberpunk PCB Grid + Circuit Traces + Orbit Chrome Corner Brackets
    Canvas {
        id: circuitBackdrop
        anchors.fill: parent
        opacity: panel.telemetryAvailable ? 0.9 : 0.45

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        Connections {
            target: panel
            function onTelemetryAvailableChanged() { circuitBackdrop.requestPaint() }
            function onUiScaleChanged() { circuitBackdrop.requestPaint() }
        }

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)

            var s = panel.uiScale
            var step = Math.max(10, Math.round(16 * s))

            // Fine theme-aware grid
            ctx.strokeStyle = Qt.rgba(panel.colorNeonBlue.r, panel.colorNeonBlue.g, panel.colorNeonBlue.b, 0.14).toString()
            ctx.lineWidth = Math.max(1, Math.round(1 * s))
            ctx.beginPath()
            for (var gx = step; gx < width; gx += step) {
                ctx.moveTo(gx, 0)
                ctx.lineTo(gx, height)
            }
            for (var gy = step; gy < height; gy += step) {
                ctx.moveTo(0, gy)
                ctx.lineTo(width, gy)
            }
            ctx.stroke()

            // Subtle 45-degree PCB traces in background
            ctx.strokeStyle = Qt.rgba(panel.colorCyan.r, panel.colorCyan.g, panel.colorCyan.b, 0.16).toString()
            ctx.lineWidth = Math.max(1, 1.1 * s)
            ctx.beginPath()
            // Left circuit trace
            ctx.moveTo(14 * s, height - 10 * s)
            ctx.lineTo(54 * s, height - 10 * s)
            ctx.lineTo(66 * s, height - 22 * s)
            ctx.lineTo(118 * s, height - 22 * s)
            // Right circuit trace
            ctx.moveTo(width - 14 * s, height - 10 * s)
            ctx.lineTo(width - 54 * s, height - 10 * s)
            ctx.lineTo(width - 66 * s, height - 22 * s)
            ctx.lineTo(width - 118 * s, height - 22 * s)
            // Top center tech rail
            ctx.moveTo(width * 0.28, 12 * s)
            ctx.lineTo(width * 0.32, 18 * s)
            ctx.lineTo(width * 0.68, 18 * s)
            ctx.lineTo(width * 0.72, 12 * s)
            ctx.stroke()

            // PCB via pads
            ctx.fillStyle = Qt.rgba(panel.colorChrome.r, panel.colorChrome.g, panel.colorChrome.b, 0.35).toString()
            var vias = [
                [118 * s, height - 22 * s],
                [width - 118 * s, height - 22 * s],
                [width * 0.32, 18 * s],
                [width * 0.68, 18 * s]
            ]
            for (var i = 0; i < vias.length; i++) {
                ctx.beginPath()
                ctx.arc(vias[i][0], vias[i][1], Math.max(1.5, 2 * s), 0, Math.PI * 2)
                ctx.fill()
            }

            // Orbit Chrome corner HUD brackets
            var pad = Math.round(7 * s)
            var arm = Math.round(12 * s)
            ctx.strokeStyle = panel.telemetryAvailable
                ? Qt.rgba(panel.colorCyan.r, panel.colorCyan.g, panel.colorCyan.b, 0.75).toString()
                : Qt.rgba(panel.colorNeonBlue.r, panel.colorNeonBlue.g, panel.colorNeonBlue.b, 0.35).toString()
            ctx.lineWidth = Math.max(1.2, 1.5 * s)
            ctx.beginPath()
            // Top-left
            ctx.moveTo(pad, pad + arm)
            ctx.lineTo(pad, pad)
            ctx.lineTo(pad + arm, pad)
            // Top-right
            ctx.moveTo(width - pad - arm, pad)
            ctx.lineTo(width - pad, pad)
            ctx.lineTo(width - pad, pad + arm)
            // Bottom-left
            ctx.moveTo(pad, height - pad - arm)
            ctx.lineTo(pad, height - pad)
            ctx.lineTo(pad + arm, height - pad)
            // Bottom-right
            ctx.moveTo(width - pad - arm, height - pad)
            ctx.lineTo(width - pad, height - pad)
            ctx.lineTo(width - pad, height - pad - arm)
            ctx.stroke()
        }
    }

    // Sweeping vertical cyber scanline
    Rectangle {
        id: verticalScanline
        width: Math.max(18, Math.round(48 * panel.uiScale))
        height: parent.height
        y: 0
        visible: panel.telemetryAvailable
        opacity: 0.14
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: panel.colorCyan }
            GradientStop { position: 1.0; color: "transparent" }
        }

        NumberAnimation on x {
            from: -verticalScanline.width
            to: panel.width
            duration: 4200
            loops: Animation.Infinite
            running: verticalScanline.visible
        }
    }

    // Dual-layer holographic top chrome scanline
    Rectangle {
        width: parent.width * 0.64
        height: Math.max(2, Math.round(2 * panel.uiScale))
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Math.max(1, Math.round(1 * panel.uiScale))
        radius: 1
        opacity: panel.telemetryAvailable ? 0.75 : 0.2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.25; color: panel.colorNeonBlue }
            GradientStop { position: 0.5; color: panel.colorChromeBright }
            GradientStop { position: 0.75; color: panel.colorCyan }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    // Live status LED + Top micro-header
    Rectangle {
        id: liveLed
        width: Math.max(5, Math.round(6 * panel.uiScale))
        height: width
        radius: width / 2
        anchors.verticalCenter: headerLabel.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: Math.round(18 * panel.uiScale)
        color: panel.telemetryAvailable ? panel.cpuAccent : panel.colorNavyDim

        SequentialAnimation on opacity {
            running: panel.telemetryAvailable
            loops: Animation.Infinite
            NumberAnimation { from: 0.35; to: 1.0; duration: 750; easing.type: Easing.InOutSine }
            NumberAnimation { from: 1.0; to: 0.35; duration: 750; easing.type: Easing.InOutSine }
        }
    }

    Label {
        id: headerLabel
        objectName: "topologyHeaderLabel"
        anchors.top: parent.top
        anchors.topMargin: Math.round(6 * panel.uiScale)
        anchors.left: liveLed.right
        anchors.leftMargin: Math.round(6 * panel.uiScale)
        text: "HARDWARE TOPOLOGY"
        color: panel.colorChrome
        opacity: 0.92
        font.pixelSize: panel.scaledPx(9, 6)
        font.bold: true
        font.letterSpacing: 1.4 * panel.uiScale
    }

    Label {
        objectName: "topologyStatusLabel"
        anchors.top: parent.top
        anchors.topMargin: Math.round(6 * panel.uiScale)
        anchors.right: parent.right
        anchors.rightMargin: Math.round(18 * panel.uiScale)
        anchors.left: parent.horizontalCenter
        anchors.leftMargin: -Math.round(140 * panel.uiScale)
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        text: panel.activeDetailText
        color: panel.activeDetailNode !== "" ? panel.colorChromeBright : (panel.telemetryAvailable ? panel.colorCyan : panel.colorNavyDim)
        font.pixelSize: panel.scaledPx(9, 6)
        font.bold: true
        font.letterSpacing: (panel.activeDetailNode !== "" ? 0.4 : 1.1) * panel.uiScale
    }

    // Center horizontal bus container aligned to the 5 cards below
    Item {
        id: busArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: Math.round(21 * panel.uiScale)
        anchors.bottomMargin: Math.round(7 * panel.uiScale)

        readonly property real nodeW: Math.round(102 * panel.uiScale)
        readonly property real nodeH: Math.round(48 * panel.uiScale)
        readonly property real centerY: height / 2

        function slotCenterX(index) {
            return index * (panel.cardSize + panel.cardSpacing) + panel.cardSize / 2
        }

        // Multi-layer glowing cyberpunk bus link with terminal pins & bi-directional comet trails
        component BusLink: Item {
            id: linkItem
            property real startX: 0
            property real endX: 0
            property string linkLabel: ""
            property color traceColor: panel.colorNeonBlue
            property color pulseColor: panel.colorCyan
            property color returnPulseColor: panel.colorChromeBright
            property real activity: 0.2
            property bool active: false

            x: Math.min(startX, endX)
            y: busArea.centerY - Math.round(16 * panel.uiScale)
            width: Math.max(14, Math.abs(endX - startX))
            height: Math.round(32 * panel.uiScale)

            // Outer neon glow halo
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.max(5, Math.round(7 * panel.uiScale))
                radius: height / 2
                color: linkItem.active ? linkItem.traceColor : panel.colorNavyDim
                opacity: linkItem.active ? (0.18 + 0.22 * linkItem.activity) : 0.08
            }

            // Secondary parallel PCB rail (lower)
            Rectangle {
                y: parent.height / 2 + Math.round(4 * panel.uiScale)
                x: Math.round(4 * panel.uiScale)
                width: Math.max(4, parent.width - Math.round(8 * panel.uiScale))
                height: Math.max(1, Math.round(1 * panel.uiScale))
                color: linkItem.active ? linkItem.pulseColor : panel.colorNavyDim
                opacity: linkItem.active ? 0.35 : 0.18
            }

            // Primary bus trace
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.max(2, Math.round(2.2 * panel.uiScale))
                color: linkItem.active ? linkItem.traceColor : panel.colorNavyDim
                opacity: linkItem.active ? 0.85 : 0.45
            }

            // Chrome core inner highlight line
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.max(1, Math.round(1 * panel.uiScale))
                color: panel.colorChromeBright
                opacity: linkItem.active ? 0.45 : 0.1
            }

            // Left terminal pin (dot + halo)
            Rectangle {
                width: Math.max(5, Math.round(6 * panel.uiScale))
                height: width
                radius: width / 2
                anchors.left: parent.left
                anchors.leftMargin: -width / 2
                anchors.verticalCenter: parent.verticalCenter
                color: linkItem.active ? linkItem.pulseColor : panel.colorNavyDim
                border.width: 1
                border.color: linkItem.active ? panel.colorChromeBright : panel.colorNavyDim
            }

            // Right terminal pin (dot + halo)
            Rectangle {
                width: Math.max(5, Math.round(6 * panel.uiScale))
                height: width
                radius: width / 2
                anchors.right: parent.right
                anchors.rightMargin: -width / 2
                anchors.verticalCenter: parent.verticalCenter
                color: linkItem.active ? linkItem.pulseColor : panel.colorNavyDim
                border.width: 1
                border.color: linkItem.active ? panel.colorChromeBright : panel.colorNavyDim
            }

            // Forward comet packet (left -> right)
            Item {
                id: forwardComet
                width: Math.max(12, Math.round((16 + 14 * linkItem.activity) * panel.uiScale))
                height: Math.max(4, Math.round(5 * panel.uiScale))
                anchors.verticalCenter: parent.verticalCenter
                visible: linkItem.active && linkItem.activity > 0.01
                opacity: 0.6 + 0.4 * linkItem.activity

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "transparent" }
                        GradientStop { position: 0.65; color: linkItem.pulseColor }
                        GradientStop { position: 1.0; color: panel.colorChromeBright }
                    }
                }

                NumberAnimation on x {
                    from: 0
                    to: Math.max(0, linkItem.width - forwardComet.width)
                    duration: panel.pulseDurationMs(linkItem.activity, 420, 1850)
                    loops: Animation.Infinite
                    running: forwardComet.visible
                }
            }

            // Reverse comet packet (right -> left) on secondary/main bus
            Item {
                id: reverseComet
                width: Math.max(10, Math.round((12 + 10 * linkItem.activity) * panel.uiScale))
                height: Math.max(3, Math.round(3.5 * panel.uiScale))
                y: parent.height / 2 + Math.round(2.5 * panel.uiScale)
                visible: linkItem.active && linkItem.activity > 0.03
                opacity: 0.5 + 0.45 * linkItem.activity

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: panel.colorChromeBright }
                        GradientStop { position: 0.35; color: linkItem.returnPulseColor }
                        GradientStop { position: 1.0; color: "transparent" }
                    }
                }

                NumberAnimation on x {
                    from: Math.max(0, linkItem.width - reverseComet.width)
                    to: 0
                    duration: panel.pulseDurationMs(linkItem.activity, 520, 2200)
                    loops: Animation.Infinite
                    running: reverseComet.visible
                }
            }

            // Secondary high-load burst packet (left -> right, staggered)
            Item {
                id: burstComet
                width: Math.max(8, Math.round(12 * panel.uiScale))
                height: Math.max(3, Math.round(3.5 * panel.uiScale))
                anchors.verticalCenter: parent.verticalCenter
                visible: linkItem.active && linkItem.activity > 0.35
                opacity: 0.75

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: "transparent" }
                        GradientStop { position: 0.7; color: linkItem.traceColor }
                        GradientStop { position: 1.0; color: panel.colorChromeBright }
                    }
                }

                NumberAnimation on x {
                    from: 0
                    to: Math.max(0, linkItem.width - burstComet.width)
                    duration: panel.pulseDurationMs(linkItem.activity, 320, 1250)
                    loops: Animation.Infinite
                    running: burstComet.visible
                }
            }

            // Real physical/logical link label
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.verticalCenter
                anchors.bottomMargin: Math.round(5 * panel.uiScale)
                text: linkItem.linkLabel
                color: linkItem.active ? panel.colorChrome : panel.colorNavyDim
                opacity: linkItem.active ? 0.95 : 0.45
                font.pixelSize: panel.scaledPx(8, 6)
                font.bold: true
                font.letterSpacing: 0.6 * panel.uiScale
            }
        }

        // Chamfered Cyberpunk HUD Hardware Node with CPU Hub Breathing Ring & Telemetry Bar
        component TopoNode: Item {
            id: nodeRect
            property int slotIndex: 0
            property string nodeKey: ""
            property string title: ""
            property string metricText: "—"
            property color accentColor: panel.colorCyan
            property real activity: 0.0
            property bool isHub: false
            readonly property bool isHighlighted: panel.selectedNode === nodeKey || panel.hoveredNode === nodeKey

            x: busArea.slotCenterX(slotIndex) - width / 2
            y: busArea.centerY - height / 2
            width: busArea.nodeW
            height: busArea.nodeH

            // CPU Hub breathing energy ring (outer halo)
            Rectangle {
                id: hubBreathOuter
                visible: nodeRect.isHub && panel.telemetryAvailable
                anchors.centerIn: parent
                width: parent.width + Math.round(10 * panel.uiScale)
                height: parent.height + Math.round(10 * panel.uiScale)
                radius: Math.round(10 * panel.uiScale)
                color: "transparent"
                border.width: Math.max(1.5, 2.0 * panel.uiScale)
                border.color: nodeRect.accentColor
                opacity: 0.35

                SequentialAnimation {
                    running: hubBreathOuter.visible
                    loops: Animation.Infinite
                    ParallelAnimation {
                        NumberAnimation {
                            target: hubBreathOuter
                            property: "scale"
                            from: 0.96
                            to: 1.07
                            duration: panel.pulseDurationMs(nodeRect.activity, 750, 1900)
                            easing.type: Easing.InOutSine
                        }
                        NumberAnimation {
                            target: hubBreathOuter
                            property: "opacity"
                            from: 0.55
                            to: 0.12
                            duration: panel.pulseDurationMs(nodeRect.activity, 750, 1900)
                            easing.type: Easing.InOutSine
                        }
                    }
                    ParallelAnimation {
                        NumberAnimation {
                            target: hubBreathOuter
                            property: "scale"
                            from: 1.07
                            to: 0.96
                            duration: panel.pulseDurationMs(nodeRect.activity, 750, 1900)
                            easing.type: Easing.InOutSine
                        }
                        NumberAnimation {
                            target: hubBreathOuter
                            property: "opacity"
                            from: 0.12
                            to: 0.55
                            duration: panel.pulseDurationMs(nodeRect.activity, 750, 1900)
                            easing.type: Easing.InOutSine
                        }
                    }
                }
            }

            // Subtle neon ambient glow behind active nodes
            Rectangle {
                anchors.centerIn: parent
                width: parent.width + Math.round(4 * panel.uiScale)
                height: parent.height + Math.round(4 * panel.uiScale)
                radius: Math.round(8 * panel.uiScale)
                color: nodeRect.accentColor
                opacity: panel.telemetryAvailable
                    ? (nodeRect.isHighlighted ? 0.26 : (nodeRect.isHub ? 0.18 : 0.11))
                    : 0.03
            }

            // 45-degree chamfered HUD frame
            Canvas {
                id: nodeFrame
                anchors.fill: parent

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                Connections {
                    target: nodeRect
                    function onAccentColorChanged() { nodeFrame.requestPaint() }
                    function onIsHighlightedChanged() { nodeFrame.requestPaint() }
                }
                Connections {
                    target: panel
                    function onTelemetryAvailableChanged() { nodeFrame.requestPaint() }
                }

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)

                    var cut = Math.max(5, Math.round(8 * panel.uiScale))
                    var pad = Math.max(1, Math.round(1.5 * panel.uiScale))
                    var w = width - pad * 2
                    var h = height - pad * 2

                    ctx.beginPath()
                    ctx.moveTo(pad + cut, pad)
                    ctx.lineTo(pad + w - cut, pad)
                    ctx.lineTo(pad + w, pad + cut)
                    ctx.lineTo(pad + w, pad + h - cut)
                    ctx.lineTo(pad + w - cut, pad + h)
                    ctx.lineTo(pad + cut, pad + h)
                    ctx.lineTo(pad, pad + h - cut)
                    ctx.lineTo(pad, pad + cut)
                    ctx.closePath()

                    // Theme-aware body fill
                    ctx.fillStyle = nodeRect.isHighlighted
                        ? Qt.rgba(panel.colorNavyDim.r, panel.colorNavyDim.g, panel.colorNavyDim.b, 0.96).toString()
                        : Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, 0.90).toString()
                    ctx.fill()

                    // Border stroke
                    ctx.lineWidth = Math.max(1, ((nodeRect.isHub || nodeRect.isHighlighted) ? 1.8 : 1.2) * panel.uiScale)
                    ctx.strokeStyle = nodeRect.isHighlighted
                        ? panel.colorChromeBright
                        : (panel.telemetryAvailable ? nodeRect.accentColor : panel.colorNavyDim)
                    ctx.stroke()

                    // Top chrome specular accent bar
                    ctx.beginPath()
                    ctx.moveTo(pad + cut + 4, pad + 1)
                    ctx.lineTo(pad + w - cut - 4, pad + 1)
                    ctx.lineWidth = Math.max(1, 1.2 * panel.uiScale)
                    ctx.strokeStyle = nodeRect.isHighlighted
                        ? Qt.rgba(panel.colorChromeBright.r, panel.colorChromeBright.g, panel.colorChromeBright.b, 0.9).toString()
                        : Qt.rgba(panel.colorChrome.r, panel.colorChrome.g, panel.colorChrome.b, 0.4).toString()
                    ctx.stroke()
                }
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onEntered: panel.hoveredNode = nodeRect.nodeKey
                onExited: {
                    if (panel.hoveredNode === nodeRect.nodeKey)
                        panel.hoveredNode = ""
                }
                onClicked: {
                    panel.selectedNode = (panel.selectedNode === nodeRect.nodeKey) ? "" : nodeRect.nodeKey
                }
            }

            Column {
                anchors.centerIn: parent
                anchors.verticalCenterOffset: -Math.round(2 * panel.uiScale)
                spacing: Math.max(1, Math.round(1.5 * panel.uiScale))
                width: parent.width - Math.round(12 * panel.uiScale)

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: nodeRect.title
                    color: nodeRect.isHighlighted ? panel.colorChromeBright : nodeRect.accentColor
                    font.pixelSize: panel.scaledPx(9, 6)
                    font.bold: true
                    font.letterSpacing: 0.7 * panel.uiScale
                    elide: Text.ElideRight
                }

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: nodeRect.metricText
                    color: panel.colorChromeBright
                    font.pixelSize: panel.scaledPx(10, 6)
                    font.bold: true
                    elide: Text.ElideRight
                }
            }

            // Bottom live telemetry load bar
            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Math.round(4 * panel.uiScale)
                width: parent.width - Math.round(22 * panel.uiScale)
                height: Math.max(2, Math.round(2.5 * panel.uiScale))
                radius: height / 2
                color: Qt.rgba(27 / 255, 39 / 255, 102 / 255, 0.75)

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: panel.telemetryAvailable
                        ? Math.max(height, Math.round(parent.width * Math.max(0.06, Math.min(1, nodeRect.activity))))
                        : 0
                    radius: height / 2
                    color: nodeRect.accentColor
                }
            }
        }

        // Links between consecutive aligned nodes
        BusLink {
            objectName: "topoLinkCpuRam"
            startX: busArea.slotCenterX(0) + busArea.nodeW / 2
            endX: busArea.slotCenterX(1) - busArea.nodeW / 2
            linkLabel: panel.ramLinkText
            traceColor: panel.ramAccent
            pulseColor: panel.colorCyan
            returnPulseColor: panel.colorChrome
            activity: panel.ramActivity
            active: panel.telemetryAvailable && panel.ramUsage !== null
        }

        BusLink {
            objectName: "topoLinkCpuGpu"
            startX: busArea.slotCenterX(1) + busArea.nodeW / 2
            endX: busArea.slotCenterX(2) - busArea.nodeW / 2
            linkLabel: panel.gpuLinkText
            traceColor: panel.gpuAccent
            pulseColor: panel.colorCyan
            returnPulseColor: panel.colorCyberViolet
            activity: panel.gpuActivity
            active: panel.telemetryAvailable && panel.gpuUsage !== null
        }

        BusLink {
            objectName: "topoLinkCpuStorage"
            startX: busArea.slotCenterX(2) + busArea.nodeW / 2
            endX: busArea.slotCenterX(3) - busArea.nodeW / 2
            linkLabel: panel.nvmeLinkText
            traceColor: panel.storageAccent
            pulseColor: panel.colorCyan
            returnPulseColor: panel.colorChrome
            activity: panel.storageActivity
            active: panel.telemetryAvailable && (panel.hasStorageIo || panel.storageUsage !== null)
        }

        BusLink {
            objectName: "topoLinkCpuNetwork"
            startX: busArea.slotCenterX(3) + busArea.nodeW / 2
            endX: busArea.slotCenterX(4) - busArea.nodeW / 2
            linkLabel: panel.netLinkText
            traceColor: panel.netAccent
            pulseColor: panel.colorCyan
            returnPulseColor: panel.colorNeonBlue
            activity: panel.netActivity
            active: panel.telemetryAvailable && panel.netTotalMbps > 0
        }

        // 5 Hardware Nodes aligned directly above CPU, RAM, GPU, STORAGE, NETWORK cards
        TopoNode {
            objectName: "topoNodeCpu"
            slotIndex: 0
            nodeKey: "cpu"
            title: "CPU HUB"
            metricText: panel.cpuUsage !== null ? Number(panel.cpuUsage).toFixed(0) + "%" : "—"
            accentColor: panel.cpuAccent
            activity: panel.cpuActivity
            isHub: true
        }

        TopoNode {
            objectName: "topoNodeRam"
            slotIndex: 1
            nodeKey: "ram"
            title: "RAM"
            metricText: panel.ramUsage !== null ? Number(panel.ramUsage).toFixed(0) + "%" : "—"
            accentColor: panel.ramAccent
            activity: panel.ramActivity
        }

        TopoNode {
            objectName: "topoNodeGpu"
            slotIndex: 2
            nodeKey: "gpu"
            title: "GPU"
            metricText: panel.gpuUsage !== null ? Number(panel.gpuUsage).toFixed(0) + "%" : "—"
            accentColor: panel.gpuAccent
            activity: panel.gpuActivity
        }

        TopoNode {
            objectName: "topoNodeStorage"
            slotIndex: 3
            nodeKey: "storage"
            title: "NVMe"
            metricText: panel.hasStorageIo
                ? panel.storageTotalIo.toFixed(1) + " MB/s"
                : (panel.storageUsage !== null ? Number(panel.storageUsage).toFixed(0) + "%" : "—")
            accentColor: panel.storageAccent
            activity: panel.storageActivity
        }

        TopoNode {
            objectName: "topoNodeNetwork"
            slotIndex: 4
            nodeKey: "network"
            title: (panel.topology && panel.topology.netInterface) ? String(panel.topology.netInterface).toUpperCase() : "NET"
            metricText: panel.telemetryAvailable ? panel.netTotalMbps.toFixed(1) + " Mbps" : "—"
            accentColor: panel.netAccent
            activity: panel.netActivity
        }
    }
}

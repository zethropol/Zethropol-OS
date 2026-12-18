import QtQuick
import QtQuick.Controls

Rectangle {
    id: panel
    objectName: "hardwareTopologyPanel"

    property real uiScale: 1.0
    property real cardSize: 180
    property real cardSpacing: 12
    property real cardRadius: 24
    property real cardBorderWidth: 1
    property color cardBackgroundColor: Qt.rgba(10 / 255, 16 / 255, 48 / 255, 0.6)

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

    readonly property string ramLinkText: (panel.topology && panel.topology.ramLink) ? String(panel.topology.ramLink) : "IMC"
    readonly property string gpuLinkText: (panel.topology && panel.topology.gpuLink) ? String(panel.topology.gpuLink) : "PCIe"
    readonly property string nvmeLinkText: (panel.topology && panel.topology.nvmeLink) ? String(panel.topology.nvmeLink) : "PCIe"
    readonly property bool netViaChipset: Boolean(panel.topology && panel.topology.netViaChipset)
    readonly property string netLinkText: {
        var link = (panel.topology && panel.topology.netLink) ? String(panel.topology.netLink) : "ETH"
        return panel.netViaChipset ? ("PCH · " + link) : link
    }

    width: panel.cardSize * 5 + panel.cardSpacing * 4
    height: Math.round(96 * panel.uiScale)
    radius: panel.cardRadius
    color: panel.cardBackgroundColor
    border.width: panel.cardBorderWidth
    border.color: panel.telemetryAvailable ? "#2979FF" : "#1B2766"
    clip: true

    // Subtle holographic top scanline
    Rectangle {
        width: parent.width * 0.6
        height: Math.max(1, Math.round(panel.uiScale))
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Math.max(1, Math.round(2 * panel.uiScale))
        color: "#00E5FF"
        opacity: panel.telemetryAvailable ? 0.45 : 0.15
    }

    // Top micro-header
    Label {
        objectName: "topologyHeaderLabel"
        anchors.top: parent.top
        anchors.topMargin: Math.round(7 * panel.uiScale)
        anchors.left: parent.left
        anchors.leftMargin: Math.round(18 * panel.uiScale)
        text: "HARDWARE TOPOLOGY"
        color: "#80D8FF"
        opacity: 0.85
        font.pixelSize: panel.scaledPx(9, 6)
        font.bold: true
        font.letterSpacing: 1.2 * panel.uiScale
    }

    Label {
        objectName: "topologyStatusLabel"
        anchors.top: parent.top
        anchors.topMargin: Math.round(7 * panel.uiScale)
        anchors.right: parent.right
        anchors.rightMargin: Math.round(18 * panel.uiScale)
        anchors.left: parent.horizontalCenter
        anchors.leftMargin: -Math.round(140 * panel.uiScale)
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideRight
        text: panel.activeDetailText
        color: panel.activeDetailNode !== "" ? "#FFFFFF" : (panel.telemetryAvailable ? "#00E5FF" : "#5C6BC0")
        font.pixelSize: panel.scaledPx(9, 6)
        font.bold: true
        font.letterSpacing: (panel.activeDetailNode !== "" ? 0.3 : 1.0) * panel.uiScale
    }

    // Center horizontal bus container aligned to the 5 cards below
    Item {
        id: busArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: Math.round(22 * panel.uiScale)
        anchors.bottomMargin: Math.round(8 * panel.uiScale)

        readonly property real nodeW: Math.round(96 * panel.uiScale)
        readonly property real nodeH: Math.round(44 * panel.uiScale)
        readonly property real centerY: height / 2

        function slotCenterX(index) {
            return index * (panel.cardSize + panel.cardSpacing) + panel.cardSize / 2
        }

        // Reusable glowing holographic link with animated data pulse
        component BusLink: Item {
            id: linkItem
            property real startX: 0
            property real endX: 0
            property string linkLabel: ""
            property color traceColor: "#2979FF"
            property color pulseColor: "#00E5FF"
            property real activity: 0.2
            property bool active: false

            x: Math.min(startX, endX)
            y: busArea.centerY - Math.round(12 * panel.uiScale)
            width: Math.max(10, Math.abs(endX - startX))
            height: Math.round(24 * panel.uiScale)

            // Base bus trace
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.max(1, Math.round(2 * panel.uiScale))
                color: linkItem.active ? linkItem.traceColor : "#1B2766"
                opacity: linkItem.active ? 0.75 : 0.45
            }

            // Animated holographic data packet
            Rectangle {
                id: pulseDot
                width: Math.max(4, Math.round(10 * panel.uiScale))
                height: Math.max(3, Math.round(4 * panel.uiScale))
                radius: height / 2
                anchors.verticalCenter: parent.verticalCenter
                color: linkItem.pulseColor
                visible: linkItem.active && linkItem.activity > 0.01
                opacity: 0.45 + 0.55 * linkItem.activity

                NumberAnimation on x {
                    from: 0
                    to: Math.max(0, linkItem.width - pulseDot.width)
                    duration: panel.pulseDurationMs(linkItem.activity, 550, 2400)
                    loops: Animation.Infinite
                    running: pulseDot.visible
                }
            }

            // Real physical/logical link label
            Label {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.verticalCenter
                anchors.bottomMargin: Math.round(3 * panel.uiScale)
                text: linkItem.linkLabel
                color: "#80D8FF"
                opacity: linkItem.active ? 0.9 : 0.45
                font.pixelSize: panel.scaledPx(8, 6)
                font.bold: true
            }
        }

        // Reusable hardware node badge
        component TopoNode: Rectangle {
            id: nodeRect
            property int slotIndex: 0
            property string nodeKey: ""
            property string title: ""
            property string metricText: "—"
            property color accentColor: "#00E5FF"
            property bool isHub: false
            readonly property bool isHighlighted: panel.selectedNode === nodeKey || panel.hoveredNode === nodeKey

            x: busArea.slotCenterX(slotIndex) - width / 2
            y: busArea.centerY - height / 2
            width: busArea.nodeW
            height: busArea.nodeH
            radius: Math.round(12 * panel.uiScale)
            color: nodeRect.isHighlighted
                ? Qt.rgba(16 / 255, 32 / 255, 78 / 255, 0.95)
                : Qt.rgba(8 / 255, 14 / 255, 42 / 255, 0.85)
            border.width: Math.max(1, Math.round(((isHub || nodeRect.isHighlighted) ? 1.8 : 1.0) * panel.uiScale))
            border.color: nodeRect.isHighlighted
                ? "#FFFFFF"
                : (panel.telemetryAvailable ? accentColor : "#1B2766")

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
                spacing: Math.max(1, Math.round(2 * panel.uiScale))
                width: parent.width - Math.round(8 * panel.uiScale)

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: nodeRect.title
                    color: nodeRect.accentColor
                    font.pixelSize: panel.scaledPx(10, 6)
                    font.bold: true
                    elide: Text.ElideRight
                }

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: nodeRect.metricText
                    color: "#FFFFFF"
                    font.pixelSize: panel.scaledPx(10, 6)
                    font.bold: true
                    elide: Text.ElideRight
                }
            }
        }

        // Links between consecutive aligned nodes
        BusLink {
            objectName: "topoLinkCpuRam"
            startX: busArea.slotCenterX(0) + busArea.nodeW / 2
            endX: busArea.slotCenterX(1) - busArea.nodeW / 2
            linkLabel: panel.ramLinkText
            traceColor: "#2979FF"
            pulseColor: "#00E5FF"
            activity: panel.ramActivity
            active: panel.telemetryAvailable && panel.ramUsage !== null
        }

        BusLink {
            objectName: "topoLinkCpuGpu"
            startX: busArea.slotCenterX(1) + busArea.nodeW / 2
            endX: busArea.slotCenterX(2) - busArea.nodeW / 2
            linkLabel: panel.gpuLinkText
            traceColor: "#7C4DFF"
            pulseColor: "#00E5FF"
            activity: panel.gpuActivity
            active: panel.telemetryAvailable && panel.gpuUsage !== null
        }

        BusLink {
            objectName: "topoLinkCpuStorage"
            startX: busArea.slotCenterX(2) + busArea.nodeW / 2
            endX: busArea.slotCenterX(3) - busArea.nodeW / 2
            linkLabel: panel.nvmeLinkText
            traceColor: "#2979FF"
            pulseColor: "#00E5FF"
            activity: panel.storageActivity
            active: panel.telemetryAvailable && (panel.hasStorageIo || panel.storageUsage !== null)
        }

        BusLink {
            objectName: "topoLinkCpuNetwork"
            startX: busArea.slotCenterX(3) + busArea.nodeW / 2
            endX: busArea.slotCenterX(4) - busArea.nodeW / 2
            linkLabel: panel.netLinkText
            traceColor: "#2979FF"
            pulseColor: "#00E5FF"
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
            accentColor: "#00E5FF"
            isHub: true
        }

        TopoNode {
            objectName: "topoNodeRam"
            slotIndex: 1
            nodeKey: "ram"
            title: "RAM"
            metricText: panel.ramUsage !== null ? Number(panel.ramUsage).toFixed(0) + "%" : "—"
            accentColor: "#2979FF"
        }

        TopoNode {
            objectName: "topoNodeGpu"
            slotIndex: 2
            nodeKey: "gpu"
            title: "GPU"
            metricText: panel.gpuUsage !== null ? Number(panel.gpuUsage).toFixed(0) + "%" : "—"
            accentColor: "#7C4DFF"
        }

        TopoNode {
            objectName: "topoNodeStorage"
            slotIndex: 3
            nodeKey: "storage"
            title: "NVMe"
            metricText: panel.hasStorageIo
                ? panel.storageTotalIo.toFixed(1) + " MB/s"
                : (panel.storageUsage !== null ? Number(panel.storageUsage).toFixed(0) + "%" : "—")
            accentColor: "#00E5FF"
        }

        TopoNode {
            objectName: "topoNodeNetwork"
            slotIndex: 4
            nodeKey: "network"
            title: (panel.topology && panel.topology.netInterface) ? String(panel.topology.netInterface).toUpperCase() : "NET"
            metricText: panel.telemetryAvailable ? panel.netTotalMbps.toFixed(1) + " Mbps" : "—"
            accentColor: "#00E5FF"
        }
    }
}

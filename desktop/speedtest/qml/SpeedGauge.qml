import QtQuick
import QtQuick.Controls as Controls

Item {
    id: gaugeRoot

    property double valueMbps: 0.0
    property string unitLabel: "Mbps"
    property string phaseLabel: "Hazır"
    property color accentColor: (Window.window ? Window.window.accent : "#38BDF8")
    property double progress: 0.0

    // Dynamic auto-scaling ceiling (never caps measurement; scales visual dial smoothly)
    readonly property double dialMaxMbps: {
        if (valueMbps > 5000) return 10000
        if (valueMbps > 2000) return 5000
        if (valueMbps > 1000) return 2500
        if (valueMbps > 500)  return 1000
        if (valueMbps > 200)  return 500
        return 250
    }
    readonly property double normalizedValue: Math.max(0.0, Math.min(1.0, valueMbps / dialMaxMbps))

    onNormalizedValueChanged: dialCanvas.requestPaint()
    onAccentColorChanged: dialCanvas.requestPaint()
    onWidthChanged: dialCanvas.requestPaint()
    onHeightChanged: dialCanvas.requestPaint()

    Canvas {
        id: dialCanvas
        anchors.fill: parent
        antialiasing: true

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var cx = width / 2
            var cy = height / 2
            var r = Math.max(20, Math.min(width, height) / 2 - 14)
            var startAngle = Math.PI * 0.75
            var totalSweep = Math.PI * 1.5
            var endAngle = startAngle + totalSweep

            // Track arc
            ctx.beginPath()
            ctx.arc(cx, cy, r, startAngle, endAngle, false)
            ctx.lineWidth = 10
            ctx.lineCap = "round"
            ctx.strokeStyle = (Window.window ? Window.window.bgCardAlt : "#101D38")
            ctx.stroke()

            // Active value arc
            if (gaugeRoot.normalizedValue > 0.001) {
                ctx.beginPath()
                ctx.arc(cx, cy, r, startAngle, startAngle + totalSweep * gaugeRoot.normalizedValue, false)
                ctx.lineWidth = 10
                ctx.lineCap = "round"
                ctx.strokeStyle = gaugeRoot.accentColor
                ctx.stroke()
            }
        }
    }

    Column {
        anchors.centerIn: parent
        spacing: 2

        Controls.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: gaugeRoot.valueMbps >= 1000
                  ? (gaugeRoot.valueMbps / 1000.0).toFixed(2)
                  : gaugeRoot.valueMbps.toFixed(1)
            color: (Window.window ? Window.window.textPrimary : "#F1F5F9")
            font.pixelSize: Math.max(26, Math.min(44, gaugeRoot.height * 0.22))
            font.bold: true
        }

        Controls.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: gaugeRoot.valueMbps >= 1000 ? "Gbps" : gaugeRoot.unitLabel
            color: gaugeRoot.accentColor
            font.pixelSize: 13
            font.bold: true
        }

        Controls.Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: gaugeRoot.phaseLabel
            color: (Window.window ? Window.window.textSecondary : "#94A3B8")
            font.pixelSize: 11
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property string title: ""
    property string valueText: "—"
    property string subtitle: ""
    property real progress: 0.0 // 0.0 .. 1.0
    property bool available: true

    implicitWidth: 150
    implicitHeight: 112

    readonly property real clampedProgress: Math.max(0.0, Math.min(1.0, isFinite(progress) ? progress : 0.0))
    readonly property color ringColor: !available
        ? "#334E7A"
        : (clampedProgress >= 0.90 ? "#F87171" : (clampedProgress >= 0.78 ? "#F59E0B" : "#38BDF8"))

    onClampedProgressChanged: gaugeCanvas.requestPaint()
    onAvailableChanged: gaugeCanvas.requestPaint()

    RowLayout {
        anchors.fill: parent
        spacing: 12

        Item {
            Layout.preferredWidth: 74
            Layout.preferredHeight: 74

            Canvas {
                id: gaugeCanvas
                anchors.fill: parent
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const cx = width * 0.5
                    const cy = height * 0.5
                    const r = Math.min(width, height) * 0.40
                    const startAngle = -Math.PI * 0.5

                    // Track ring
                    ctx.strokeStyle = "#172C54"
                    ctx.lineWidth = 6
                    ctx.beginPath()
                    ctx.arc(cx, cy, r, 0, Math.PI * 2)
                    ctx.stroke()

                    // Active value arc
                    if (root.available && root.clampedProgress > 0.001) {
                        ctx.strokeStyle = root.ringColor
                        ctx.lineWidth = 6
                        ctx.lineCap = "round"
                        ctx.beginPath()
                        ctx.arc(cx, cy, r, startAngle, startAngle + Math.PI * 2 * root.clampedProgress)
                        ctx.stroke()
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                text: root.valueText
                color: "#EEF6FF"
                font.pixelSize: 13
                font.bold: true
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Label {
                text: root.title
                color: "#93C5FD"
                font.pixelSize: 12
                font.bold: true
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Label {
                text: root.subtitle
                color: "#94B4D8"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
    }
}

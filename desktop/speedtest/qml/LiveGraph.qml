import QtQuick

Rectangle {
    id: graphRoot

    property var downloadSamples: []
    property var uploadSamples: []

    radius: 10
    color: (Window.window ? Window.window.bgCard : "#0E172A")
    border.width: 1
    border.color: (Window.window ? Window.window.borderSubtle : "#1F3256")
    clip: true

    onDownloadSamplesChanged: graphCanvas.requestPaint()
    onUploadSamplesChanged: graphCanvas.requestPaint()
    onWidthChanged: graphCanvas.requestPaint()
    onHeightChanged: graphCanvas.requestPaint()

    Canvas {
        id: graphCanvas
        anchors { fill: parent; margins: 8 }
        antialiasing: true

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var dl = graphRoot.downloadSamples || []
            var ul = graphRoot.uploadSamples || []
            var maxVal = 50.0
            var i
            for (i = 0; i < dl.length; ++i) {
                if (dl[i] > maxVal) maxVal = dl[i]
            }
            for (i = 0; i < ul.length; ++i) {
                if (ul[i] > maxVal) maxVal = ul[i]
            }
            maxVal *= 1.15

            // Subtle horizontal grid lines
            ctx.strokeStyle = "#16264F"
            ctx.lineWidth = 1
            for (var g = 1; g <= 3; ++g) {
                var gy = height * (g / 4.0)
                ctx.beginPath()
                ctx.moveTo(0, gy)
                ctx.lineTo(width, gy)
                ctx.stroke()
            }

            function drawSeries(arr, colorStr) {
                if (!arr || arr.length < 2) return
                ctx.beginPath()
                ctx.strokeStyle = colorStr
                ctx.lineWidth = 2.2
                for (var k = 0; k < arr.length; ++k) {
                    var x = (k / (arr.length - 1)) * width
                    var y = height - (Math.max(0, arr[k]) / maxVal) * height
                    if (k === 0) ctx.moveTo(x, y)
                    else ctx.lineTo(x, y)
                }
                ctx.stroke()
            }

            drawSeries(dl, (Window.window ? Window.window.accent : "#38BDF8"))
            drawSeries(ul, "#8055D9")
        }
    }
}

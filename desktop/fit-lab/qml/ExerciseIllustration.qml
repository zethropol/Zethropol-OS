import QtQuick

Item {
    id: root
    property string exerciseId: ""
    property color accentColor: "#38BDF8"
    property color figureColor: "#F1F5F9"
    property color mutedColor: "#94A3B8"
    property color surfaceColor: "#101D38"
    property color borderColor: "#253459"
    property bool animated: true
    property real phase: 0.0

    implicitWidth: 88
    implicitHeight: 68

    SequentialAnimation on phase {
        running: root.animated && root.visible
        loops: Animation.Infinite
        NumberAnimation { from: 0.0; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
        NumberAnimation { from: 1.0; to: 0.0; duration: 900; easing.type: Easing.InOutSine }
    }

    onPhaseChanged: canvas.requestPaint()
    onExerciseIdChanged: canvas.requestPaint()
    onAccentColorChanged: canvas.requestPaint()
    onFigureColorChanged: canvas.requestPaint()
    onMutedColorChanged: canvas.requestPaint()
    onSurfaceColorChanged: canvas.requestPaint()

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: root.surfaceColor
        border.width: 1
        border.color: root.borderColor

        Canvas {
            id: canvas
            anchors.fill: parent
            anchors.margins: 4
            antialiasing: true

            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                var w = width
                var h = height
                if (w <= 0 || h <= 0) return

                ctx.save()
                ctx.scale(w / 100.0, h / 75.0)
                ctx.lineCap = "round"
                ctx.lineJoin = "round"

                var fg = root.figureColor.toString()
                var ac = root.accentColor.toString()
                var mu = root.mutedColor.toString()
                var p = root.phase // 0.0 .. 1.0 smooth oscillation
                var s = (p - 0.5) * 2.0 // -1.0 .. +1.0

                function lerp(a, b, t) { return a + (b - a) * t }
                function line(x1, y1, x2, y2, col, lw) {
                    ctx.strokeStyle = col || fg
                    ctx.lineWidth = lw || 3.2
                    ctx.beginPath()
                    ctx.moveTo(x1, y1)
                    ctx.lineTo(x2, y2)
                    ctx.stroke()
                }
                function head(x, y, r, col) {
                    ctx.fillStyle = col || fg
                    ctx.beginPath()
                    ctx.arc(x, y, r || 5.2, 0, Math.PI * 2)
                    ctx.fill()
                }
                function floor(y) {
                    line(8, y, 92, y, mu, 1.4)
                }
                function arrow(x1, y1, x2, y2) {
                    line(x1, y1, x2, y2, ac, 1.9)
                    var ang = Math.atan2(y2 - y1, x2 - x1)
                    var sz = 4.2
                    line(x2, y2, x2 - sz * Math.cos(ang - 0.55), y2 - sz * Math.sin(ang - 0.55), ac, 1.9)
                    line(x2, y2, x2 - sz * Math.cos(ang + 0.55), y2 - sz * Math.sin(ang + 0.55), ac, 1.9)
                }
                function weight(x, y, r) {
                    ctx.fillStyle = ac
                    ctx.beginPath()
                    ctx.arc(x, y, r || 4.0, 0, Math.PI * 2)
                    ctx.fill()
                }

                var id = root.exerciseId
                floor(66)

                if (id === "ex-brisk-walk" || id === "ex-hiking") {
                    var stride = s * 10
                    if (id === "ex-hiking") {
                        line(10, 66, 90, 52, mu, 1.8)
                        line(62 + stride * 0.4, 34, 70 + stride * 0.3, 57, ac, 2.0)
                    }
                    head(50, 16 - Math.abs(s) * 1.5)
                    line(50, 22, 48, 42)
                    line(48, 42, 48 - stride, 54); line(48 - stride, 54, 46 - stride * 1.3, 65)
                    line(48, 42, 48 + stride, 54); line(48 + stride, 54, 50 + stride * 1.2, 65)
                    line(50, 26, 50 + stride * 0.9, 35); line(50 + stride * 0.9, 35, 54 + stride, 41)
                    line(50, 26, 50 - stride * 0.9, 35); line(50 - stride * 0.9, 35, 46 - stride, 41)
                    arrow(72, 22, 86, 22)
                } else if (id === "ex-running" || id === "ex-treadmill") {
                    var rStride = s * 14
                    var bob = Math.abs(s) * 3.0
                    if (id === "ex-treadmill") {
                        line(14, 66, 86, 60, ac, 3.0)
                        line(76, 61, 82, 32, mu, 2.4)
                        line(74, 32, 84, 32, mu, 2.4)
                    }
                    head(54, 15 - bob)
                    line(52, 21 - bob, 46, 39 - bob)
                    line(46, 39 - bob, 46 - rStride, 49 - bob * 0.5); line(46 - rStride, 49 - bob * 0.5, 40 - rStride * 1.2, 62)
                    line(46, 39 - bob, 46 + rStride, 48 - bob * 0.5); line(46 + rStride, 48 - bob * 0.5, 48 + rStride * 0.9, 61)
                    line(51, 25 - bob, 51 + rStride * 0.8, 32 - bob); line(51 + rStride * 0.8, 32 - bob, 56 + rStride * 0.9, 27 - bob)
                    line(51, 25 - bob, 51 - rStride * 0.8, 32 - bob); line(51 - rStride * 0.8, 32 - bob, 45 - rStride * 0.9, 37 - bob)
                    arrow(14, 22, 28, 22)
                } else if (id === "ex-cycling") {
                    var ang = p * Math.PI * 2
                    var px = 48 + Math.cos(ang) * 7
                    var py = 54 + Math.sin(ang) * 7
                    ctx.strokeStyle = mu; ctx.lineWidth = 2.0
                    ctx.beginPath(); ctx.arc(32, 56, 9, 0, Math.PI * 2); ctx.stroke()
                    ctx.beginPath(); ctx.arc(68, 56, 9, 0, Math.PI * 2); ctx.stroke()
                    line(32, 56, 48, 42, mu, 2.0); line(48, 42, 68, 56, mu, 2.0)
                    line(64, 32, 68, 56, mu, 2.0); line(58, 30, 68, 30, ac, 2.2)
                    head(50, 17)
                    line(48, 23, 38, 38)
                    line(48, 25, 60, 31)
                    line(38, 38, (38 + px) * 0.5 + 4, (38 + py) * 0.5 - 3); line((38 + px) * 0.5 + 4, (38 + py) * 0.5 - 3, px, py)
                    weight(px, py, 2.6)
                } else if (id === "ex-rowing") {
                    var pull = lerp(0, 14, p)
                    line(16, 62, 84, 62, mu, 2.4)
                    line(78, 62, 78, 42, mu, 2.4)
                    line(58 - pull, 41, 78, 44, ac, 1.8)
                    head(48 - pull, 23)
                    line(48 - pull, 29, 44 - pull * 0.5, 48)
                    line(44 - pull * 0.5, 48, 58 - pull * 0.3, 47 + pull * 0.3); line(58 - pull * 0.3, 47 + pull * 0.3, 68, 58)
                    line(48 - pull, 34, 58 - pull, 41)
                    arrow(32, 16, 18, 16)
                } else if (id === "ex-elliptical") {
                    var es = s * 8
                    line(22, 64, 78, 64, mu, 2.4)
                    line(68, 64, 72 + es * 0.5, 26, ac, 2.2)
                    line(58, 64, 54 - es * 0.5, 28, mu, 2.0)
                    head(48, 15)
                    line(48, 21, 46, 40)
                    line(46, 40, 44 - es, 53); line(44 - es, 53, 42 - es, 62)
                    line(46, 40, 48 + es, 53); line(48 + es, 53, 50 + es, 62)
                    line(48, 26, 70 + es * 0.5, 32)
                    line(48, 26, 55 - es * 0.4, 34)
                } else if (id === "ex-jump-rope") {
                    var hop = Math.sin(p * Math.PI) * 6.5
                    ctx.strokeStyle = ac; ctx.lineWidth = 1.8
                    ctx.beginPath(); ctx.ellipse(50, 38, 26, lerp(18, 28, p), 0, 0, Math.PI * 2); ctx.stroke()
                    head(50, 16 - hop)
                    line(50, 22 - hop, 50, 40 - hop)
                    line(50, 40 - hop, 46, 57 - hop); line(50, 40 - hop, 54, 57 - hop)
                    line(50, 27 - hop, 36, 36 - hop); line(50, 27 - hop, 64, 36 - hop)
                    arrow(84, 46, 84, 28)
                } else if (id === "ex-swimming") {
                    var sw = s * 8
                    ctx.strokeStyle = ac; ctx.lineWidth = 1.8
                    ctx.beginPath()
                    for (var sx = 10; sx <= 90; sx += 16) {
                        ctx.moveTo(sx, 50); ctx.quadraticCurveTo(sx + 8, 44 + s * 2, sx + 16, 50)
                    }
                    ctx.stroke()
                    head(66, 34)
                    line(60, 36, 36, 40)
                    line(36, 40, 20, 36 + sw * 0.5); line(36, 40, 22, 46 - sw * 0.5)
                    line(56, 36, 74, 28 + sw * 0.8); line(56, 36, 48, 48 - sw * 0.6)
                    arrow(72, 16, 88, 16)
                } else if (id === "ex-jumping-jacks") {
                    var spread = lerp(4, 18, p)
                    var armY = lerp(42, 12, p)
                    var hopY = p * 3.5
                    head(50, 16 - hopY)
                    line(50, 22 - hopY, 50, 42 - hopY)
                    line(50, 26 - hopY, 50 - spread, armY - hopY)
                    line(50, 26 - hopY, 50 + spread, armY - hopY)
                    line(50, 42 - hopY, 50 - spread * 0.8, 64 - hopY)
                    line(50, 42 - hopY, 50 + spread * 0.8, 64 - hopY)
                } else if (id === "ex-high-knees") {
                    var liftL = p > 0.5 ? (p - 0.5) * 2 : 0
                    var liftR = p <= 0.5 ? (0.5 - p) * 2 : 0
                    head(48, 15)
                    line(48, 21, 48, 40)
                    line(48, 40, 48 + liftL * 14, 48 - liftL * 10); line(48 + liftL * 14, 48 - liftL * 10, 48 + liftL * 14, 64 - liftL * 12)
                    line(48, 40, 48 - liftR * 12, 48 - liftR * 10); line(48 - liftR * 12, 48 - liftR * 10, 48 - liftR * 12, 64 - liftR * 12)
                    line(48, 26, 38, 34 - liftL * 6); line(48, 26, 58, 34 - liftR * 6)
                    arrow(76, 48, 76, 30)
                } else if (id === "ex-stair-climber") {
                    var step = p * 6
                    line(20, 66, 40, 66, mu, 2.2); line(40, 66, 40, 56, mu, 2.2)
                    line(40, 56, 60, 56, mu, 2.2); line(60, 56, 60, 46, mu, 2.2)
                    line(60, 46, 82, 46, mu, 2.2)
                    head(46 + step * 0.4, 18 - step)
                    line(46 + step * 0.4, 24 - step, 44 + step * 0.4, 42 - step)
                    line(44 + step * 0.4, 42 - step, 34, 56); line(44 + step * 0.4, 42 - step, 56, 44 - step * 0.5); line(56, 44 - step * 0.5, 56, 55)
                    line(46 + step * 0.4, 28 - step, 58, 30 - step)
                    arrow(72, 34, 82, 24)
                } else if (id === "ex-shadow-boxing") {
                    var punch = lerp(56, 78, p)
                    head(44, 16)
                    line(44, 22, 42, 42)
                    line(42, 42, 34, 64); line(42, 42, 54, 64)
                    line(44, 26, (44 + punch) * 0.5, 28); line((44 + punch) * 0.5, 28, punch, 24)
                    line(44, 26, 38, 32); line(38, 32, 48, 28)
                    weight(punch + 2, 24, 3.6)
                } else if (id === "ex-mountain-climber") {
                    var kneeX = lerp(24, 54, p)
                    var kneeY = lerp(62, 50, p)
                    head(72, 32)
                    line(66, 35, 38, 46)
                    line(64, 36, 64, 65)
                    line(38, 46, 20, 64)
                    line(38, 46, kneeX, kneeY); line(kneeX, kneeY, kneeX - 4, 64)
                    arrow(42, 32, 56, 32)
                } else if (id === "ex-bw-squat" || id === "ex-goblet-squat" || id === "ex-barbell-squat") {
                    var drop = lerp(0, 14, p)
                    var hipX = lerp(50, 40, p)
                    var hipY = lerp(40, 50, p)
                    var kneeX2 = lerp(50, 58, p)
                    var kneeY2 = lerp(53, 52, p)
                    head(52 - drop * 0.1, 14 + drop)
                    line(51 - drop * 0.1, 20 + drop, hipX, hipY)
                    line(hipX, hipY, kneeX2, kneeY2); line(kneeX2, kneeY2, 52, 65)
                    line(hipX, hipY, kneeX2 - 6, kneeY2 + 2); line(kneeX2 - 6, kneeY2 + 2, 44, 65)
                    if (id === "ex-barbell-squat") {
                        line(28, 20 + drop, 74, 20 + drop, ac, 2.6)
                        weight(28, 20 + drop, 4.2); weight(74, 20 + drop, 4.2)
                        line(50, 24 + drop, 60, 20 + drop)
                    } else if (id === "ex-goblet-squat") {
                        line(50, 24 + drop, 60, 29 + drop)
                        weight(63, 29 + drop, 4.2)
                    } else {
                        line(50, 24 + drop, 66, 25 + drop)
                    }
                    arrow(22, 26, 22, 44)
                } else if (id === "ex-leg-press") {
                    var push = lerp(0, 12, p)
                    line(18, 62, 46, 44, mu, 3.0)
                    line(62 + push, 24 - push * 0.4, 78 + push, 44 - push * 0.4, ac, 3.2)
                    head(28, 42)
                    line(32, 46, 46, 52)
                    line(46, 52, 56 + push * 0.5, 42 - push * 0.3); line(56 + push * 0.5, 42 - push * 0.3, 68 + push, 34 - push * 0.4)
                } else if (id === "ex-pushup") {
                    var down = lerp(0, 12, p)
                    head(74, 34 + down)
                    line(68, 38 + down, 26, 56 + down * 0.3)
                    line(66, 40 + down, 62, 52 + down * 0.5); line(62, 52 + down * 0.5, 68, 65)
                    line(26, 56 + down * 0.3, 20, 65)
                    arrow(50, 20, 50, 34)
                } else if (id === "ex-bench-press" || id === "ex-db-floor-press") {
                    var press = lerp(8, 24, p)
                    if (id === "ex-bench-press") {
                        line(22, 54, 78, 54, mu, 3.2)
                        line(30, 54, 30, 66, mu, 2.2); line(70, 54, 70, 66, mu, 2.2)
                    }
                    var by = id === "ex-bench-press" ? 49 : 60
                    head(28, by - 3)
                    line(34, by, 62, by)
                    line(62, by, 72, by + 6); line(72, by + 6, 74, 65)
                    line(44, by, 44, by - press)
                    line(34, by - press, 54, by - press, ac, 2.4)
                    weight(34, by - press, 3.8); weight(54, by - press, 3.8)
                } else if (id === "ex-deadlift" || id === "ex-rdl-db") {
                    var lift = lerp(0, 16, p)
                    head(64 - lift * 0.6, 26 - lift * 0.7)
                    line(58 - lift * 0.5, 30 - lift * 0.6, 40 + lift * 0.4, 42 - lift * 0.1)
                    line(40 + lift * 0.4, 42 - lift * 0.1, 46, 54); line(46, 54, 44, 65)
                    line(56 - lift * 0.4, 32 - lift * 0.6, 54 - lift * 0.3, 58 - lift)
                    if (id === "ex-deadlift") {
                        line(42 - lift * 0.3, 58 - lift, 66 - lift * 0.3, 58 - lift, ac, 2.6)
                        weight(42 - lift * 0.3, 58 - lift, 4.4); weight(66 - lift * 0.3, 58 - lift, 4.4)
                    } else {
                        weight(54 - lift * 0.3, 56 - lift, 4.0)
                    }
                } else if (id === "ex-glute-bridge") {
                    var hipLift = lerp(58, 40, p)
                    head(24, 58)
                    line(30, 60, 52, hipLift)
                    line(52, hipLift, 68, 46 + (hipLift - 40) * 0.3); line(68, 46 + (hipLift - 40) * 0.3, 70, 65)
                    line(34, 60, 54, 64)
                } else if (id === "ex-pullup" || id === "ex-lat-pulldown") {
                    line(24, 14, 76, 14, ac, 3.0)
                    if (id === "ex-pullup") {
                        var up = lerp(12, 0, p)
                        head(50, 20 + up)
                        line(50, 26 + up, 50, 46 + up)
                        line(50, 28 + up, 36, 20 + up * 0.5); line(36, 20 + up * 0.5, 36, 14)
                        line(50, 28 + up, 64, 20 + up * 0.5); line(64, 20 + up * 0.5, 64, 14)
                        line(50, 46 + up, 46, 58 + up * 0.6); line(50, 46 + up, 54, 58 + up * 0.6)
                    } else {
                        var barY = lerp(16, 32, p)
                        line(32, barY, 68, barY, ac, 2.4)
                        head(50, 28)
                        line(50, 34, 50, 50)
                        line(50, 50, 62, 50); line(62, 50, 62, 64)
                        line(50, 36, 36, barY + 4); line(36, barY + 4, 34, barY)
                        line(50, 36, 64, barY + 4); line(64, barY + 4, 66, barY)
                    }
                } else if (id === "ex-band-row") {
                    var rowY = lerp(52, 36, p)
                    head(64, 24)
                    line(58, 28, 40, 42)
                    line(40, 42, 46, 65); line(40, 42, 34, 65)
                    line(56, 30, 50, rowY - 4); line(50, rowY - 4, 56, rowY)
                    weight(56, rowY + 2, 4.0)
                } else if (id === "ex-overhead-press") {
                    var barY2 = lerp(26, 10, p)
                    head(50, 24)
                    line(50, 30, 50, 48)
                    line(50, 48, 44, 65); line(50, 48, 56, 65)
                    line(50, 33, 38, (33 + barY2) * 0.5); line(38, (33 + barY2) * 0.5, 38, barY2)
                    line(50, 33, 62, (33 + barY2) * 0.5); line(62, (33 + barY2) * 0.5, 62, barY2)
                    line(30, barY2, 70, barY2, ac, 2.4)
                    weight(30, barY2, 3.6); weight(70, barY2, 3.6)
                } else if (id === "ex-pike-pushup") {
                    var dip = lerp(0, 10, p)
                    head(64, 42 + dip)
                    line(60, 36 + dip, 48, 24 + dip * 0.4)
                    line(48, 24 + dip * 0.4, 28, 64)
                    line(60, 36 + dip, 70, 64)
                } else if (id === "ex-lunge" || id === "ex-bulgarian-split") {
                    var lDrop = lerp(0, 11, p)
                    if (id === "ex-bulgarian-split") {
                        line(14, 52, 30, 52, mu, 3.0)
                        line(22, 52, 22, 66, mu, 2.2)
                    }
                    head(50, 14 + lDrop)
                    line(50, 20 + lDrop, 50, 39 + lDrop)
                    line(50, 39 + lDrop, 64, 45 + lDrop * 0.5); line(64, 45 + lDrop * 0.5, 64, 65)
                    line(50, 39 + lDrop, 36, 50 + lDrop * 0.8); line(36, 50 + lDrop * 0.8, id === "ex-bulgarian-split" ? 24 : 26, id === "ex-bulgarian-split" ? 51 : 64)
                    line(50, 24 + lDrop, 44, 38 + lDrop); line(50, 24 + lDrop, 56, 38 + lDrop)
                } else if (id === "ex-biceps-curl") {
                    var curlAng = lerp(0.9, -0.9, p)
                    var hx = 48 + Math.cos(curlAng) * 14
                    var hy = 40 + Math.sin(curlAng) * 14
                    head(46, 16)
                    line(46, 22, 46, 44)
                    line(46, 44, 42, 65); line(46, 44, 52, 65)
                    line(46, 27, 48, 40); line(48, 40, hx, hy)
                    weight(hx + 2, hy, 4.0)
                } else if (id === "ex-triceps-ext") {
                    var ext = lerp(0, 14, p)
                    head(46, 20)
                    line(46, 26, 46, 46)
                    line(46, 46, 42, 65); line(46, 46, 52, 65)
                    line(46, 29, 52, 16); line(52, 16, 62 - ext * 0.4, 26 - ext)
                    weight(63 - ext * 0.4, 26 - ext, 4.0)
                } else if (id === "ex-plank") {
                    var breath = Math.sin(p * Math.PI) * 1.6
                    head(74, 42 - breath)
                    line(68, 44 - breath, 24, 56)
                    line(66, 45 - breath, 66, 64); line(66, 64, 74, 64)
                    line(24, 56, 20, 65)
                    line(36, 36, 62, 36, ac, 1.8)
                } else if (id === "ex-deadbug") {
                    var reach = lerp(0, 14, p)
                    head(26, 58)
                    line(32, 60, 62, 60)
                    line(38, 60, 38 - reach, 36 + reach * 0.5)
                    line(62, 60, 62 + reach * 0.6, 44 + reach * 0.6); line(62 + reach * 0.6, 44 + reach * 0.6, 76 + reach * 0.5, 44 + reach * 0.9)
                } else if (id === "ex-box-jump") {
                    var jx = lerp(28, 66, p)
                    var jy = lerp(0, -18, Math.sin(p * Math.PI)) - p * 14
                    ctx.strokeStyle = mu; ctx.lineWidth = 2.4
                    ctx.strokeRect(56, 42, 26, 24)
                    head(jx, 24 + jy)
                    line(jx, 30 + jy, jx - 2, 46 + jy)
                    line(jx - 2, 46 + jy, jx + 4, 54 + jy); line(jx + 4, 54 + jy, jx - 2, 64 + jy)
                    line(jx, 34 + jy, jx + 10, 28 + jy)
                } else if (id === "ex-kb-swing") {
                    var swingAng = lerp(1.1, -0.3, p)
                    var kx = 46 + Math.cos(swingAng) * 24
                    var ky = 30 + Math.sin(swingAng) * 24
                    head(48, 18)
                    line(46, 24, 40, 44)
                    line(40, 44, 36, 65); line(40, 44, 48, 65)
                    line(46, 28, kx, ky)
                    weight(kx, ky, 4.6)
                } else if (id === "ex-burpee") {
                    var bHop = lerp(0, 12, p)
                    head(50, 22 - bHop)
                    line(50, 28 - bHop, 50, 46 - bHop)
                    line(50, 32 - bHop, 38, 18 - bHop); line(50, 32 - bHop, 62, 18 - bHop)
                    line(50, 46 - bHop, 44, 62 - bHop); line(50, 46 - bHop, 56, 62 - bHop)
                } else if (id === "ex-battle-rope") {
                    var wave = s * 14
                    head(30, 20)
                    line(30, 26, 26, 44)
                    line(26, 44, 22, 65); line(26, 44, 34, 65)
                    line(30, 30, 42, 36 + wave * 0.25)
                    ctx.strokeStyle = ac; ctx.lineWidth = 2.4
                    ctx.beginPath()
                    ctx.moveTo(42, 36 + wave * 0.25)
                    ctx.bezierCurveTo(54, 36 - wave, 62, 36 + wave, 74, 36 - wave * 0.7)
                    ctx.bezierCurveTo(80, 36 + wave * 0.5, 86, 36 - wave * 0.3, 92, 38)
                    ctx.stroke()
                } else {
                    var stretch = lerp(0, 10, p)
                    head(52, 20 - stretch * 0.3)
                    line(50, 26 - stretch * 0.3, 44, 44)
                    line(44, 44, 28, 64); line(44, 44, 62, 50); line(62, 50, 62, 65)
                    line(50, 28 - stretch * 0.3, 66 + stretch * 0.5, 20 - stretch)
                    line(50, 28 - stretch * 0.3, 54, 48)
                }

                ctx.restore()
            }
        }
    }
}

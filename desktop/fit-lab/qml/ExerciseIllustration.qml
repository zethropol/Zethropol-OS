import QtQuick

Item {
    id: root
    property string exerciseId: ""
    property color accentColor: "#38BDF8"
    property color figureColor: "#F1F5F9"
    property color mutedColor: "#94A3B8"
    property color surfaceColor: "#101D38"
    property color borderColor: "#253459"

    implicitWidth: 88
    implicitHeight: 68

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

                // Normalize coordinate space to 100 x 75
                ctx.save()
                ctx.scale(w / 100.0, h / 75.0)
                ctx.lineCap = "round"
                ctx.lineJoin = "round"

                var fg = root.figureColor.toString()
                var ac = root.accentColor.toString()
                var mu = root.mutedColor.toString()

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
                    line(x1, y1, x2, y2, ac, 2.0)
                    var ang = Math.atan2(y2 - y1, x2 - x1)
                    var sz = 4.5
                    line(x2, y2, x2 - sz * Math.cos(ang - 0.55), y2 - sz * Math.sin(ang - 0.55), ac, 2.0)
                    line(x2, y2, x2 - sz * Math.cos(ang + 0.55), y2 - sz * Math.sin(ang + 0.55), ac, 2.0)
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
                    if (id === "ex-hiking") {
                        line(10, 66, 90, 52, mu, 1.8)
                        line(64, 34, 72, 57, ac, 2.0) // trekking pole
                    }
                    head(50, 16)
                    line(50, 22, 48, 42)
                    line(48, 42, 38, 54); line(38, 54, 32, 65)
                    line(48, 42, 58, 53); line(58, 53, 62, 64)
                    line(50, 26, 40, 34); line(40, 34, 36, 42)
                    line(50, 26, 59, 34); line(59, 34, 65, 32)
                    arrow(68, 22, 82, 22)
                } else if (id === "ex-running" || id === "ex-treadmill") {
                    if (id === "ex-treadmill") {
                        line(14, 66, 86, 60, ac, 3.0)
                        line(76, 61, 82, 32, mu, 2.4)
                        line(74, 32, 84, 32, mu, 2.4)
                    }
                    head(54, 15)
                    line(52, 21, 46, 39)
                    line(46, 39, 34, 48); line(34, 48, 24, 59)
                    line(46, 39, 59, 46); line(59, 46, 56, 60)
                    line(51, 25, 39, 31); line(39, 31, 34, 38)
                    line(51, 25, 62, 32); line(62, 32, 68, 26)
                    arrow(16, 22, 30, 22)
                } else if (id === "ex-cycling") {
                    ctx.strokeStyle = mu; ctx.lineWidth = 2.0
                    ctx.beginPath(); ctx.arc(32, 56, 9, 0, Math.PI * 2); ctx.stroke()
                    ctx.beginPath(); ctx.arc(68, 56, 9, 0, Math.PI * 2); ctx.stroke()
                    line(32, 56, 48, 42, mu, 2.0); line(48, 42, 68, 56, mu, 2.0)
                    line(64, 32, 68, 56, mu, 2.0); line(58, 30, 68, 30, ac, 2.2)
                    head(50, 17)
                    line(48, 23, 38, 38)
                    line(48, 25, 60, 31)
                    line(38, 38, 50, 46); line(50, 46, 48, 56)
                    line(38, 38, 42, 52)
                } else if (id === "ex-rowing") {
                    line(16, 62, 84, 62, mu, 2.4)
                    line(78, 62, 78, 42, mu, 2.4)
                    line(46, 42, 78, 44, ac, 1.8) // chain
                    head(36, 24)
                    line(38, 30, 44, 48)
                    line(44, 48, 58, 48); line(58, 48, 68, 58)
                    line(40, 35, 52, 42)
                    arrow(32, 18, 18, 18)
                } else if (id === "ex-elliptical") {
                    line(22, 64, 78, 64, mu, 2.4)
                    line(68, 64, 72, 26, ac, 2.2)
                    line(58, 64, 54, 28, mu, 2.0)
                    head(48, 15)
                    line(48, 21, 46, 40)
                    line(46, 40, 36, 54); line(36, 54, 34, 62)
                    line(46, 40, 56, 52); line(56, 52, 60, 62)
                    line(48, 26, 68, 32)
                    line(48, 26, 55, 34)
                } else if (id === "ex-jump-rope") {
                    ctx.strokeStyle = ac; ctx.lineWidth = 1.8
                    ctx.beginPath(); ctx.ellipse(50, 38, 26, 28, 0, 0, Math.PI * 2); ctx.stroke()
                    head(50, 16)
                    line(50, 22, 50, 40)
                    line(50, 40, 46, 56); line(50, 40, 54, 56)
                    line(50, 27, 36, 36); line(50, 27, 64, 36)
                    arrow(84, 46, 84, 28)
                } else if (id === "ex-swimming") {
                    ctx.strokeStyle = ac; ctx.lineWidth = 1.8
                    ctx.beginPath()
                    for (var sx = 10; sx <= 90; sx += 16) {
                        ctx.moveTo(sx, 50); ctx.quadraticCurveTo(sx + 8, 44, sx + 16, 50)
                    }
                    ctx.stroke()
                    head(66, 34)
                    line(60, 36, 36, 40)
                    line(36, 40, 20, 36); line(36, 40, 22, 46)
                    line(56, 36, 76, 26); line(56, 36, 48, 48)
                    arrow(72, 16, 88, 16)
                } else if (id === "ex-jumping-jacks") {
                    head(50, 16)
                    line(50, 22, 50, 42)
                    line(50, 26, 32, 12); line(50, 26, 68, 12)
                    line(50, 42, 36, 64); line(50, 42, 64, 64)
                    arrow(24, 24, 24, 12); arrow(76, 24, 76, 12)
                } else if (id === "ex-high-knees") {
                    head(48, 15)
                    line(48, 21, 48, 40)
                    line(48, 40, 46, 64)
                    line(48, 40, 62, 38); line(62, 38, 62, 52)
                    line(48, 26, 38, 34); line(48, 26, 58, 24)
                    arrow(74, 48, 74, 30)
                } else if (id === "ex-stair-climber") {
                    line(20, 66, 40, 66, mu, 2.2); line(40, 66, 40, 56, mu, 2.2)
                    line(40, 56, 60, 56, mu, 2.2); line(60, 56, 60, 46, mu, 2.2)
                    line(60, 46, 82, 46, mu, 2.2)
                    head(46, 16)
                    line(46, 22, 44, 40)
                    line(44, 40, 34, 56); line(44, 40, 56, 42); line(56, 42, 56, 55)
                    line(46, 26, 58, 30); line(46, 26, 36, 34)
                    arrow(72, 34, 82, 24)
                } else if (id === "ex-shadow-boxing") {
                    head(44, 16)
                    line(44, 22, 42, 42)
                    line(42, 42, 34, 64); line(42, 42, 54, 64)
                    line(44, 26, 54, 28); line(54, 28, 74, 24) // jab
                    line(44, 26, 38, 32); line(38, 32, 48, 28)
                    weight(76, 24, 3.6)
                    arrow(78, 16, 90, 16)
                } else if (id === "ex-mountain-climber") {
                    head(72, 32)
                    line(66, 35, 38, 46)
                    line(64, 36, 64, 65)
                    line(38, 46, 20, 64)
                    line(38, 46, 52, 52); line(52, 52, 48, 64)
                    arrow(42, 34, 56, 34)
                } else if (id === "ex-bw-squat" || id === "ex-goblet-squat" || id === "ex-barbell-squat") {
                    head(52, 22)
                    line(50, 28, 42, 44)
                    line(42, 44, 56, 48); line(56, 48, 52, 65)
                    line(42, 44, 48, 52); line(48, 52, 44, 65)
                    if (id === "ex-barbell-squat") {
                        line(28, 26, 74, 26, ac, 2.6)
                        weight(28, 26, 4.2); weight(74, 26, 4.2)
                        line(50, 30, 60, 26)
                    } else if (id === "ex-goblet-squat") {
                        line(50, 30, 60, 36)
                        weight(63, 36, 4.2)
                    } else {
                        line(50, 30, 66, 32)
                    }
                    arrow(22, 30, 22, 48)
                } else if (id === "ex-leg-press") {
                    line(18, 62, 46, 44, mu, 3.0) // seat
                    line(66, 20, 82, 40, ac, 3.2) // sled
                    head(28, 42)
                    line(32, 46, 46, 52)
                    line(46, 52, 58, 38); line(58, 38, 72, 30)
                    arrow(62, 20, 74, 12)
                } else if (id === "ex-pushup") {
                    head(74, 38)
                    line(68, 42, 26, 58)
                    line(66, 44, 64, 55); line(64, 55, 68, 65)
                    line(26, 58, 20, 65)
                    arrow(50, 24, 50, 38)
                } else if (id === "ex-bench-press" || id === "ex-db-floor-press") {
                    if (id === "ex-bench-press") {
                        line(22, 54, 78, 54, mu, 3.2)
                        line(30, 54, 30, 66, mu, 2.2); line(70, 54, 70, 66, mu, 2.2)
                    }
                    var by = id === "ex-bench-press" ? 49 : 60
                    head(28, by - 3)
                    line(34, by, 62, by)
                    line(62, by, 72, by + 6); line(72, by + 6, 74, 65)
                    line(44, by, 44, by - 22)
                    line(34, by - 22, 54, by - 22, ac, 2.4)
                    weight(34, by - 22, 3.8); weight(54, by - 22, 3.8)
                    arrow(66, by - 12, 66, by - 26)
                } else if (id === "ex-deadlift" || id === "ex-rdl-db") {
                    head(64, 24)
                    line(58, 28, 38, 42)
                    line(38, 42, 46, 54); line(46, 54, 44, 65)
                    line(56, 30, 56, 56)
                    if (id === "ex-deadlift") {
                        line(44, 58, 68, 58, ac, 2.6)
                        weight(44, 58, 4.6); weight(68, 58, 4.6)
                    } else {
                        weight(56, 54, 4.0)
                    }
                    arrow(76, 46, 76, 26)
                } else if (id === "ex-glute-bridge") {
                    head(24, 58)
                    line(30, 60, 52, 42)
                    line(52, 42, 68, 46); line(68, 46, 70, 65)
                    line(34, 60, 54, 64)
                    arrow(52, 36, 52, 20)
                } else if (id === "ex-pullup" || id === "ex-lat-pulldown") {
                    line(24, 14, 76, 14, ac, 3.0)
                    if (id === "ex-pullup") {
                        head(50, 22)
                        line(50, 28, 50, 48)
                        line(50, 30, 36, 22); line(36, 22, 36, 14)
                        line(50, 30, 64, 22); line(64, 22, 64, 14)
                        line(50, 48, 46, 62); line(50, 48, 54, 62)
                        arrow(82, 44, 82, 24)
                    } else {
                        head(50, 28)
                        line(50, 34, 50, 50)
                        line(50, 50, 62, 50); line(62, 50, 62, 64)
                        line(50, 36, 36, 24); line(36, 24, 34, 14)
                        line(50, 36, 64, 24); line(64, 24, 66, 14)
                        arrow(82, 22, 82, 42)
                    }
                } else if (id === "ex-band-row") {
                    head(64, 24)
                    line(58, 28, 40, 42)
                    line(40, 42, 46, 65); line(40, 42, 34, 65)
                    line(56, 30, 48, 40); line(48, 40, 56, 48)
                    weight(56, 50, 4.0)
                    arrow(74, 46, 74, 28)
                } else if (id === "ex-overhead-press") {
                    head(50, 24)
                    line(50, 30, 50, 48)
                    line(50, 48, 44, 65); line(50, 48, 56, 65)
                    line(50, 33, 38, 24); line(38, 24, 38, 12)
                    line(50, 33, 62, 24); line(62, 24, 62, 12)
                    line(30, 12, 70, 12, ac, 2.4)
                    weight(30, 12, 3.6); weight(70, 12, 3.6)
                    arrow(80, 36, 80, 16)
                } else if (id === "ex-pike-pushup") {
                    head(64, 48)
                    line(60, 42, 48, 26)
                    line(48, 26, 28, 64)
                    line(60, 42, 70, 64)
                    arrow(78, 34, 78, 50)
                } else if (id === "ex-lunge" || id === "ex-bulgarian-split") {
                    if (id === "ex-bulgarian-split") {
                        line(14, 52, 30, 52, mu, 3.0)
                        line(22, 52, 22, 66, mu, 2.2)
                    }
                    head(50, 18)
                    line(50, 24, 50, 44)
                    line(50, 44, 64, 48); line(64, 48, 64, 65)
                    line(50, 44, 36, 56); line(36, 56, id === "ex-bulgarian-split" ? 24 : 26, id === "ex-bulgarian-split" ? 51 : 64)
                    line(50, 28, 44, 42); line(50, 28, 56, 42)
                    arrow(78, 28, 78, 46)
                } else if (id === "ex-biceps-curl") {
                    head(46, 16)
                    line(46, 22, 46, 44)
                    line(46, 44, 42, 65); line(46, 44, 52, 65)
                    line(46, 27, 48, 40); line(48, 40, 60, 32)
                    weight(62, 30, 4.0)
                    arrow(68, 44, 68, 26)
                } else if (id === "ex-triceps-ext") {
                    head(46, 20)
                    line(46, 26, 46, 46)
                    line(46, 46, 42, 65); line(46, 46, 52, 65)
                    line(46, 29, 52, 16); line(52, 16, 62, 24)
                    weight(64, 26, 4.0)
                    arrow(72, 30, 72, 14)
                } else if (id === "ex-plank") {
                    head(74, 42)
                    line(68, 44, 24, 56)
                    line(66, 45, 66, 64); line(66, 64, 74, 64)
                    line(24, 56, 20, 65)
                    line(36, 36, 62, 36, ac, 1.8) // alignment line
                } else if (id === "ex-deadbug") {
                    head(26, 58)
                    line(32, 60, 62, 60)
                    line(38, 60, 38, 36) // raised arm
                    line(62, 60, 62, 44); line(62, 44, 76, 44) // tabletop leg
                    line(62, 60, 82, 56) // extended leg
                    arrow(46, 34, 26, 34)
                } else if (id === "ex-box-jump") {
                    ctx.strokeStyle = mu; ctx.lineWidth = 2.4
                    ctx.strokeRect(56, 42, 26, 24)
                    head(36, 18)
                    line(36, 24, 34, 40)
                    line(34, 40, 44, 44); line(44, 44, 36, 54)
                    line(36, 28, 48, 22)
                    arrow(44, 32, 62, 22)
                } else if (id === "ex-kb-swing") {
                    head(48, 18)
                    line(46, 24, 40, 44)
                    line(40, 44, 36, 65); line(40, 44, 48, 65)
                    line(46, 28, 68, 32)
                    weight(72, 32, 4.8)
                    arrow(68, 46, 76, 24)
                } else if (id === "ex-burpee") {
                    head(50, 14)
                    line(50, 20, 50, 38)
                    line(50, 24, 38, 10); line(50, 24, 62, 10)
                    line(50, 38, 44, 54); line(50, 38, 56, 54)
                    arrow(24, 52, 24, 22); arrow(76, 22, 76, 52)
                } else if (id === "ex-battle-rope") {
                    head(30, 20)
                    line(30, 26, 26, 44)
                    line(26, 44, 22, 65); line(26, 44, 34, 65)
                    line(30, 30, 42, 36)
                    ctx.strokeStyle = ac; ctx.lineWidth = 2.4
                    ctx.beginPath()
                    ctx.moveTo(42, 36)
                    ctx.bezierCurveTo(54, 18, 62, 56, 74, 34)
                    ctx.bezierCurveTo(80, 22, 86, 48, 92, 38)
                    ctx.stroke()
                } else {
                    // ex-mobility-flow or fallback: dynamic stretch
                    head(52, 20)
                    line(50, 26, 44, 44)
                    line(44, 44, 28, 64); line(44, 44, 62, 50); line(62, 50, 62, 65)
                    line(50, 28, 68, 14); line(50, 28, 54, 48)
                    arrow(72, 26, 72, 12)
                }

                ctx.restore()
            }
        }
    }
}

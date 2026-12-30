import QtQuick

Rectangle {
    id: radarRoot
    objectName: "airRadarRetroView"
    color: AirRadarTheme.radarBg
    radius: 12
    border.width: 1
    border.color: AirRadarTheme.radarGrid
    clip: true

    property real sweepAngleDeg: 0.0

    readonly property real kmPerDegLat: 111.32
    readonly property real kmPerDegLon: 111.32 * Math.cos(AirRadar.centerLat * Math.PI / 180.0)

    function geoToRadar(lat, lon) {
        const cx = width * 0.5
        const cy = height * 0.5
        const maxR = Math.min(width, height) * 0.43
        const scale = maxR / Math.max(1.0, AirRadar.radiusKm)
        const dxKm = (lon - AirRadar.centerLon) * kmPerDegLon
        const dyKm = (AirRadar.centerLat - lat) * kmPerDegLat
        return { x: cx + dxKm * scale, y: cy + dyKm * scale, cx: cx, cy: cy, maxR: maxR }
    }

    Timer {
        interval: 45
        running: radarRoot.visible
        repeat: true
        onTriggered: {
            radarRoot.sweepAngleDeg = (radarRoot.sweepAngleDeg + 3.0) % 360.0
            radarCanvas.requestPaint()
        }
    }

    Connections {
        target: AirRadar
        function onConfigChanged() { radarCanvas.requestPaint() }
        function onFlightsChanged() { radarCanvas.requestPaint() }
        function onSelectionChanged() { radarCanvas.requestPaint() }
        function onStatusChanged() { radarCanvas.requestPaint() }
    }

    Canvas {
        id: radarCanvas
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.fillStyle = "#031008"
            ctx.fillRect(0, 0, width, height)

            const cx = width * 0.5
            const cy = height * 0.5
            const maxR = Math.min(width, height) * 0.43

            // Concentric range rings with km labels
            ctx.strokeStyle = "#124A24"
            ctx.lineWidth = 1
            ctx.fillStyle = "#2E8B4F"
            ctx.font = "10px monospace"
            for (let r = 1; r <= 4; ++r) {
                const ringR = maxR * (r / 4.0)
                ctx.beginPath()
                ctx.arc(cx, cy, ringR, 0, Math.PI * 2)
                ctx.stroke()
                const kmVal = Math.round(AirRadar.radiusKm * (r / 4.0))
                ctx.fillText(kmVal + " km", cx + 4, cy - ringR + 12)
            }

            // Crosshairs & diagonal spokes
            ctx.strokeStyle = "rgba(18, 74, 36, 0.7)"
            for (let deg = 0; deg < 180; deg += 45) {
                const a = deg * Math.PI / 180.0
                ctx.beginPath()
                ctx.moveTo(cx - Math.cos(a) * maxR, cy - Math.sin(a) * maxR)
                ctx.lineTo(cx + Math.cos(a) * maxR, cy + Math.sin(a) * maxR)
                ctx.stroke()
            }

            // Compass bearing labels
            ctx.fillStyle = "#00FF66"
            ctx.font = "bold 11px monospace"
            ctx.fillText("N 000°", cx - 20, cy - maxR - 8)
            ctx.fillText("S 180°", cx - 20, cy + maxR + 16)
            ctx.fillText("E 090°", cx + maxR + 8, cy + 4)
            ctx.fillText("W 270°", cx - maxR - 48, cy + 4)

            // Phosphor sweep beam + trailing fade wedge
            const rad = (radarRoot.sweepAngleDeg - 90.0) * Math.PI / 180.0
            ctx.fillStyle = "rgba(0, 255, 102, 0.08)"
            ctx.beginPath()
            ctx.moveTo(cx, cy)
            ctx.arc(cx, cy, maxR, rad - 0.35, rad)
            ctx.closePath()
            ctx.fill()

            ctx.strokeStyle = "rgba(0, 255, 102, 0.85)"
            ctx.lineWidth = 2
            ctx.beginPath()
            ctx.moveTo(cx, cy)
            ctx.lineTo(cx + Math.cos(rad) * maxR, cy + Math.sin(rad) * maxR)
            ctx.stroke()

            // Optional geofence perimeter ring
            if (AirRadar.geofenceRadiusKm > 0 && AirRadar.geofenceRadiusKm <= AirRadar.radiusKm) {
                const fenceR = maxR * (AirRadar.geofenceRadiusKm / Math.max(1.0, AirRadar.radiusKm))
                ctx.strokeStyle = "rgba(255, 181, 71, 0.75)"
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.arc(cx, cy, fenceR, 0, Math.PI * 2)
                ctx.stroke()
            }

            // Flight trails & aircraft blips from shared AirRadar model
            const flights = AirRadar.flightsSnapshot
            for (let i = 0; i < flights.length; ++i) {
                const f = flights[i]
                const p = radarRoot.geoToRadar(f.latitude, f.longitude)
                const dist = Math.hypot(p.x - cx, p.y - cy)
                if (dist > maxR + 6) continue

                const selected = (f.rawIcao24 === AirRadar.selectedIcao24)
                const emergency = (f.isEmergency === true)
                const watched = (f.isWatched === true)

                // Trail
                if (f.trail && f.trail.length > 1) {
                    ctx.strokeStyle = emergency ? "rgba(255, 46, 77, 0.9)"
                        : (selected ? "rgba(0, 229, 255, 0.85)"
                            : (watched ? "rgba(255, 213, 79, 0.75)" : "rgba(0, 255, 102, 0.35)"))
                    ctx.lineWidth = (emergency || selected || watched) ? 1.8 : 1.0
                    ctx.beginPath()
                    for (let t = 0; t < f.trail.length; ++t) {
                        const tp = radarRoot.geoToRadar(f.trail[t].lat, f.trail[t].lon)
                        if (t === 0) ctx.moveTo(tp.x, tp.y)
                        else ctx.lineTo(tp.x, tp.y)
                    }
                    ctx.stroke()
                }

                // Emergency double warning ring
                if (emergency) {
                    ctx.strokeStyle = "#FF2E4D"
                    ctx.lineWidth = 2.0
                    ctx.beginPath()
                    ctx.arc(p.x, p.y, 13, 0, Math.PI * 2)
                    ctx.stroke()
                }

                // Target reticle for selected aircraft
                if (selected) {
                    ctx.strokeStyle = "#00E5FF"
                    ctx.lineWidth = 1.5
                    ctx.beginPath()
                    ctx.arc(p.x, p.y, 11, 0, Math.PI * 2)
                    ctx.stroke()
                }

                // Blip + heading vector tick
                ctx.fillStyle = emergency ? "#FF2E4D"
                    : (selected ? "#00E5FF" : (watched ? "#FFD54F" : (AirRadar.dataStale ? "#FFB300" : "#00FF66")))
                ctx.beginPath()
                ctx.arc(p.x, p.y, (emergency || selected || watched) ? 4.8 : 3.2, 0, Math.PI * 2)
                ctx.fill()

                if (f.hasHeading) {
                    const hRad = ((f.headingDeg || 0) - 90.0) * Math.PI / 180.0
                    ctx.strokeStyle = emergency ? "#FF5268" : (selected ? "#00E5FF" : (watched ? "#FFD54F" : "#00FF66"))
                    ctx.lineWidth = 1.2
                    ctx.beginPath()
                    ctx.moveTo(p.x, p.y)
                    ctx.lineTo(p.x + Math.cos(hRad) * 12, p.y + Math.sin(hRad) * 12)
                    ctx.stroke()
                }

                ctx.fillStyle = emergency ? "#FF5268" : (selected ? "#00E5FF" : (watched ? "#FFD54F" : "#66FF99"))
                ctx.font = (emergency || selected || watched) ? "bold 11px monospace" : "10px monospace"
                const label = (emergency ? ("⚠" + f.squawk + " ") : (watched ? "★ " : ""))
                              + (f.callsign !== "Bilinmiyor" ? f.callsign : f.icao24)
                ctx.fillText(label, p.x + 8, p.y - 3)
            }
        }
    }

    // Stale data warning pill on radar
    Rectangle {
        visible: AirRadar.dataStale
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 12
        implicitWidth: staleLbl.implicitWidth + 16
        implicitHeight: 24
        radius: 6
        color: "#CC3A2600"
        border.width: 1
        border.color: AirRadarTheme.statusStale
        Text {
            id: staleLbl
            anchors.centerIn: parent
            text: "BAYAT VERİ • Son: " + AirRadar.lastUpdatedText
            color: AirRadarTheme.statusStale
            font.pixelSize: 10
            font.bold: true
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: function(mouse) {
            const flights = AirRadar.flightsSnapshot
            let bestIcao = ""
            let bestDist = 18.0
            for (let i = 0; i < flights.length; ++i) {
                const p = radarRoot.geoToRadar(flights[i].latitude, flights[i].longitude)
                const d = Math.hypot(p.x - mouse.x, p.y - mouse.y)
                if (d < bestDist) {
                    bestDist = d
                    bestIcao = flights[i].rawIcao24
                }
            }
            if (bestIcao.length > 0) {
                AirRadar.selectAircraft(bestIcao)
            }
        }
    }
}

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    readonly property int cardOpacity: Plasmoid.configuration.cardOpacity !== undefined
        ? Plasmoid.configuration.cardOpacity : 92
    readonly property real effectiveOpacity: Math.max(0.15, Math.min(1.0, cardOpacity / 100.0))

    property var miniBlips: []
    property int aircraftCount: 0
    property int emergencyCount: 0
    property string feedStatus: "Bağlanıyor..."
    property real sweepDeg: 0.0

    function fetchOpenSkyFallback() {
        const xhr = new XMLHttpRequest()
        xhr.open("GET", "https://opensky-network.org/api/states/all?lamin=39.2&lomin=26.5&lamax=42.8&lomax=31.5")
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE) return
            if (xhr.status === 200) {
                try {
                    const data = JSON.parse(xhr.responseText)
                    const states = data.states || []
                    const blips = []
                    let emerg = 0
                    const kmPerDegLat = 111.32
                    const kmPerDegLon = 111.32 * Math.cos(41.0082 * Math.PI / 180.0)
                    for (let i = 0; i < states.length; ++i) {
                        const s = states[i]
                        const lon = s[5], lat = s[6]
                        if (typeof lat !== "number" || typeof lon !== "number") continue
                        const nx = ((lon - 28.9784) * kmPerDegLon) / 200.0
                        const ny = ((41.0082 - lat) * kmPerDegLat) / 200.0
                        if (Math.hypot(nx, ny) > 1.0) continue
                        const sq = (s[14] || "").toString()
                        const isEm = (sq === "7500" || sq === "7600" || sq === "7700")
                        if (isEm) emerg += 1
                        blips.push({ nx: nx, ny: ny, emergency: isEm })
                    }
                    root.miniBlips = blips
                    root.aircraftCount = blips.length
                    root.emergencyCount = emerg
                    root.feedStatus = "Canlı (OpenSky) • İstanbul"
                } catch (e) {
                    root.feedStatus = "Veri ayrıştırma hatası"
                }
            } else {
                root.feedStatus = "Çevrimdışı (" + xhr.status + ")"
            }
        }
        xhr.send()
    }

    function refreshMiniFeed() {
        const xhr = new XMLHttpRequest()
        xhr.open("GET", "https://api.adsb.lol/v2/point/41.0082/28.9784/108")
        xhr.onreadystatechange = function() {
            if (xhr.readyState !== XMLHttpRequest.DONE) return
            if (xhr.status === 200) {
                try {
                    const data = JSON.parse(xhr.responseText)
                    const ac = data.ac || []
                    const blips = []
                    let emerg = 0
                    const kmPerDegLat = 111.32
                    const kmPerDegLon = 111.32 * Math.cos(41.0082 * Math.PI / 180.0)
                    for (let i = 0; i < ac.length; ++i) {
                        const a = ac[i]
                        if (typeof a.lat !== "number" || typeof a.lon !== "number") continue
                        const nx = ((a.lon - 28.9784) * kmPerDegLon) / 200.0
                        const ny = ((41.0082 - a.lat) * kmPerDegLat) / 200.0
                        if (Math.hypot(nx, ny) > 1.0) continue
                        const sq = (a.squawk || "").toString()
                        const isEm = (sq === "7500" || sq === "7600" || sq === "7700")
                        if (isEm) emerg += 1
                        blips.push({ nx: nx, ny: ny, emergency: isEm })
                    }
                    if (blips.length === 0) {
                        root.fetchOpenSkyFallback()
                        return
                    }
                    root.miniBlips = blips
                    root.aircraftCount = blips.length
                    root.emergencyCount = emerg
                    root.feedStatus = "Canlı • İstanbul"
                } catch (e) {
                    root.fetchOpenSkyFallback()
                }
            } else {
                root.fetchOpenSkyFallback()
            }
        }
        xhr.send()
    }

    Component.onCompleted: refreshMiniFeed()

    Timer {
        interval: 45000
        running: true
        repeat: true
        onTriggered: root.refreshMiniFeed()
    }

    Timer {
        interval: 80
        running: true
        repeat: true
        onTriggered: {
            root.sweepDeg = (root.sweepDeg + 4.0) % 360.0
        }
    }

    Plasma5Support.DataSource {
        id: launcher
        engine: "executable"
        connectedSources: []
        onNewData: function(sourceName) { disconnectSource(sourceName) }
    }

    fullRepresentation: Rectangle {
        implicitWidth: 280
        implicitHeight: 168
        Layout.minimumWidth: 230
        Layout.minimumHeight: 145
        radius: 14
        color: Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, root.effectiveOpacity)
        border.width: 1
        border.color: root.emergencyCount > 0
            ? Kirigami.Theme.negativeTextColor
            : Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, Math.max(0.45, root.effectiveOpacity * 0.75))
        clip: true
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowBlur: 0.68
            shadowVerticalOffset: 4
            shadowColor: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.28)
        }

        RowLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 12

            // Live Compact Phosphor Mini Radar
            Canvas {
                id: miniRadarCanvas
                Layout.preferredWidth: 112
                Layout.preferredHeight: 112
                Layout.alignment: Qt.AlignVCenter
                Component.onCompleted: requestPaint()
                Connections {
                    target: root
                    function onSweepDegChanged() { miniRadarCanvas.requestPaint() }
                    function onMiniBlipsChanged() { miniRadarCanvas.requestPaint() }
                }
                onPaint: {
                    const ctx = getContext("2d")
                    if (!ctx) return
                    ctx.reset()
                    const cx = width * 0.5
                    const cy = height * 0.5
                    const r = Math.min(width, height) * 0.46

                    ctx.fillStyle = "#031008"
                    ctx.beginPath()
                    ctx.arc(cx, cy, r, 0, Math.PI * 2)
                    ctx.fill()

                    ctx.strokeStyle = "#14532D"
                    ctx.lineWidth = 1
                    for (let i = 1; i <= 3; ++i) {
                        ctx.beginPath()
                        ctx.arc(cx, cy, r * (i / 3.0), 0, Math.PI * 2)
                        ctx.stroke()
                    }

                    const rad = (root.sweepDeg - 90.0) * Math.PI / 180.0
                    ctx.strokeStyle = "rgba(0, 255, 102, 0.85)"
                    ctx.lineWidth = 1.6
                    ctx.beginPath()
                    ctx.moveTo(cx, cy)
                    ctx.lineTo(cx + Math.cos(rad) * r, cy + Math.sin(rad) * r)
                    ctx.stroke()

                    for (let i = 0; i < root.miniBlips.length; ++i) {
                        const b = root.miniBlips[i]
                        ctx.fillStyle = b.emergency ? "#FF2E4D" : "#00FF66"
                        ctx.beginPath()
                        ctx.arc(cx + b.nx * r, cy + b.ny * r, b.emergency ? 3.2 : 2.0, 0, Math.PI * 2)
                        ctx.fill()
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 6

                Controls.Label {
                    text: "ZETHROPOL AIR RADAR"
                    color: Kirigami.Theme.highlightColor
                    font.pixelSize: 10
                    font.bold: true
                    font.letterSpacing: 1.0
                }

                Controls.Label {
                    text: root.aircraftCount + " Uçak"
                    color: Kirigami.Theme.textColor
                    font.pixelSize: 18
                    font.bold: true
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: root.emergencyCount > 0
                        ? ("⚠ " + root.emergencyCount + " ACİL SQUAWK!")
                        : root.feedStatus
                    color: root.emergencyCount > 0 ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.disabledTextColor
                    font.pixelSize: 10
                    font.bold: root.emergencyCount > 0
                    elide: Text.ElideRight
                }

                Item { Layout.fillHeight: true }

                Controls.Button {
                    text: "Tam Radarı Aç"
                    Layout.fillWidth: true
                    onClicked: launcher.connectSource("zethropol-air-radar")
                }
            }
        }
    }
}

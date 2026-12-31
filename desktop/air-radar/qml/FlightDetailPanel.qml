import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "flightDetailPanel"
    color: "transparent"
    border.width: 0
    radius: 12

    Rectangle {
        id: panelBg
        anchors.fill: parent
        z: -1
        radius: panel.radius
        color: AirRadarTheme.bgSurface
        border.width: 1
        border.color: AirRadarTheme.chromeBorder
    }

    MultiEffect {
        source: panelBg
        anchors.fill: panelBg
        z: -2
        shadowEnabled: true
        shadowColor: AirRadarTheme.neonShadow
        shadowBlur: 0.72
        shadowVerticalOffset: 4
        shadowHorizontalOffset: 0
    }

    readonly property var flight: AirRadar.selectedFlight
    readonly property bool hasSelection: flight && flight.icao24 !== undefined && flight.icao24.length > 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: panel.hasSelection ? panel.flight.callsign : "Uçak Ayrıntıları"
                color: AirRadarTheme.accentCyan
                font.pixelSize: 16
                font.bold: true
                elide: Text.ElideRight
            }
            Button {
                objectName: "watchlistToggle"
                visible: panel.hasSelection
                text: panel.flight.isWatched === true ? "★ İzleniyor" : "☆ İzle"
                onClicked: {
                    const token = (panel.flight.callsign && panel.flight.callsign !== "Bilinmiyor")
                        ? panel.flight.callsign
                        : panel.flight.icao24
                    AirRadar.toggleWatchlist(token)
                }
                background: Rectangle {
                    radius: 6
                    color: panel.flight.isWatched === true ? "#3A2D00" : AirRadarTheme.bgSurfaceElevated
                    border.width: 1
                    border.color: panel.flight.isWatched === true ? "#FFD54F" : AirRadarTheme.chromeBorder
                }
                contentItem: Text {
                    text: parent.text
                    color: panel.flight.isWatched === true ? "#FFD54F" : AirRadarTheme.chromeSilver
                    font.pixelSize: 11
                    font.bold: panel.flight.isWatched === true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
            Button {
                objectName: "followSelectedToggle"
                visible: panel.hasSelection
                text: AirRadar.followSelected ? "Takibi Durdur" : "Uçağı Takip Et"
                onClicked: AirRadar.followSelected = !AirRadar.followSelected
                background: Rectangle {
                    radius: 6
                    color: AirRadar.followSelected ? AirRadarTheme.accentBlue : AirRadarTheme.bgSurfaceElevated
                    border.width: 1
                    border.color: AirRadar.followSelected ? AirRadarTheme.accentCyan : AirRadarTheme.chromeBorder
                }
                contentItem: Text {
                    text: parent.text
                    color: AirRadarTheme.textPrimary
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
            Button {
                visible: panel.hasSelection
                text: "Kapat"
                onClicked: AirRadar.clearSelection()
                background: Rectangle {
                    radius: 6
                    color: AirRadarTheme.bgSurfaceElevated
                    border.width: 1
                    border.color: AirRadarTheme.chromeBorder
                }
                contentItem: Text {
                    text: parent.text
                    color: AirRadarTheme.chromeSilver
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: AirRadarTheme.chromeBorder
        }

        // Real aircraft photo preview (Planespotters.net)
        Rectangle {
            visible: panel.hasSelection && AirRadar.selectedPhotoUrl.length > 0
            Layout.fillWidth: true
            implicitHeight: 132
            radius: 10
            color: AirRadarTheme.bgPrimary
            border.width: 1
            border.color: AirRadarTheme.chromeBorder
            clip: true

            Image {
                anchors.fill: parent
                source: AirRadar.selectedPhotoUrl
                fillMode: Image.PreserveAspectCrop
                smooth: true
                mipmap: true
            }

            Rectangle {
                visible: AirRadar.selectedPhotoCredit.length > 0
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 6
                radius: 6
                color: "#B3070C18"
                implicitHeight: 20
                implicitWidth: creditLbl.implicitWidth + 12
                Text {
                    id: creditLbl
                    anchors.centerIn: parent
                    text: "📷 " + AirRadar.selectedPhotoCredit
                    color: "#CBD5E1"
                    font.pixelSize: 10
                }
            }
        }

        Text {
            visible: !panel.hasSelection
            Layout.fillWidth: true
            text: "Harita veya Retro Radar üzerinden bir uçağa tıklayarak tüm uçuş telemetrisini görüntüleyin.\n\nMerkez: "
                  + AirRadar.centerName + " (" + AirRadar.radiusKm.toFixed(0) + " km / " + AirRadar.radiusNm + " NM)"
            color: AirRadarTheme.textSecondary
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }

        Flickable {
            visible: panel.hasSelection
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: detailCol.implicitHeight
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: detailCol
                width: parent.width
                spacing: 8

                Rectangle {
                    visible: panel.hasSelection && panel.flight.isEmergency === true
                    Layout.fillWidth: true
                    implicitHeight: 38
                    radius: 8
                    color: "#521020"
                    border.width: 1
                    border.color: AirRadarTheme.statusError

                    Text {
                        anchors.centerIn: parent
                        text: "⚠ " + (panel.flight.emergencyLabel || "ACİL DURUM")
                        color: "#FF8A9B"
                        font.pixelSize: 12
                        font.bold: true
                    }
                }

                // Altitude & Ground Speed Profile Mini Chart (from bounded telemetry history)
                Rectangle {
                    objectName: "telemetryProfileChartCard"
                    visible: panel.hasSelection && panel.flight.telemetryProfile && panel.flight.telemetryProfile.length > 0
                    Layout.fillWidth: true
                    implicitHeight: 92
                    radius: 8
                    color: "#091224"
                    border.width: 1
                    border.color: "#1B2E59"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "İrtifa / Hız Profili"
                                color: AirRadarTheme.textSecondary
                                font.pixelSize: 10
                                font.bold: true
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: "■ İrtifa  ■ Hız"
                                color: AirRadarTheme.accentCyan
                                font.pixelSize: 9
                            }
                        }

                        Canvas {
                            id: profileCanvas
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            property var samples: panel.hasSelection && panel.flight.telemetryProfile
                                ? panel.flight.telemetryProfile : []
                            onSamplesChanged: requestPaint()
                            onPaint: {
                                const ctx = getContext("2d")
                                ctx.reset()
                                const pts = samples || []
                                if (pts.length === 0) return

                                ctx.strokeStyle = "rgba(114, 241, 255, 0.14)"
                                ctx.lineWidth = 1
                                for (let g = 1; g <= 2; ++g) {
                                    const gy = height * (g / 3.0)
                                    ctx.beginPath()
                                    ctx.moveTo(0, gy)
                                    ctx.lineTo(width, gy)
                                    ctx.stroke()
                                }

                                let minAlt = 1e9, maxAlt = -1e9
                                let minGs = 1e9, maxGs = -1e9
                                for (let i = 0; i < pts.length; ++i) {
                                    if (pts[i].alt >= 0) {
                                        minAlt = Math.min(minAlt, pts[i].alt)
                                        maxAlt = Math.max(maxAlt, pts[i].alt)
                                    }
                                    if (pts[i].gs >= 0) {
                                        minGs = Math.min(minGs, pts[i].gs)
                                        maxGs = Math.max(maxGs, pts[i].gs)
                                    }
                                }
                                const altSpan = Math.max(1000, maxAlt - minAlt)
                                const gsSpan = Math.max(30, maxGs - minGs)
                                const stepX = pts.length > 1 ? (width - 8) / (pts.length - 1) : 0

                                // Altitude trace (cyan)
                                ctx.strokeStyle = "#00E5FF"
                                ctx.lineWidth = 1.8
                                ctx.beginPath()
                                let started = false
                                for (let i = 0; i < pts.length; ++i) {
                                    if (pts[i].alt < 0) continue
                                    const x = 4 + i * stepX
                                    const y = height - 6 - ((pts[i].alt - minAlt) / altSpan) * (height - 12)
                                    if (!started) { ctx.moveTo(x, y); started = true }
                                    else ctx.lineTo(x, y)
                                }
                                if (started) ctx.stroke()

                                // Ground speed trace (phosphor green)
                                ctx.strokeStyle = "#20D6A0"
                                ctx.lineWidth = 1.5
                                ctx.beginPath()
                                started = false
                                for (let i = 0; i < pts.length; ++i) {
                                    if (pts[i].gs < 0) continue
                                    const x = 4 + i * stepX
                                    const y = height - 6 - ((pts[i].gs - minGs) / gsSpan) * (height - 12)
                                    if (!started) { ctx.moveTo(x, y); started = true }
                                    else ctx.lineTo(x, y)
                                }
                                if (started) ctx.stroke()
                            }
                        }
                    }
                }

                Repeater {
                    model: panel.hasSelection ? [
                        { label: "Çağrı Kodu", value: panel.flight.callsign },
                        { label: "ICAO24", value: panel.flight.icao24 },
                        { label: "Squawk", value: panel.flight.squawk || "Bilinmiyor" },
                        { label: "Uçak Modeli", value: panel.flight.aircraftModel },
                        { label: "Havayolu / Operatör", value: panel.flight.operatorName },
                        { label: "İrtifa", value: panel.flight.altitudeText },
                        { label: "Yer Hızı", value: panel.flight.groundSpeedText },
                        { label: "Yön (Heading)", value: panel.flight.headingText },
                        { label: "Dikey Hız", value: panel.flight.verticalRateText },
                        { label: "Enlem / Boylam", value: panel.flight.coordsText },
                        { label: "Son Veri Zamanı", value: panel.flight.lastSeenText },
                        { label: "Uçuş İzi Noktası", value: panel.flight.trailCount + " nokta" },
                        { label: "Veri Kaynağı", value: AirRadar.providerName },
                        { label: "Veri Güncelliği", value: AirRadar.dataStale ? ("Bayat (" + AirRadar.lastUpdatedText + ")") : ("Canlı (" + AirRadar.lastUpdatedText + ")") }
                    ] : []

                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 42
                        radius: 8
                        color: AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: "#1B2E59"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            Text {
                                text: modelData.label
                                color: AirRadarTheme.textSecondary
                                font.pixelSize: 11
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: modelData.value
                                color: AirRadarTheme.textPrimary
                                font.pixelSize: 12
                                font.bold: true
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: !panel.hasSelection }
    }
}

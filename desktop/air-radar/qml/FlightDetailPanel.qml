import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    objectName: "flightDetailPanel"
    color: AirRadarTheme.bgSurface
    border.width: 1
    border.color: AirRadarTheme.chromeBorder
    radius: 12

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

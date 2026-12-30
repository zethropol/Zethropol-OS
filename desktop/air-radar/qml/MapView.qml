import QtQuick
import QtQuick.Controls
import QtLocation
import QtPositioning

Rectangle {
    id: mapRoot
    objectName: "airRadarMapView"
    color: AirRadarTheme.bgPrimary
    radius: 12
    border.width: 1
    border.color: AirRadarTheme.chromeBorder
    clip: true

    property int reloadEpoch: 0
    property string mapErrorText: ""
    property string lastMapProviderId: ""
    property string lastEffectiveTileHost: ""
    property int lastTileCacheMaxMb: 0

    Component.onCompleted: {
        lastMapProviderId = AirRadar.mapProviderId
        lastEffectiveTileHost = AirRadar.effectiveTileHostUrl
        lastTileCacheMaxMb = AirRadar.tileCacheMaxMb
    }

    readonly property bool isOfflineMode: AirRadar.mapProviderId === "offline-vector"
    readonly property string activeTileHostUrl: AirRadar.effectiveTileHostUrl
    readonly property bool usingCustomMap: mapLoader.item !== null
                                           && !isOfflineMode
                                           && mapLoader.item.activeMapType !== undefined
                                           && mapLoader.item.activeMapType.style === MapType.CustomMap
    readonly property string activeMapTypeName: (mapLoader.item && mapLoader.item.activeMapType)
                                                ? mapLoader.item.activeMapType.name
                                                : ""

    function activeTileHost() {
        return AirRadar.effectiveTileHostUrl || "https://tile.openstreetmap.org/"
    }

    function retryMapLoad() {
        mapErrorText = ""
        reloadEpoch += 1
        mapLoader.active = false
        mapLoader.active = true
    }

    Connections {
        target: AirRadar
        function onConfigChanged() {
            if (mapRoot.lastMapProviderId !== AirRadar.mapProviderId
                || mapRoot.lastEffectiveTileHost !== AirRadar.effectiveTileHostUrl
                || mapRoot.lastTileCacheMaxMb !== AirRadar.tileCacheMaxMb) {
                mapRoot.lastMapProviderId = AirRadar.mapProviderId
                mapRoot.lastEffectiveTileHost = AirRadar.effectiveTileHostUrl
                mapRoot.lastTileCacheMaxMb = AirRadar.tileCacheMaxMb
                mapRoot.retryMapLoad()
            } else if (mapLoader.item && mapLoader.item.mapReady) {
                mapLoader.item.center = QtPositioning.coordinate(AirRadar.centerLat, AirRadar.centerLon)
                mapLoader.item.zoomLevel = AirRadar.radiusKm >= 400 ? 5.6 : (AirRadar.radiusKm >= 250 ? 6.8 : 7.8)
            }
        }
        function onFlightsChanged() {
            if (AirRadar.followSelected && mapLoader.item && mapLoader.item.mapReady) {
                const sel = AirRadar.selectedFlight
                if (sel && sel.latitude !== undefined && sel.longitude !== undefined) {
                    mapLoader.item.center = QtPositioning.coordinate(sel.latitude, sel.longitude)
                }
            }
        }
        function onSelectionChanged() {
            if (AirRadar.followSelected && mapLoader.item && mapLoader.item.mapReady) {
                const sel = AirRadar.selectedFlight
                if (sel && sel.latitude !== undefined && sel.longitude !== undefined) {
                    mapLoader.item.center = QtPositioning.coordinate(sel.latitude, sel.longitude)
                }
            }
        }
    }

    Loader {
        id: mapLoader
        anchors.fill: parent
        active: true
        sourceComponent: geoMapComponent
    }

    Component {
        id: geoMapComponent

        Map {
            id: geoMap
            objectName: "qtLocationGeoMap"
            anchors.fill: parent
            center: QtPositioning.coordinate(AirRadar.centerLat, AirRadar.centerLon)
            zoomLevel: 7.4
            minimumZoomLevel: 4.0
            maximumZoomLevel: 15.0
            copyrightsVisible: true

            plugin: Plugin {
                name: mapRoot.isOfflineMode ? "itemsoverlay" : "osm"
                PluginParameter {
                    name: "osm.mapping.providersrepository.disabled"
                    value: true
                }
                PluginParameter {
                    name: "osm.mapping.custom.host"
                    value: mapRoot.activeTileHost()
                }
                PluginParameter {
                    name: "osm.mapping.custom.mapcopyright"
                    value: "© OpenStreetMap"
                }
                PluginParameter {
                    name: "osm.mapping.custom.datacopyright"
                    value: "© OpenStreetMap contributors"
                }
                PluginParameter {
                    name: "osm.mapping.cache.disk.size"
                    value: AirRadar.tileCacheMaxMb * 1024 * 1024
                }
                PluginParameter {
                    name: "osm.mapping.cache.directory"
                    value: AirRadar.tileCacheDir
                }
                PluginParameter {
                    name: "osm.useragent"
                    value: "ZethropolAirRadar/0.2.0 (+https://github.com/zethropol/Zethropol-OS)"
                }
            }

            function selectCustomMapType() {
                if (mapRoot.isOfflineMode) {
                    return
                }
                for (let i = 0; i < supportedMapTypes.length; ++i) {
                    if (supportedMapTypes[i].style === MapType.CustomMap) {
                        if (activeMapType !== supportedMapTypes[i]) {
                            activeMapType = supportedMapTypes[i]
                        }
                        mapRoot.mapErrorText = ""
                        return
                    }
                }
                if (supportedMapTypes.length > 0) {
                    mapRoot.mapErrorText = "Özel harita katmanı (CustomMap) bulunamadı."
                }
            }

            Component.onCompleted: selectCustomMapType()
            onSupportedMapTypesChanged: selectCustomMapType()

            onErrorChanged: {
                if (error !== Map.NoError) {
                    mapRoot.mapErrorText = errorString.length > 0
                        ? errorString
                        : "Harita katmanı yüklenemedi."
                } else {
                    mapRoot.mapErrorText = ""
                }
            }

            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                rotationScale: 1 / 120
                property: "zoomLevel"
            }

            DragHandler {
                target: null
                onTranslationChanged: function(delta) {
                    geoMap.pan(-delta.x, -delta.y)
                }
            }

            // Offline vector layer: Turkey coastline/boundary + major ATS air corridors
            MapPolygon {
                visible: mapRoot.isOfflineMode
                color: "#102042"
                border.width: 2
                border.color: "#5900E5FF"
                path: {
                    const pts = []
                    const coast = AirRadar.turkeyCoastline
                    for (let i = 0; i < coast.length; ++i) {
                        pts.push(QtPositioning.coordinate(coast[i].lat, coast[i].lon))
                    }
                    return pts
                }
            }

            MapItemView {
                model: AirRadar.turkeyAirCorridors
                delegate: MapPolyline {
                    required property var modelData
                    visible: mapRoot.isOfflineMode
                    line.width: 1.2
                    line.color: "#4D72F1FF"
                    path: [
                        QtPositioning.coordinate(modelData.fromLat, modelData.fromLon),
                        QtPositioning.coordinate(modelData.toLat, modelData.toLon)
                    ]
                }
            }

            // 200 km outer tracking circle
            MapCircle {
                center: QtPositioning.coordinate(AirRadar.centerLat, AirRadar.centerLon)
                radius: AirRadar.radiusKm * 1000.0
                color: "transparent"
                border.width: 2
                border.color: "#7300E5FF"
            }

            // 100 km inner reference circle
            MapCircle {
                center: QtPositioning.coordinate(AirRadar.centerLat, AirRadar.centerLon)
                radius: AirRadar.radiusKm * 500.0
                color: "transparent"
                border.width: 1
                border.color: "#4D8055D9"
            }

            // Optional geofence alert perimeter
            MapCircle {
                visible: AirRadar.geofenceRadiusKm > 0
                center: QtPositioning.coordinate(AirRadar.centerLat, AirRadar.centerLon)
                radius: Math.max(1000.0, AirRadar.geofenceRadiusKm * 1000.0)
                color: "#14FFB547"
                border.width: 2
                border.color: "#CCFFB547"
            }

            // Airport markers (IST, SAW, ISL)
            MapItemView {
                model: AirRadar.airports
                delegate: MapQuickItem {
                    required property var modelData
                    coordinate: QtPositioning.coordinate(modelData.latitude, modelData.longitude)
                    anchorPoint.x: 5
                    anchorPoint.y: 5
                    sourceItem: Row {
                        spacing: 4
                        Rectangle {
                            width: 10; height: 10; radius: 5
                            color: AirRadarTheme.accentViolet
                            border.width: 1
                            border.color: AirRadarTheme.chromeSilver
                        }
                        Text {
                            text: modelData.iata
                            color: AirRadarTheme.chromeSilver
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }
                }
            }

            // Flight trails
            MapItemView {
                model: AirRadar.flightsSnapshot
                delegate: MapPolyline {
                    required property var modelData
                    line.width: modelData.rawIcao24 === AirRadar.selectedIcao24 ? 2.5 : 1.4
                    line.color: modelData.rawIcao24 === AirRadar.selectedIcao24 ? "#CC00E5FF" : "#732979FF"
                    path: {
                        const pts = []
                        if (modelData.trail) {
                            for (let i = 0; i < modelData.trail.length; ++i) {
                                pts.push(QtPositioning.coordinate(modelData.trail[i].lat, modelData.trail[i].lon))
                            }
                        }
                        return pts
                    }
                }
            }

            // Directional aircraft markers
            MapItemView {
                model: AirRadar.flightsSnapshot
                delegate: MapQuickItem {
                    required property var modelData
                    readonly property bool isSelected: modelData.rawIcao24 === AirRadar.selectedIcao24
                    readonly property bool isEmergency: modelData.isEmergency === true
                    readonly property bool isWatched: modelData.isWatched === true
                    coordinate: QtPositioning.coordinate(modelData.latitude, modelData.longitude)
                    anchorPoint.x: 10
                    anchorPoint.y: 10
                    z: isEmergency ? 30 : (isSelected ? 20 : (isWatched ? 15 : 10))
                    sourceItem: Item {
                        width: (isEmergency || isWatched) ? 136 : 96
                        height: 24

                        Canvas {
                            id: planeIcon
                            width: 20
                            height: 20
                            rotation: modelData.headingDeg || 0
                            Behavior on rotation {
                                RotationAnimation { duration: 400; direction: RotationAnimation.Shortest }
                            }
                            onPaint: {
                                const ctx = getContext("2d")
                                ctx.reset()
                                ctx.fillStyle = isEmergency ? "#FF2E4D"
                                    : (isSelected ? "#00E5FF" : (isWatched ? "#FFD54F" : "#ECF4FF"))
                                ctx.strokeStyle = isEmergency ? "#FFFFFF"
                                    : (isSelected ? "#FFFFFF" : (isWatched ? "#FFB300" : "#2979FF"))
                                ctx.lineWidth = (isEmergency || isWatched) ? 1.8 : 1.4
                                ctx.beginPath()
                                ctx.moveTo(10, 2)
                                ctx.lineTo(16, 17)
                                ctx.lineTo(10, 13)
                                ctx.lineTo(4, 17)
                                ctx.closePath()
                                ctx.fill()
                                ctx.stroke()
                            }
                            Connections {
                                target: AirRadar
                                function onSelectionChanged() { planeIcon.requestPaint() }
                                function onWatchlistChanged() { planeIcon.requestPaint() }
                            }
                        }

                        Text {
                            x: 22; y: 3
                            text: (isEmergency ? ("⚠ " + modelData.squawk + " ") : (isWatched ? "★ " : ""))
                                  + (modelData.callsign !== "Bilinmiyor" ? modelData.callsign : modelData.icao24)
                            color: isEmergency ? "#FF5268"
                                : (isSelected ? AirRadarTheme.accentCyan : (isWatched ? "#FFD54F" : AirRadarTheme.textPrimary))
                            font.pixelSize: 10
                            font.bold: isEmergency || isSelected || isWatched
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: AirRadar.selectAircraft(modelData.rawIcao24)
                        }
                    }
                }
            }
        }
    }

    // Error overlay with retry button
    Rectangle {
        objectName: "mapErrorBanner"
        visible: mapRoot.mapErrorText.length > 0
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 12
        implicitHeight: 42
        radius: 8
        color: "#E61B0A14"
        border.width: 1
        border.color: AirRadarTheme.statusError

        Row {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            spacing: 10

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "Harita Hatası: " + mapRoot.mapErrorText
                color: AirRadarTheme.textPrimary
                font.pixelSize: 12
            }

            Button {
                objectName: "mapRetryButton"
                anchors.verticalCenter: parent.verticalCenter
                text: "Yeniden Dene"
                onClicked: mapRoot.retryMapLoad()
                background: Rectangle {
                    radius: 6
                    color: AirRadarTheme.bgSurfaceElevated
                    border.width: 1
                    border.color: AirRadarTheme.accentCyan
                }
                contentItem: Text {
                    text: parent.text
                    color: AirRadarTheme.accentCyan
                    font.pixelSize: 11
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    // Zoom & recenter controls
    Row {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 12
        spacing: 6

        Button {
            text: "+"
            implicitWidth: 32; implicitHeight: 32
            onClicked: if (mapLoader.item) mapLoader.item.zoomLevel = Math.min(15.0, mapLoader.item.zoomLevel + 1.0)
            background: Rectangle { radius: 6; color: AirRadarTheme.bgSurfaceElevated; border.width: 1; border.color: AirRadarTheme.chromeBorder }
            contentItem: Text { text: parent.text; color: AirRadarTheme.accentCyan; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            text: "−"
            implicitWidth: 32; implicitHeight: 32
            onClicked: if (mapLoader.item) mapLoader.item.zoomLevel = Math.max(4.0, mapLoader.item.zoomLevel - 1.0)
            background: Rectangle { radius: 6; color: AirRadarTheme.bgSurfaceElevated; border.width: 1; border.color: AirRadarTheme.chromeBorder }
            contentItem: Text { text: parent.text; color: AirRadarTheme.accentCyan; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        Button {
            text: "Merkez"
            implicitHeight: 32
            onClicked: {
                if (mapLoader.item) {
                    mapLoader.item.center = QtPositioning.coordinate(AirRadar.centerLat, AirRadar.centerLon)
                    mapLoader.item.zoomLevel = 7.4
                }
            }
            background: Rectangle { radius: 6; color: AirRadarTheme.bgSurfaceElevated; border.width: 1; border.color: AirRadarTheme.chromeBorder }
            contentItem: Text { text: parent.text; color: AirRadarTheme.chromeSilver; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
    }

    // Map provider attribution badge
    Rectangle {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 12
        implicitWidth: provLbl.implicitWidth + 16
        implicitHeight: 24
        radius: 6
        color: "#CC0B132B"
        border.width: 1
        border.color: AirRadarTheme.chromeBorder
        Text {
            id: provLbl
            anchors.centerIn: parent
            text: "Harita: " + AirRadar.mapProviderId + " • © OpenStreetMap contributors • " + AirRadar.filteredAircraftCount + "/" + AirRadar.aircraftCount + " uçak"
            color: AirRadarTheme.textSecondary
            font.pixelSize: 10
        }
    }
}

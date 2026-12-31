import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: win
    visible: true
    width: 1240
    height: 780
    minimumWidth: 860
    minimumHeight: 560
    title: "Zethropol Air Radar v0.2.0"
    color: AirRadarTheme.bgPrimary

    FileDialog {
        id: exportCsvDialog
        title: "Aktif Uçuşları CSV Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CSV (*.csv)"]
        onAccepted: AirRadar.exportFlightsCsv(selectedFile)
    }

    FileDialog {
        id: exportGeoJsonDialog
        title: "Aktif Uçuşları ve İzi GeoJSON Olarak Dışa Aktar"
        fileMode: FileDialog.SaveFile
        nameFilters: ["GeoJSON (*.geojson *.json)"]
        onAccepted: AirRadar.exportFlightsGeoJson(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        // Top Orbit Chrome HUD Bar with Neon Drop-Shadow
        Item {
            Layout.fillWidth: true
            implicitHeight: 58

            Rectangle {
                id: topHudBg
                anchors.fill: parent
                radius: 12
                color: AirRadarTheme.bgSurface
                border.width: 1
                border.color: AirRadarTheme.chromeBorder
            }

            MultiEffect {
                source: topHudBg
                anchors.fill: topHudBg
                z: -1
                shadowEnabled: true
                shadowColor: AirRadarTheme.neonShadow
                shadowBlur: 0.75
                shadowVerticalOffset: 4
                shadowHorizontalOffset: 0
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                Image {
                    objectName: "airRadarHeaderLogo"
                    source: "qrc:/air-radar/data/zethropol-air-radar.png"
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }

                ColumnLayout {
                    spacing: 2
                    Text {
                        text: "ZETHROPOL AIR RADAR"
                        color: AirRadarTheme.accentCyan
                        font.pixelSize: 15
                        font.bold: true
                        font.letterSpacing: 1.2
                    }
                    Text {
                        text: AirRadar.statusMessage
                        color: AirRadar.dataStale ? AirRadarTheme.statusStale : AirRadarTheme.textSecondary
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.maximumWidth: 460
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    text: AirRadarTheme.amberMode ? "❄ Navy" : "🌙 Amber"
                    onClicked: AirRadarTheme.amberMode = !AirRadarTheme.amberMode
                    background: Rectangle { radius: 8; color: AirRadarTheme.bgSurfaceElevated; border.width: 1; border.color: AirRadarTheme.accentCyan }
                    contentItem: Text { text: parent.text; color: AirRadarTheme.accentSoftCyan; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "CSV"
                    onClicked: exportCsvDialog.open()
                    background: Rectangle { radius: 8; color: AirRadarTheme.bgSurfaceElevated; border.width: 1; border.color: AirRadarTheme.chromeBorder }
                    contentItem: Text { text: parent.text; color: AirRadarTheme.accentSoftCyan; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                Button {
                    text: "GeoJSON"
                    onClicked: exportGeoJsonDialog.open()
                    background: Rectangle { radius: 8; color: AirRadarTheme.bgSurfaceElevated; border.width: 1; border.color: AirRadarTheme.chromeBorder }
                    contentItem: Text { text: parent.text; color: AirRadarTheme.accentSoftCyan; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                }

                // Emergency Squawk alert button (visible only when 7500/7600/7700 detected)
                Button {
                    objectName: "emergencyAlertPill"
                    visible: AirRadar.emergencyAircraftCount > 0
                    text: "⚠ " + AirRadar.emergencyAircraftCount + " ACİL"
                    onClicked: AirRadar.selectFirstEmergency()
                    background: Rectangle {
                        radius: 14
                        color: "#5A1020"
                        border.width: 1
                        border.color: AirRadarTheme.statusError
                    }
                    contentItem: Text {
                        text: parent.text
                        color: "#FF8A9B"
                        font.pixelSize: 11
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                // Active data source badge (highlights automatic failover in amber)
                Rectangle {
                    objectName: "providerSourcePill"
                    implicitWidth: sourcePillText.implicitWidth + 16
                    implicitHeight: 28
                    radius: 14
                    color: AirRadar.failoverActive ? "#3A2600" : AirRadarTheme.bgSurfaceElevated
                    border.width: 1
                    border.color: AirRadar.failoverActive ? AirRadarTheme.statusStale : AirRadarTheme.chromeBorder

                    Text {
                        id: sourcePillText
                        anchors.centerIn: parent
                        text: (AirRadar.failoverActive ? "YEDEK: " : "KAYNAK: ") + AirRadar.providerName
                        color: AirRadar.failoverActive ? AirRadarTheme.statusStale : AirRadarTheme.accentCyan
                        font.pixelSize: 10
                        font.bold: true
                    }
                }

                // Live / Delayed / Stale / Paused / Error status pill
                Rectangle {
                    objectName: "liveStatusPill"
                    implicitWidth: statusPillRow.implicitWidth + 18
                    implicitHeight: 28
                    radius: 14
                    color: AirRadarTheme.bgSurfaceElevated
                    border.width: 1
                    border.color: AirRadar.connectionState === "error" || AirRadar.connectionState === "rate-limited"
                        ? AirRadarTheme.statusError
                        : (AirRadar.freshnessState === "live"
                            ? AirRadarTheme.statusLive
                            : (AirRadar.freshnessState === "delayed" || AirRadar.freshnessState === "stale"
                                ? AirRadarTheme.statusStale
                                : AirRadarTheme.chromeBorder))

                    Row {
                        id: statusPillRow
                        anchors.centerIn: parent
                        spacing: 6

                        Rectangle {
                            width: 8; height: 8; radius: 4
                            anchors.verticalCenter: parent.verticalCenter
                            color: AirRadar.connectionState === "error" || AirRadar.connectionState === "rate-limited"
                                ? AirRadarTheme.statusError
                                : (AirRadar.freshnessState === "live"
                                    ? AirRadarTheme.statusLive
                                    : (AirRadar.freshnessState === "delayed" || AirRadar.freshnessState === "stale"
                                        ? AirRadarTheme.statusStale
                                        : AirRadarTheme.textSecondary))
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: (AirRadar.paused ? "DURAKLATILDI"
                                   : AirRadar.connectionState === "rate-limited" ? "HIZ SINIRI (429)"
                                   : AirRadar.connectionState === "error" ? "BAĞLANTI HATASI"
                                   : AirRadar.freshnessState === "live" ? "CANLI"
                                   : AirRadar.freshnessState === "delayed" ? "GECİKMELİ"
                                   : AirRadar.freshnessState === "stale" ? "ESKİ VERİ"
                                   : "BEKLENİYOR")
                                  + " • " + AirRadar.lastUpdatedText
                            color: AirRadarTheme.textPrimary
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }
                }

                // View mode switcher: Map <-> Retro Radar (shares exact same AirRadar model)
                RowLayout {
                    spacing: 6
                    Button {
                        objectName: "mapModeButton"
                        text: "Harita"
                        onClicked: AirRadar.viewMode = "map"
                        background: Rectangle {
                            radius: 8
                            color: AirRadar.viewMode === "map" ? AirRadarTheme.accentBlue : AirRadarTheme.bgSurfaceElevated
                            border.width: 1
                            border.color: AirRadar.viewMode === "map" ? AirRadarTheme.accentCyan : AirRadarTheme.chromeBorder
                        }
                        contentItem: Text {
                            text: parent.text
                            color: AirRadarTheme.textPrimary
                            font.pixelSize: 12
                            font.bold: AirRadar.viewMode === "map"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }

                    Button {
                        objectName: "radarModeButton"
                        text: "Retro Radar"
                        onClicked: AirRadar.viewMode = "radar"
                        background: Rectangle {
                            radius: 8
                            color: AirRadar.viewMode === "radar" ? "#0B3D1D" : AirRadarTheme.bgSurfaceElevated
                            border.width: 1
                            border.color: AirRadar.viewMode === "radar" ? AirRadarTheme.radarPhosphor : AirRadarTheme.chromeBorder
                        }
                        contentItem: Text {
                            text: parent.text
                            color: AirRadar.viewMode === "radar" ? AirRadarTheme.radarPhosphor : AirRadarTheme.textPrimary
                            font.pixelSize: 12
                            font.bold: AirRadar.viewMode === "radar"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }

                Button {
                    objectName: "pauseResumeButton"
                    text: AirRadar.paused ? "Devam Et" : "Duraklat"
                    onClicked: AirRadar.togglePaused()
                    background: Rectangle {
                        radius: 8
                        color: AirRadar.paused ? "#3A2600" : AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: AirRadar.paused ? AirRadarTheme.statusStale : AirRadarTheme.chromeBorder
                    }
                    contentItem: Text {
                        text: parent.text
                        color: AirRadar.paused ? AirRadarTheme.statusStale : AirRadarTheme.chromeSilver
                        font.pixelSize: 12
                        font.bold: AirRadar.paused
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    objectName: "refreshButton"
                    text: AirRadar.loading ? "Yükleniyor..." : "Yenile"
                    enabled: !AirRadar.loading && !AirRadar.paused
                    onClicked: AirRadar.refreshNow()
                    background: Rectangle {
                        radius: 8
                        color: AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: AirRadarTheme.accentCyan
                    }
                    contentItem: Text {
                        text: parent.text
                        color: AirRadarTheme.accentCyan
                        font.pixelSize: 12
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
        }

        // Search, Filter & Map Provider Bar (responsive wrapping Flow, zero overflow)
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: filterFlow.implicitHeight + 16
            radius: 10
            color: AirRadarTheme.bgSurface
            border.width: 1
            border.color: AirRadarTheme.chromeBorder

            Flow {
                id: filterFlow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                TextField {
                    id: searchInput
                    objectName: "flightSearchInput"
                    width: 180
                    placeholderText: "Çağrı kodu / ICAO24 ara..."
                    color: AirRadarTheme.textPrimary
                    placeholderTextColor: AirRadarTheme.textSecondary
                    text: AirRadar.searchQuery
                    onTextChanged: AirRadar.searchQuery = text
                    background: Rectangle {
                        radius: 6
                        color: AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: searchInput.activeFocus ? AirRadarTheme.accentCyan : AirRadarTheme.chromeBorder
                    }
                }

                TextField {
                    id: modelInput
                    objectName: "modelFilterInput"
                    width: 135
                    placeholderText: "Model (örn. A321)"
                    color: AirRadarTheme.textPrimary
                    placeholderTextColor: AirRadarTheme.textSecondary
                    text: AirRadar.modelFilter
                    onTextChanged: AirRadar.modelFilter = text
                    background: Rectangle {
                        radius: 6
                        color: AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: modelInput.activeFocus ? AirRadarTheme.accentCyan : AirRadarTheme.chromeBorder
                    }
                }

                ComboBox {
                    id: altCombo
                    objectName: "minAltCombo"
                    width: 145
                    model: ["Tüm İrtifalar", "≥ 10.000 ft", "≥ 25.000 ft", "≥ 35.000 ft"]
                    onCurrentIndexChanged: {
                        const thresholds = [0, 10000, 25000, 35000]
                        AirRadar.minAltitudeFt = thresholds[currentIndex] || 0
                    }
                }

                Button {
                    objectName: "watchlistOnlyButton"
                    text: "★ (" + AirRadar.watchedActiveCount + ")"
                    onClicked: AirRadar.watchlistOnly = !AirRadar.watchlistOnly
                    background: Rectangle {
                        radius: 6
                        color: AirRadar.watchlistOnly ? "#3A2D00" : AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: AirRadar.watchlistOnly ? "#FFD54F" : AirRadarTheme.chromeBorder
                    }
                    contentItem: Text {
                        text: parent.text
                        color: AirRadar.watchlistOnly ? "#FFD54F" : AirRadarTheme.chromeSilver
                        font.pixelSize: 11
                        font.bold: AirRadar.watchlistOnly
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Button {
                    objectName: "clearFiltersButton"
                    text: "Temizle"
                    onClicked: {
                        searchInput.text = ""
                        modelInput.text = ""
                        altCombo.currentIndex = 0
                        AirRadar.clearFilters()
                    }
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

                Text {
                    text: "Bölge:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                    height: 32
                    verticalAlignment: Text.AlignVCenter
                }

                ComboBox {
                    id: regionCombo
                    objectName: "regionSelectorCombo"
                    width: 140
                    model: AirRadar.regions
                    function syncToActiveRegion() {
                        const idx = AirRadar.regions.indexOf(AirRadar.selectedRegion)
                        if (idx >= 0 && currentIndex !== idx) {
                            currentIndex = idx
                        }
                    }
                    Component.onCompleted: syncToActiveRegion()
                    Connections {
                        target: AirRadar
                        function onConfigChanged() { regionCombo.syncToActiveRegion() }
                    }
                    onActivated: AirRadar.selectedRegion = currentText
                }

                Text {
                    text: "Şehir:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                    height: 32
                    verticalAlignment: Text.AlignVCenter
                }

                ComboBox {
                    id: cityCombo
                    objectName: "citySelectorCombo"
                    width: 155
                    model: AirRadar.regionCities
                    textRole: "name"
                    function syncToActiveCity() {
                        const list = AirRadar.regionCities
                        for (let i = 0; i < list.length; ++i) {
                            if (list[i].name === AirRadar.centerName) {
                                currentIndex = i
                                return
                            }
                        }
                    }
                    Component.onCompleted: syncToActiveCity()
                    Connections {
                        target: AirRadar
                        function onConfigChanged() { cityCombo.syncToActiveCity() }
                    }
                    onActivated: function(index) {
                        const item = AirRadar.regionCities[index]
                        if (item && item.name) {
                            AirRadar.selectCity(item.name)
                        }
                    }
                }

                Text {
                    text: "Çit:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                }

                ComboBox {
                    id: geofenceCombo
                    objectName: "geofenceCombo"
                    Layout.preferredWidth: 96
                    model: [
                        { km: 0, label: "Kapalı" },
                        { km: 25, label: "25 km" },
                        { km: 50, label: "50 km" },
                        { km: 100, label: "100 km" }
                    ]
                    textRole: "label"
                    function syncToActiveFence() {
                        for (let i = 0; i < model.length; ++i) {
                            if (Math.abs(model[i].km - AirRadar.geofenceRadiusKm) < 1.0) {
                                if (currentIndex !== i) currentIndex = i
                                return
                            }
                        }
                    }
                    Component.onCompleted: syncToActiveFence()
                    Connections {
                        target: AirRadar
                        function onConfigChanged() { geofenceCombo.syncToActiveFence() }
                    }
                    onActivated: function(index) {
                        if (model[index]) {
                            AirRadar.geofenceRadiusKm = model[index].km
                        }
                    }
                }

                Button {
                    objectName: "alertsToggleButton"
                    text: AirRadar.alertsEnabled ? "Uyarı: Açık" : "Uyarı: Kapalı"
                    onClicked: AirRadar.alertsEnabled = !AirRadar.alertsEnabled
                    background: Rectangle {
                        radius: 6
                        color: AirRadar.alertsEnabled ? "#113328" : AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: AirRadar.alertsEnabled ? AirRadarTheme.statusLive : AirRadarTheme.chromeBorder
                    }
                    contentItem: Text {
                        text: parent.text
                        color: AirRadar.alertsEnabled ? AirRadarTheme.statusLive : AirRadarTheme.textSecondary
                        font.pixelSize: 10
                        font.bold: AirRadar.alertsEnabled
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                Text {
                    text: "Kaynak:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                }

                ComboBox {
                    id: flightProviderCombo
                    objectName: "flightProviderCombo"
                    Layout.preferredWidth: 145
                    model: [
                        { id: "auto", label: "Otomatik (Yedekli)" },
                        { id: "adsb-lol", label: "ADSB.lol" },
                        { id: "opensky", label: "OpenSky Network" },
                        { id: "dump1090-local", label: "Yerel (dump1090)" }
                    ]
                    textRole: "label"
                    function syncToActiveMode() {
                        for (let i = 0; i < model.length; ++i) {
                            if (model[i].id === AirRadar.flightProviderMode) {
                                if (currentIndex !== i) currentIndex = i
                                return
                            }
                        }
                    }
                    Component.onCompleted: syncToActiveMode()
                    Connections {
                        target: AirRadar
                        function onConfigChanged() { flightProviderCombo.syncToActiveMode() }
                    }
                    onActivated: function(index) {
                        if (model[index] && model[index].id) {
                            AirRadar.flightProviderMode = model[index].id
                        }
                    }
                }

                Text {
                    text: "Harita:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                }

                ComboBox {
                    id: providerCombo
                    objectName: "mapProviderCombo"
                    Layout.preferredWidth: 140
                    model: ["osm-standard", "offline-vector", "custom-tile"]
                    Component.onCompleted: {
                        const idx = model.indexOf(AirRadar.mapProviderId)
                        if (idx >= 0) currentIndex = idx
                    }
                    onActivated: AirRadar.mapProviderId = currentText
                }
            }
        }

        // Optional Custom Tile Host & Disk Cache Bar (shown only when custom-tile is selected)
        Rectangle {
            objectName: "customTileConfigBar"
            visible: AirRadar.mapProviderId === "custom-tile"
            Layout.fillWidth: true
            implicitHeight: 40
            radius: 8
            color: AirRadarTheme.bgSurface
            border.width: 1
            border.color: AirRadarTheme.chromeBorder

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Text {
                    text: "Özel Karo URL:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                }

                TextField {
                    id: customTileInput
                    objectName: "customTileHostInput"
                    Layout.fillWidth: true
                    placeholderText: "https://tile.openstreetmap.org/"
                    color: AirRadarTheme.textPrimary
                    placeholderTextColor: AirRadarTheme.textSecondary
                    text: AirRadar.customTileHostUrl
                    onEditingFinished: AirRadar.customTileHostUrl = text
                    background: Rectangle {
                        radius: 6
                        color: AirRadarTheme.bgSurfaceElevated
                        border.width: 1
                        border.color: customTileInput.activeFocus ? AirRadarTheme.accentCyan : AirRadarTheme.chromeBorder
                    }
                }

                Button {
                    text: "Uygula"
                    onClicked: AirRadar.customTileHostUrl = customTileInput.text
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

                Text {
                    text: "Önbellek:"
                    color: AirRadarTheme.textSecondary
                    font.pixelSize: 11
                }

                ComboBox {
                    objectName: "tileCacheCombo"
                    Layout.preferredWidth: 96
                    model: [
                        { mb: 0, label: "Kapalı" },
                        { mb: 64, label: "64 MB" },
                        { mb: 256, label: "256 MB" }
                    ]
                    textRole: "label"
                    Component.onCompleted: {
                        for (let i = 0; i < model.length; ++i) {
                            if (model[i].mb === AirRadar.tileCacheMaxMb) {
                                currentIndex = i
                                break
                            }
                        }
                    }
                    onActivated: function(index) {
                        if (model[index]) AirRadar.tileCacheMaxMb = model[index].mb
                    }
                }

                Button {
                    objectName: "clearTileCacheButton"
                    text: "Temizle"
                    onClicked: AirRadar.clearTileCache()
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
        }

        // Main Workspace: Map/Radar + Flight Detail Panel
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                MapView {
                    anchors.fill: parent
                    visible: AirRadar.viewMode === "map"
                }

                RetroRadarView {
                    anchors.fill: parent
                    visible: AirRadar.viewMode === "radar"
                }
            }

            FlightDetailPanel {
                Layout.preferredWidth: 320
                Layout.fillHeight: true
            }
        }
    }
}

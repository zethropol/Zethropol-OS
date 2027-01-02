import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Effects
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.zethropol.weather 1.0

Item {
    id: fullRoot

    required property var weatherClient
    property bool isDesktopCard: false
    property real surfaceOpacity: 0.88
    property int forecastDays: 5
    property real selectedHourlyUtcMs: 0
    readonly property var weatherInsights: (weatherClient && weatherClient.insights) ? weatherClient.insights : ({})

    signal selectForecastDaysRequested(int days)
    signal refreshRequested()

    readonly property real clampedOpacity: Math.max(0.15, Math.min(1.0, Number.isFinite(surfaceOpacity) ? surfaceOpacity : 0.88))
    readonly property bool lowOpacityContrastGuard: clampedOpacity < 0.55
    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor
    readonly property color textOutlineColor: Qt.rgba(themeBgBase.r, themeBgBase.g, themeBgBase.b, lowOpacityContrastGuard ? 0.92 : 0.42)
    readonly property int textOutlineStyle: lowOpacityContrastGuard ? Text.Outline : Text.Normal
    readonly property string mood: weatherClient ? weatherClient.themeMood : "cloudy"

    function blendColor(c1, c2, t) {
        var k = Math.max(0, Math.min(1, t))
        return Qt.rgba(
            c1.r + (c2.r - c1.r) * k,
            c1.g + (c2.g - c1.g) * k,
            c1.b + (c2.b - c1.b) * k,
            1.0
        )
    }

    // Orbit Chrome - Neon Navy thermal color ramp:
    // < 5°C: Glacial Cyan (#00E5FF) -> 5..16°C: Neon Blue (#2979FF)
    // 16..26°C: Cyber Violet (#7C4DFF) / Amber (#FFB300) -> > 26°C: Crimson (#FF1744)
    function thermalColor(tempC) {
        var t = Number(tempC)
        if (!Number.isFinite(t))
            return Qt.color("#00E5FF")
        var cIce = Qt.color("#B8D8FF")
        var cCyan = Qt.color("#00E5FF")
        var cBlue = Qt.color("#2979FF")
        var cViolet = Qt.color("#7C4DFF")
        var cAmber = Qt.color("#FFB300")
        var cCrimson = Qt.color("#FF1744")
        if (t <= 0)
            return cIce
        if (t < 5)
            return blendColor(cIce, cCyan, t / 5)
        if (t < 16)
            return blendColor(cCyan, cBlue, (t - 5) / 11)
        if (t < 22)
            return blendColor(cBlue, cViolet, (t - 16) / 6)
        if (t < 28)
            return blendColor(cViolet, cAmber, (t - 22) / 6)
        return blendColor(cAmber, cCrimson, Math.min(1, (t - 28) / 10))
    }

    readonly property color currentThermalAccent: (weatherClient && weatherClient.hasData)
        ? fullRoot.thermalColor(weatherClient.temperatureC)
        : Qt.color("#00E5FF")
    readonly property int heroOrbitalDurationMs: {
        switch (mood) {
        case "storm": return 950
        case "rain": return 1350
        case "snow": return 1700
        default: return 2200
        }
    }

    readonly property color moodTopColor: Qt.rgba(
        fullRoot.themeAccent.r,
        fullRoot.themeAccent.g,
        fullRoot.themeAccent.b,
        Math.min(0.22, clampedOpacity * 0.20)
    )

    readonly property real weeklyMinTemp: {
        var list = weatherClient ? weatherClient.visibleDailyForecast : []
        if (!list || list.length === 0) return 0
        var mn = 999
        for (var i = 0; i < list.length; ++i) {
            var v = Number(list[i].tempMinC)
            if (Number.isFinite(v) && v < mn) mn = v
        }
        return mn === 999 ? 0 : mn
    }

    readonly property real weeklyMaxTemp: {
        var list = weatherClient ? weatherClient.visibleDailyForecast : []
        if (!list || list.length === 0) return 30
        var mx = -999
        for (var i = 0; i < list.length; ++i) {
            var v = Number(list[i].tempMaxC)
            if (Number.isFinite(v) && v > mx) mx = v
        }
        return mx === -999 ? 30 : Math.max(mx, weeklyMinTemp + 1)
    }

    // Deterministic, overflow-free sizing based on the selected 3 / 5 / 7 day row count.
    readonly property int dayRowCount: (forecastDays === 3 || forecastDays === 7) ? forecastDays : 5
    readonly property real dayRowHeight: 38
    readonly property real dayRowSpacing: 5
    readonly property real columnSpacing: 12
    readonly property real cardPadding: 32
    // header 30 + hero 64 + metrics 46 + 24h strip 100 + range selector 26 + status bar 34 + 6 column gaps
    readonly property real fixedSectionsHeight: 30 + 64 + 46 + 100 + 26 + 34 + 6 * columnSpacing
    readonly property real dailyBlockHeight: dayRowCount * dayRowHeight + (dayRowCount - 1) * dayRowSpacing
    readonly property real cardMinimumHeight: cardPadding + fixedSectionsHeight + dailyBlockHeight
    readonly property real measuredContentHeight: contentColumn.implicitHeight + cardPadding
    readonly property real cardPreferredHeight: Math.max(cardMinimumHeight, measuredContentHeight)
    readonly property real cardMinimumWidth: 340
    readonly property real cardPreferredWidth: 396

    implicitWidth: cardPreferredWidth
    implicitHeight: cardPreferredHeight
    Layout.minimumWidth: cardMinimumWidth
    Layout.minimumHeight: cardMinimumHeight
    Layout.preferredWidth: cardPreferredWidth
    Layout.preferredHeight: cardPreferredHeight

    // Main Kirigami.Theme-aware Surface (inset by 6px so shadow/border never overflows bounds)
    Rectangle {
        id: glassCard
        objectName: "weatherGlassCard"
        anchors.fill: parent
        anchors.margins: 6
        radius: 18
        color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, fullRoot.clampedOpacity)
        border.width: 1
        border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, fullRoot.lowOpacityContrastGuard ? 0.85 : 0.45)
        clip: true

        // Dynamic atmospheric gradient wash
        Rectangle {
            anchors.fill: parent
            radius: glassCard.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: fullRoot.moodTopColor }
                GradientStop { position: 0.45; color: Qt.rgba(fullRoot.themeBgSurface.r, fullRoot.themeBgSurface.g, fullRoot.themeBgSurface.b, fullRoot.clampedOpacity * 0.28) }
                GradientStop { position: 1.0; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, fullRoot.clampedOpacity * 0.55) }
            }
        }

        // Holographic HUD Grid + Orbit Chrome Corner Brackets
        Canvas {
            id: weatherHudBackdrop
            anchors.fill: parent
            visible: false
            opacity: 0.0

            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            Connections {
                target: fullRoot
                function onCurrentThermalAccentChanged() { weatherHudBackdrop.requestPaint() }
            }

            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)

                // Fine neon navy telemetry grid
                var step = 22
                ctx.strokeStyle = "rgba(41, 121, 255, 0.09)"
                ctx.lineWidth = 1
                ctx.beginPath()
                for (var gx = step; gx < width; gx += step) {
                    ctx.moveTo(gx, 0)
                    ctx.lineTo(gx, height)
                }
                for (var gy = step; gy < height; gy += step) {
                    ctx.moveTo(0, gy)
                    ctx.lineTo(width, gy)
                }
                ctx.stroke()

                // Orbit Chrome corner HUD brackets
                var pad = 8
                var arm = 14
                ctx.strokeStyle = fullRoot.currentThermalAccent.toString()
                ctx.globalAlpha = 0.7
                ctx.lineWidth = 1.5
                ctx.beginPath()
                ctx.moveTo(pad, pad + arm); ctx.lineTo(pad, pad); ctx.lineTo(pad + arm, pad)
                ctx.moveTo(width - pad - arm, pad); ctx.lineTo(width - pad, pad); ctx.lineTo(width - pad, pad + arm)
                ctx.moveTo(pad, height - pad - arm); ctx.lineTo(pad, height - pad); ctx.lineTo(pad + arm, height - pad)
                ctx.moveTo(width - pad - arm, height - pad); ctx.lineTo(width - pad, height - pad); ctx.lineTo(width - pad, height - pad - arm)
                ctx.stroke()
            }
        }

        // Subtle sweeping atmospheric scanline
        Rectangle {
            id: weatherScanline
            width: 56
            height: parent.height
            y: 0
            opacity: 0.08
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: fullRoot.currentThermalAccent }
                GradientStop { position: 1.0; color: "transparent" }
            }

            NumberAnimation on x {
                from: -weatherScanline.width
                to: glassCard.width
                duration: 5200
                loops: Animation.Infinite
                running: fullRoot.visible
            }
        }

        // Top Orbit Chrome specular scanline
        Rectangle {
            width: parent.width * 0.62
            height: 2
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 1
            radius: 1
            opacity: 0.8
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.25; color: "#2979FF" }
                GradientStop { position: 0.5; color: "#E6F4FF" }
                GradientStop { position: 0.75; color: fullRoot.currentThermalAccent }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }


        Flickable {
            anchors.fill: parent
            anchors.margins: 16
            contentWidth: width
            contentHeight: contentColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: contentColumn
                width: parent.width
                spacing: 12

                // 1. Header: Location + Offline/Source Pill + Refresh Button
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Rectangle {
                                id: weatherLiveLed
                                width: 7
                                height: 7
                                radius: 3.5
                                color: (fullRoot.weatherClient && fullRoot.weatherClient.offlineCache)
                                    ? "#FFD740"
                                    : fullRoot.currentThermalAccent

                                SequentialAnimation on opacity {
                                    running: fullRoot.visible
                                    loops: Animation.Infinite
                                    NumberAnimation { from: 0.35; to: 1.0; duration: 850; easing.type: Easing.InOutSine }
                                    NumberAnimation { from: 1.0; to: 0.35; duration: 850; easing.type: Easing.InOutSine }
                                }
                            }

                            Controls.Label {
                                objectName: "locationNameLabel"
                                Layout.fillWidth: true
                                text: fullRoot.weatherClient ? fullRoot.weatherClient.locationName : "İstanbul"
                                color: "#FFFFFF"
                                font.pixelSize: 18
                                font.bold: true
                                elide: Text.ElideRight
                                style: fullRoot.textOutlineStyle
                                styleColor: fullRoot.textOutlineColor
                            }
                        }

                        Controls.Label {
                            objectName: "locationAdminLabel"
                            Layout.fillWidth: true
                            text: fullRoot.weatherClient ? fullRoot.weatherClient.locationAdmin : "İstanbul, Türkiye"
                            color: fullRoot.themeTextMuted
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            style: fullRoot.textOutlineStyle
                            styleColor: fullRoot.textOutlineColor
                        }
                    }

                    // Offline cache or live data source badge
                    Rectangle {
                        objectName: "statusSourceBadge"
                        visible: Boolean(fullRoot.weatherClient && (fullRoot.weatherClient.offlineCache || fullRoot.weatherClient.hasData))
                        radius: 8
                        implicitHeight: 22
                        implicitWidth: badgeLbl.implicitWidth + 14
                        color: (fullRoot.weatherClient && fullRoot.weatherClient.offlineCache)
                            ? Qt.rgba(255 / 255, 215 / 255, 64 / 255, 0.22)
                            : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.18)
                        border.width: 1
                        border.color: (fullRoot.weatherClient && fullRoot.weatherClient.offlineCache)
                            ? Qt.rgba(255 / 255, 215 / 255, 64 / 255, 0.55)
                            : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.42)

                        Controls.Label {
                            id: badgeLbl
                            objectName: "statusSourceLabel"
                            anchors.centerIn: parent
                            text: (fullRoot.weatherClient && fullRoot.weatherClient.offlineCache)
                                ? fullRoot.weatherClient.offlineBadgeText
                                : (fullRoot.weatherClient ? fullRoot.weatherClient.sourceLabel : "Open-Meteo")
                            color: (fullRoot.weatherClient && fullRoot.weatherClient.offlineCache)
                                ? "#FFD740"
                                : fullRoot.themeAccent
                            font.pixelSize: 10
                            font.bold: true
                        }
                    }

                    // Refresh button (Kirigami.Theme surface)
                    Rectangle {
                        objectName: "refreshButton"
                        width: 30
                        height: 30
                        radius: 9
                        color: refreshMouse.containsMouse
                            ? Qt.lighter(fullRoot.themeBgSurface, 1.18)
                            : fullRoot.themeBgSurface
                        border.width: 1
                        border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.50)

                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: 16
                            height: 16
                            source: "view-refresh"
                            isMask: true
                            color: fullRoot.themeTextMain
                            RotationAnimator on rotation {
                                from: 0
                                to: 360
                                duration: 900
                                loops: Animation.Infinite
                                running: fullRoot.visible && (fullRoot.weatherClient ? fullRoot.weatherClient.loading : false)
                            }
                        }

                        MouseArea {
                            id: refreshMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: fullRoot.refreshRequested()
                        }
                    }
                }

                // Expanded Sky Fullscreen Window (lazy-loaded on demand; pauses inline canvas while open)
                Loader {
                    id: skyFullscreenLoader
                    active: false
                    sourceComponent: Component {
                        SkyFullscreenWindow {
                            weatherClient: fullRoot.weatherClient
                            visible: true
                            onClosing: skyFullscreenLoader.active = false
                        }
                    }
                }

                // 2. Unified Live Natural Sky + Current Weather Hero Card
                Rectangle {
                    id: unifiedSkyHero
                    objectName: "unifiedSkyHeroCard"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 176
                    radius: 14
                    color: fullRoot.themeBgBase
                    border.width: 1
                    border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)
                    clip: true

                    SkyCanvasItem {
                        id: skyHeroCanvas
                        objectName: "skyCanvasItem"
                        anchors.fill: parent
                        weatherClient: fullRoot.weatherClient
                        latitude: (fullRoot.weatherClient && Number.isFinite(fullRoot.weatherClient.latitude)) ? fullRoot.weatherClient.latitude : 41.0082
                        longitude: (fullRoot.weatherClient && Number.isFinite(fullRoot.weatherClient.longitude)) ? fullRoot.weatherClient.longitude : 28.9784
                        active: fullRoot.visible && !skyFullscreenLoader.active
                        quality: "balanced"

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: function(mouse) {
                                skyHeroCanvas.selectAt(mouse.x, mouse.y)
                            }
                        }
                    }

                    // Subtle theme-tinted readability scrim for daytime/night contrast
                    Rectangle {
                        anchors.fill: parent
                        gradient: Gradient {
                            GradientStop { position: 0.0; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.50) }
                            GradientStop { position: 0.5; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.22) }
                            GradientStop { position: 1.0; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.72) }
                        }
                    }

                    ColumnLayout {
                        anchors { fill: parent; margins: 10 }
                        spacing: 4

                        // Top Sky Phase + Provenance + Expand
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Controls.Label {
                                text: skyHeroCanvas.skyPhaseLabel + " • " + skyHeroCanvas.currentTimeLabel
                                color: fullRoot.themeTextMain
                                font.pixelSize: 11
                                font.bold: true
                                style: Text.Outline
                                styleColor: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.80)
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }

                            Rectangle {
                                radius: 6
                                color: skyHeroCanvas.hasMeteorologicalData
                                    ? Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.62)
                                    : Qt.rgba(255 / 255, 179 / 255, 0, 0.25)
                                border.width: 1
                                border.color: skyHeroCanvas.hasMeteorologicalData
                                    ? Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.40)
                                    : "#FFB300"
                                implicitWidth: heroProvLabel.implicitWidth + 10
                                implicitHeight: 18

                                Controls.Label {
                                    id: heroProvLabel
                                    objectName: "skyProvenancePill"
                                    anchors.centerIn: parent
                                    text: skyHeroCanvas.weatherProvenanceLabel
                                    color: skyHeroCanvas.hasMeteorologicalData ? fullRoot.themeTextMuted : "#FFD54F"
                                    font.pixelSize: 9
                                    font.bold: true
                                }
                            }

                            Controls.ToolButton {
                                objectName: "skyExpandButton"
                                text: "Genişlet"
                                implicitHeight: 20
                                onClicked: skyFullscreenLoader.active = true
                                contentItem: Controls.Label {
                                    text: parent.text
                                    color: fullRoot.themeAccent
                                    font.pixelSize: 10
                                    font.bold: true
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                background: Rectangle {
                                    radius: 6
                                    color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.62)
                                    border.width: 1
                                    border.color: parent.hovered
                                        ? fullRoot.themeAccent
                                        : Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.40)
                                }
                            }
                        }

                        // Integrated Current Weather Hero Row
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 10

                            Item {
                                Layout.preferredWidth: 58
                                Layout.preferredHeight: 58

                                // Breathing orbital energy ring synced to weather mood & thermal accent
                                Rectangle {
                                    id: heroOrbitalRing
                                    anchors.centerIn: parent
                                    width: 56
                                    height: 56
                                    radius: 28
                                    color: "transparent"
                                    border.width: 1.8
                                    border.color: fullRoot.themeAccent
                                    opacity: 0.45

                                    SequentialAnimation {
                                        running: fullRoot.visible
                                        loops: Animation.Infinite
                                        ParallelAnimation {
                                            NumberAnimation { target: heroOrbitalRing; property: "scale"; from: 0.92; to: 1.08; duration: fullRoot.heroOrbitalDurationMs; easing.type: Easing.InOutSine }
                                            NumberAnimation { target: heroOrbitalRing; property: "opacity"; from: 0.65; to: 0.14; duration: fullRoot.heroOrbitalDurationMs; easing.type: Easing.InOutSine }
                                        }
                                        ParallelAnimation {
                                            NumberAnimation { target: heroOrbitalRing; property: "scale"; from: 1.08; to: 0.92; duration: fullRoot.heroOrbitalDurationMs; easing.type: Easing.InOutSine }
                                            NumberAnimation { target: heroOrbitalRing; property: "opacity"; from: 0.14; to: 0.65; duration: fullRoot.heroOrbitalDurationMs; easing.type: Easing.InOutSine }
                                        }
                                    }
                                }

                                Kirigami.Icon {
                                    objectName: "heroWeatherIcon"
                                    anchors.centerIn: parent
                                    width: 48
                                    height: 48
                                    source: fullRoot.weatherClient ? fullRoot.weatherClient.conditionIcon : "weather-clear"
                                    fallback: "weather-clouds"
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1

                                Controls.Label {
                                    objectName: "heroTempLabel"
                                    text: (fullRoot.weatherClient && fullRoot.weatherClient.hasData)
                                        ? (Math.round(fullRoot.weatherClient.temperatureC) + "°C")
                                        : "—°C"
                                    color: fullRoot.themeTextMain
                                    font.pixelSize: 34
                                    font.bold: true
                                    style: Text.Outline
                                    styleColor: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.85)
                                }

                                Controls.Label {
                                    objectName: "heroConditionLabel"
                                    text: fullRoot.weatherClient ? fullRoot.weatherClient.conditionText : "Veri bekleniyor"
                                    color: fullRoot.themeTextMain
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                    style: Text.Outline
                                    styleColor: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.82)
                                }

                                Controls.Label {
                                    objectName: "heroFeelsLikeLabel"
                                    visible: Boolean(fullRoot.weatherClient && fullRoot.weatherClient.hasData)
                                    text: fullRoot.weatherClient
                                        ? ("Hissedilen " + Math.round(fullRoot.weatherClient.apparentTemperatureC) + "°C")
                                        : ""
                                    color: fullRoot.themeTextMuted
                                    font.pixelSize: 10
                                    style: Text.Outline
                                    styleColor: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.82)
                                }
                            }
                        }

                        // Compact Inline Time & Aurora Status Strip
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Controls.Label {
                                Layout.fillWidth: true
                                text: skyHeroCanvas.timeStatusLabel + " • " + skyHeroCanvas.weatherSourceLabel
                                      + (skyHeroCanvas.auroraSummary ? (" • " + skyHeroCanvas.auroraSummary) : "")
                                color: skyHeroCanvas.hasMeteorologicalData ? fullRoot.themeTextMuted : "#FFD54F"
                                font.pixelSize: 9
                                elide: Text.ElideRight
                            }

                            Controls.ToolButton {
                                text: "-1s"
                                implicitHeight: 18
                                onClicked: skyHeroCanvas.stepTimeMinutes(-60)
                                contentItem: Controls.Label { text: parent.text; color: fullRoot.themeTextMuted; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.62) }
                            }

                            Controls.ToolButton {
                                text: skyHeroCanvas.playing ? "Durdur" : "Oynat"
                                implicitHeight: 18
                                onClicked: skyHeroCanvas.togglePlayback()
                                contentItem: Controls.Label { text: parent.text; color: fullRoot.themeAccent; font.pixelSize: 9; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.68); border.width: 1; border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.40) }
                            }

                            Controls.ToolButton {
                                text: "+1s"
                                implicitHeight: 18
                                onClicked: skyHeroCanvas.stepTimeMinutes(60)
                                contentItem: Controls.Label { text: parent.text; color: fullRoot.themeTextMuted; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(fullRoot.themeBgBase.r, fullRoot.themeBgBase.g, fullRoot.themeBgBase.b, 0.62) }
                            }

                            Controls.ToolButton {
                                objectName: "heroResetLiveButton"
                                text: "Şimdi"
                                visible: !skyHeroCanvas.isLiveTime
                                implicitHeight: 18
                                onClicked: {
                                    fullRoot.selectedHourlyUtcMs = 0
                                    skyHeroCanvas.resetToLiveTime()
                                }
                                contentItem: Controls.Label { text: parent.text; color: fullRoot.themeAccent; font.pixelSize: 9; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.18); border.width: 1; border.color: fullRoot.themeAccent }
                            }
                        }
                    }
                }

                // 2b. Compact Model-Based Weather Alert Banner (only when active)
                Rectangle {
                    objectName: "weatherAlertBanner"
                    readonly property var alertObj: fullRoot.weatherInsights && fullRoot.weatherInsights.primaryAlert
                        ? fullRoot.weatherInsights.primaryAlert : ({})
                    visible: Boolean(alertObj && alertObj.titleTr)
                    Layout.fillWidth: true
                    implicitHeight: 28
                    radius: 8
                    color: (alertObj && alertObj.severity === "high")
                        ? Qt.rgba(255 / 255, 82 / 255, 82 / 255, 0.22)
                        : Qt.rgba(255 / 255, 179 / 255, 0 / 255, 0.20)
                    border.width: 1
                    border.color: (alertObj && alertObj.severity === "high") ? "#FF5252" : "#FFB300"

                    RowLayout {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        spacing: 6

                        Controls.Label {
                            Layout.fillWidth: true
                            text: (parent.parent.alertObj && parent.parent.alertObj.titleTr)
                                ? (parent.parent.alertObj.titleTr + " • " + parent.parent.alertObj.validTimeText)
                                : ""
                            color: "#FFFFFF"
                            font.pixelSize: 10
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Controls.Label {
                            text: "Model bilgisi"
                            color: "#FFD54F"
                            font.pixelSize: 9
                        }
                    }
                }

                // 2c. Compact Upcoming/Active Precipitation Summary (only when precipitation expected)
                Rectangle {
                    objectName: "precipSummaryBanner"
                    readonly property var precipObj: fullRoot.weatherInsights && fullRoot.weatherInsights.precipSummary
                        ? fullRoot.weatherInsights.precipSummary : ({})
                    visible: Boolean(precipObj && precipObj.hasPrecipitation)
                    Layout.fillWidth: true
                    implicitHeight: 26
                    radius: 8
                    color: Qt.rgba(0 / 255, 229 / 255, 255 / 255, 0.14)
                    border.width: 1
                    border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)

                    Controls.Label {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        verticalAlignment: Text.AlignVCenter
                        text: (parent.precipObj && parent.precipObj.summaryText) ? parent.precipObj.summaryText : ""
                        color: fullRoot.themeTextMain
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                // 2d. Compact 1-Line Air Quality Strip (only when AQI data is available)
                Rectangle {
                    objectName: "airQualityBanner"
                    readonly property var aqObj: (fullRoot.weatherClient && fullRoot.weatherClient.airQuality)
                        ? fullRoot.weatherClient.airQuality : ({})
                    visible: Boolean(aqObj && aqObj.available && aqObj.compactSummary)
                    Layout.fillWidth: true
                    implicitHeight: 24
                    radius: 8
                    color: (aqObj && aqObj.isStale)
                        ? Qt.rgba(255 / 255, 179 / 255, 0 / 255, 0.16)
                        : Qt.rgba(fullRoot.themeBgSurface.r, fullRoot.themeBgSurface.g, fullRoot.themeBgSurface.b, 0.78)
                    border.width: 1
                    border.color: (aqObj && aqObj.isStale) ? "#FFB300" : "#2A448A"

                    Controls.Label {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        verticalAlignment: Text.AlignVCenter
                        text: (parent.aqObj && parent.aqObj.compactSummary) ? parent.aqObj.compactSummary : ""
                        color: (parent.aqObj && parent.aqObj.isStale) ? "#FFD54F" : "#C8E4FF"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                // 2e. Compact 1-Line Thermal Comfort & Activity Summary (only when data available)
                Rectangle {
                    objectName: "thermalComfortBanner"
                    readonly property var ocObj: (fullRoot.weatherClient && fullRoot.weatherClient.outdoorComfort)
                        ? fullRoot.weatherClient.outdoorComfort : ({})
                    visible: Boolean(ocObj && ocObj.available && ocObj.compactSummary)
                    Layout.fillWidth: true
                    implicitHeight: 24
                    radius: 8
                    color: Qt.rgba(fullRoot.themeBgSurface.r, fullRoot.themeBgSurface.g, fullRoot.themeBgSurface.b, 0.78)
                    border.width: 1
                    border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)

                    Controls.Label {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        verticalAlignment: Text.AlignVCenter
                        text: (parent.ocObj && parent.ocObj.compactSummary) ? parent.ocObj.compactSummary : ""
                        color: fullRoot.themeTextMain
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                // 2f. Compact 1-Line Upcoming Meteorological Transition (only when detected)
                Rectangle {
                    objectName: "transitionSummaryBanner"
                    readonly property var trObj: (fullRoot.weatherClient && fullRoot.weatherClient.transitions)
                        ? fullRoot.weatherClient.transitions : ({})
                    visible: Boolean(trObj && trObj.available && trObj.compactSummary)
                    Layout.fillWidth: true
                    implicitHeight: 24
                    radius: 8
                    color: Qt.rgba(0 / 255, 229 / 255, 255 / 255, 0.12)
                    border.width: 1
                    border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.35)

                    Controls.Label {
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        verticalAlignment: Text.AlignVCenter
                        text: (parent.trObj && parent.trObj.compactSummary) ? parent.trObj.compactSummary : ""
                        color: fullRoot.themeTextMain
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 12

                // 3. Four Glass Metric Pills (Humidity, Wind, Pressure, Updated)
                GridLayout {
                    Layout.fillWidth: true
                    columns: 4
                    columnSpacing: 6
                    rowSpacing: 6

                    Repeater {
                        model: [
                            {
                                title: "NEM",
                                val: (fullRoot.weatherClient && fullRoot.weatherClient.hasData)
                                    ? ("%" + fullRoot.weatherClient.humidityPercent)
                                    : "—"
                            },
                            {
                                title: "RÜZGAR",
                                val: (fullRoot.weatherClient && fullRoot.weatherClient.hasData)
                                    ? (Math.round(fullRoot.weatherClient.windSpeedKmh) + " km/sa " + fullRoot.weatherClient.windDirectionText)
                                    : "—"
                            },
                            {
                                title: "BASINÇ",
                                val: (fullRoot.weatherClient && fullRoot.weatherClient.hasData && fullRoot.weatherClient.pressureHpa > 0)
                                    ? (Math.round(fullRoot.weatherClient.pressureHpa) + " hPa")
                                    : "—"
                            },
                            {
                                title: "GÜNCELLEME",
                                val: (fullRoot.weatherClient && fullRoot.weatherClient.lastUpdatedText.length > 0)
                                    ? fullRoot.weatherClient.lastUpdatedText
                                    : "—"
                            }
                        ]

                        delegate: Item {
                            id: metricTile
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: 46

                            // 45-degree chamfered Orbit Chrome HUD tile
                            Canvas {
                                id: metricTileFrame
                                anchors.fill: parent
                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()
                                Connections {
                                    target: fullRoot
                                    function onCurrentThermalAccentChanged() { metricTileFrame.requestPaint() }
                                }
                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)
                                    var cut = 7
                                    var p = 1
                                    var w = width - p * 2
                                    var h = height - p * 2
                                    ctx.beginPath()
                                    ctx.moveTo(p + cut, p)
                                    ctx.lineTo(p + w - cut, p)
                                    ctx.lineTo(p + w, p + cut)
                                    ctx.lineTo(p + w, p + h - cut)
                                    ctx.lineTo(p + w - cut, p + h)
                                    ctx.lineTo(p + cut, p + h)
                                    ctx.lineTo(p, p + h - cut)
                                    ctx.lineTo(p, p + cut)
                                    ctx.closePath()
                                    ctx.fillStyle = "rgba(10, 17, 44, " + Math.max(0.32, fullRoot.clampedOpacity * 0.64).toFixed(2) + ")"
                                    ctx.fill()
                                    ctx.lineWidth = 1
                                    ctx.strokeStyle = fullRoot.currentThermalAccent.toString()
                                    ctx.globalAlpha = fullRoot.lowOpacityContrastGuard ? 0.45 : 0.28
                                    ctx.stroke()
                                }
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 6
                                spacing: 1

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: modelData.title
                                    color: fullRoot.themeTextMuted
                                    font.pixelSize: 9
                                    font.bold: true
                                    font.letterSpacing: 0.7
                                    horizontalAlignment: Text.AlignHCenter
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: modelData.val
                                    color: "#FFFFFF"
                                    font.pixelSize: 11
                                    font.bold: true
                                    elide: Text.ElideRight
                                    horizontalAlignment: Text.AlignHCenter
                                    style: fullRoot.textOutlineStyle
                                    styleColor: fullRoot.textOutlineColor
                                }
                            }
                        }
                    }
                }

                // 4. 24-Hour Horizontal Strip
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: Boolean(fullRoot.weatherClient && fullRoot.weatherClient.hourlyForecast.length > 0)

                    Controls.Label {
                        text: "24 SAATLİK AKIŞ"
                        color: fullRoot.themeTextMuted
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.0
                        style: fullRoot.textOutlineStyle
                        styleColor: fullRoot.textOutlineColor
                    }

                    ListView {
                        objectName: "hourlyListView"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 82
                        orientation: ListView.Horizontal
                        spacing: 6
                        clip: true
                        model: fullRoot.weatherClient ? fullRoot.weatherClient.hourlyForecast : []

                        delegate: Rectangle {
                            id: hourlyTile
                            required property var modelData
                            required property int index
                            objectName: "hourlyItem_" + index
                            readonly property real itemUtcMs: Number(modelData.utcEpochMs || 0)
                            readonly property bool isSelected: fullRoot.selectedHourlyUtcMs > 0
                                && itemUtcMs > 0 && Math.abs(fullRoot.selectedHourlyUtcMs - itemUtcMs) < 1000
                            width: 56
                            height: 80
                            radius: 11
                            color: isSelected
                                ? Qt.rgba(0 / 255, 229 / 255, 255 / 255, 0.24)
                                : Qt.rgba(15 / 255, 23 / 255, 42 / 255, Math.max(0.28, fullRoot.clampedOpacity * 0.54))
                            border.width: isSelected ? 1.5 : 1
                            border.color: isSelected
                                ? "#00E5FF"
                                : Qt.rgba(0 / 255, 229 / 255, 255 / 255, fullRoot.lowOpacityContrastGuard ? 0.26 : 0.12)

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (hourlyTile.itemUtcMs > 0) {
                                        fullRoot.selectedHourlyUtcMs = hourlyTile.itemUtcMs
                                        skyHeroCanvas.setSimulationUtcMs(Math.round(hourlyTile.itemUtcMs))
                                    }
                                }
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 5
                                spacing: 2

                                Controls.Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: modelData.timeLabel || ""
                                    color: fullRoot.themeTextMuted
                                    font.pixelSize: 10
                                }

                                Kirigami.Icon {
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.preferredWidth: 22
                                    Layout.preferredHeight: 22
                                    source: modelData.iconName || "weather-clouds"
                                    fallback: "weather-clouds"
                                }

                                Controls.Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: Math.round(Number(modelData.temperatureC)) + "°"
                                    color: "#FFFFFF"
                                    font.pixelSize: 12
                                    font.bold: true
                                    style: fullRoot.textOutlineStyle
                                    styleColor: fullRoot.textOutlineColor
                                }

                                Controls.Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: Number(modelData.precipProbability) > 0
                                        ? ("%" + modelData.precipProbability)
                                        : " "
                                    color: fullRoot.themeAccent
                                    font.pixelSize: 9
                                    font.bold: true
                                }
                            }
                        }
                    }
                }

                // 5. Compact 3 / 5 / 7 Day Forecast Switcher Header
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Controls.Label {
                        text: "GÜNLÜK TAHMİN"
                        color: fullRoot.themeTextMuted
                        font.pixelSize: 10
                        font.bold: true
                        font.letterSpacing: 1.0
                        style: fullRoot.textOutlineStyle
                        styleColor: fullRoot.textOutlineColor
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        objectName: "forecastRangeSelector"
                        radius: 9
                        implicitHeight: 26
                        implicitWidth: rangeRow.implicitWidth + 6
                        color: Qt.rgba(fullRoot.themeBgSurface.r, fullRoot.themeBgSurface.g, fullRoot.themeBgSurface.b, Math.max(0.45, fullRoot.clampedOpacity * 0.78))
                        border.width: 1
                        border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, 0.30)

                        RowLayout {
                            id: rangeRow
                            anchors.centerIn: parent
                            spacing: 2

                            Repeater {
                                model: [3, 5, 7]

                                delegate: Rectangle {
                                    required property int modelData
                                    readonly property bool active: fullRoot.forecastDays === modelData
                                    objectName: "forecastDaysBtn_" + modelData
                                    radius: 7
                                    implicitHeight: 20
                                    implicitWidth: btnLbl.implicitWidth + 14
                                    color: active
                                        ? fullRoot.themeAccent
                                        : (btnMouse.containsMouse ? Qt.lighter(fullRoot.themeBgSurface, 1.2) : "transparent")
                                    border.width: active ? 1 : 0
                                    border.color: fullRoot.themeAccent

                                    Controls.Label {
                                        id: btnLbl
                                        anchors.centerIn: parent
                                        text: modelData + " Gün"
                                        color: active ? Kirigami.Theme.highlightedTextColor : fullRoot.themeTextMuted
                                        font.pixelSize: 10
                                        font.bold: active
                                    }

                                    MouseArea {
                                        id: btnMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: fullRoot.selectForecastDaysRequested(modelData)
                                    }
                                }
                            }
                        }
                    }
                }

                // 6. Daily Forecast Cards (dynamically sliced to 3 / 5 / 7 days)
                ColumnLayout {
                    objectName: "dailyForecastColumn"
                    Layout.fillWidth: true
                    spacing: 5

                    Repeater {
                        objectName: "dailyForecastRepeater"
                        model: fullRoot.weatherClient ? fullRoot.weatherClient.visibleDailyForecast : []

                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            objectName: "dailyForecastRow_" + index
                            Layout.fillWidth: true
                            implicitHeight: 38
                            radius: 10
                            color: Qt.rgba(fullRoot.themeBgSurface.r, fullRoot.themeBgSurface.g, fullRoot.themeBgSurface.b, Math.max(0.35, fullRoot.clampedOpacity * 0.62))
                            border.width: 1
                            border.color: Qt.rgba(fullRoot.themeAccent.r, fullRoot.themeAccent.g, fullRoot.themeAccent.b, fullRoot.lowOpacityContrastGuard ? 0.32 : 0.18)

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 8

                                Controls.Label {
                                    Layout.preferredWidth: 46
                                    text: modelData.dayName || ""
                                    color: index === 0 ? fullRoot.themeAccent : fullRoot.themeTextMain
                                    font.pixelSize: 12
                                    font.bold: index === 0
                                    style: fullRoot.textOutlineStyle
                                    styleColor: fullRoot.textOutlineColor
                                }

                                Kirigami.Icon {
                                    Layout.preferredWidth: 22
                                    Layout.preferredHeight: 22
                                    source: modelData.iconName || "weather-clouds"
                                    fallback: "weather-clouds"
                                }

                                Controls.Label {
                                    Layout.fillWidth: true
                                    text: modelData.shortCondition || modelData.conditionText || ""
                                    color: fullRoot.themeTextMuted
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                    style: fullRoot.textOutlineStyle
                                    styleColor: fullRoot.textOutlineColor
                                }

                                Controls.Label {
                                    Layout.preferredWidth: 34
                                    text: Number(modelData.precipProbability) > 0
                                        ? ("%" + modelData.precipProbability)
                                        : "—"
                                    color: Number(modelData.precipProbability) > 0 ? fullRoot.themeAccent : fullRoot.themeTextMuted
                                    font.pixelSize: 10
                                    font.bold: Number(modelData.precipProbability) > 0
                                    horizontalAlignment: Text.AlignRight
                                }

                                // Visual min/max temperature range bar
                                Controls.Label {
                                    Layout.preferredWidth: 28
                                    text: Math.round(Number(modelData.tempMinC)) + "°"
                                    color: fullRoot.themeTextMuted
                                    font.pixelSize: 11
                                    horizontalAlignment: Text.AlignRight
                                    style: fullRoot.textOutlineStyle
                                    styleColor: fullRoot.textOutlineColor
                                }

                                Rectangle {
                                    Layout.preferredWidth: 46
                                    Layout.preferredHeight: 5
                                    radius: 3
                                    color: Qt.rgba(255 / 255, 255 / 255, 255 / 255, 0.12)

                                    Rectangle {
                                        readonly property real span: Math.max(1, fullRoot.weeklyMaxTemp - fullRoot.weeklyMinTemp)
                                        readonly property real startRatio: Math.max(0, Math.min(1, (Number(modelData.tempMinC) - fullRoot.weeklyMinTemp) / span))
                                        readonly property real endRatio: Math.max(startRatio + 0.12, Math.min(1, (Number(modelData.tempMaxC) - fullRoot.weeklyMinTemp) / span))
                                        x: parent.width * startRatio
                                        width: Math.max(6, parent.width * (endRatio - startRatio))
                                        height: parent.height
                                        radius: 3
                                        gradient: Gradient {
                                            orientation: Gradient.Horizontal
                                            GradientStop { position: 0.0; color: fullRoot.thermalColor(modelData.tempMinC) }
                                            GradientStop { position: 1.0; color: fullRoot.thermalColor(modelData.tempMaxC) }
                                        }
                                    }
                                }

                                Controls.Label {
                                    Layout.preferredWidth: 28
                                    text: Math.round(Number(modelData.tempMaxC)) + "°"
                                    color: "#FFFFFF"
                                    font.pixelSize: 12
                                    font.bold: true
                                    horizontalAlignment: Text.AlignRight
                                    style: fullRoot.textOutlineStyle
                                    styleColor: fullRoot.textOutlineColor
                                }
                            }
                        }
                    }
                }

                // 7. Bottom status bar: live error reason + "Tekrar Dene" (never a silent "—°C")
                Rectangle {
                    id: statusBar
                    objectName: "weatherStatusBar"
                    readonly property bool hasError: Boolean(fullRoot.weatherClient && fullRoot.weatherClient.errorMessage.length > 0)
                    readonly property bool isLoading: Boolean(fullRoot.weatherClient && fullRoot.weatherClient.loading)
                    readonly property string statusText: hasError
                        ? fullRoot.weatherClient.errorMessage
                        : (isLoading ? "Hava durumu verisi yükleniyor…"
                           : (fullRoot.weatherClient && fullRoot.weatherClient.hasData
                              ? ("Son güncelleme " + fullRoot.weatherClient.lastUpdatedText)
                              : "Veri bekleniyor"))
                    Layout.fillWidth: true
                    Layout.minimumHeight: 34
                    Layout.preferredHeight: Math.max(34, statusRow.implicitHeight + 12)
                    radius: 10
                    color: hasError ? Qt.rgba(239 / 255, 68 / 255, 68 / 255, 0.18) : Qt.rgba(15 / 255, 23 / 255, 42 / 255, Math.max(0.28, fullRoot.clampedOpacity * 0.50))
                    border.width: 1
                    border.color: hasError ? Qt.rgba(248 / 255, 113 / 255, 113 / 255, 0.45) : Qt.rgba(0 / 255, 229 / 255, 255 / 255, 0.14)

                    RowLayout {
                        id: statusRow
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 6
                        anchors.topMargin: 4
                        anchors.bottomMargin: 4
                        spacing: 8

                        Controls.Label {
                            objectName: "weatherStatusLabel"
                            Layout.fillWidth: true
                            text: statusBar.statusText
                            color: statusBar.hasError ? "#FF8A80" : "#B8D8FF"
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            objectName: "retryButton"
                            visible: statusBar.hasError
                            Layout.preferredWidth: retryLbl.implicitWidth + 18
                            Layout.preferredHeight: 22
                            radius: 7
                            color: retryMouse.containsMouse ? "#00E5FF" : Qt.rgba(0 / 255, 229 / 255, 255 / 255, 0.55)

                            Controls.Label {
                                id: retryLbl
                                anchors.centerIn: parent
                                text: "Tekrar Dene"
                                color: "#FFFFFF"
                                font.pixelSize: 10
                                font.bold: true
                            }

                            MouseArea {
                                id: retryMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: fullRoot.refreshRequested()
                            }
                        }
                    }
                }
                }
            }
        }
    }
}

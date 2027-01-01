import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.notification

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

    // Theme-aware Plasma 6 palette (Neon Navy, Amber Night, Slate Mist)
    readonly property color themeBgBase: Kirigami.Theme.backgroundColor
    readonly property color themeBgSurface: Kirigami.Theme.alternateBackgroundColor
    readonly property color themeAccent: Kirigami.Theme.highlightColor
    readonly property color themeTextMain: Kirigami.Theme.textColor
    readonly property color themeTextMuted: Kirigami.Theme.disabledTextColor

    readonly property real scaleFactor: Plasmoid.configuration.scalePercent / 100
    readonly property var trLocale: Qt.locale("tr_TR")
    readonly property bool showSeconds: Boolean(Plasmoid.configuration.showSeconds)

    property date now: new Date()
    property var items: []            // kalıcı alarm/hatırlatıcı listesi
    property var alerts: []           // ekranda gösterilen aktif uyarılar
    property int viewYear: now.getFullYear()
    property int viewMonth: now.getMonth()
    property string selectedDate: dateKey(new Date())

    // ---- yardımcılar ----
    function pad(n) { return (n < 10 ? "0" : "") + n }
    function dateKey(d) { return d.getFullYear() + "-" + pad(d.getMonth() + 1) + "-" + pad(d.getDate()) }
    function timeText(h, m) { return pad(h) + ":" + pad(m) }

    function clockText() {
        var s = Plasmoid.configuration.showSeconds
        if (Plasmoid.configuration.use24Hour)
            return Qt.formatTime(now, s ? "HH:mm:ss" : "HH:mm")
        return Qt.formatTime(now, s ? "hh:mm:ss AP" : "hh:mm AP")
    }

    // ---- kalıcı depolama (Plasmoid yapılandırması) ----
    function loadItems() {
        try {
            var a = JSON.parse(Plasmoid.configuration.itemsJson)
            items = Array.isArray(a) ? a : []
        } catch (e) { items = [] }
    }
    function saveItems(list) {
        items = list
        Plasmoid.configuration.itemsJson = JSON.stringify(list)
    }
    Component.onCompleted: {
        loadItems()
        root.now = new Date()
        root.checkItems()
        root.scheduleNextTick()
    }

    function newId() { return Date.now().toString(36) + Math.random().toString(36).slice(2, 6) }

    function upsert(it) {
        var list = items.slice()
        var found = false
        for (var i = 0; i < list.length; ++i) {
            if (list[i].id === it.id) { list[i] = it; found = true; break }
        }
        if (!found) list.push(it)
        saveItems(list)
    }
    function removeItem(id) {
        saveItems(items.filter(function(x) { return x.id !== id }))
    }
    function patchItem(id, patch) {
        saveItems(items.map(function(x) { return x.id === id ? Object.assign({}, x, patch) : x }))
    }

    // ---- uyarı tetikleme ----
    Notification {
        id: sysNotify
        componentName: "plasma_workspace"
        eventId: "notification"
        iconName: "alarm-symbolic"
    }

    function fire(it) {
        var a = alerts.slice()
        if (a.some(function(x) { return x.id === it.id })) return
        a.push({ id: it.id, kind: it.kind, title: it.title, time: timeText(it.hour, it.minute) })
        alerts = a
        sysNotify.title = (it.kind === "alarm" ? "Alarm — " : "Hatırlatıcı — ") + timeText(it.hour, it.minute)
        sysNotify.text = it.title
        sysNotify.sendEvent()
    }

    function checkItems() {
        var today = dateKey(now)
        var stamp = today + " " + timeText(now.getHours(), now.getMinutes())
        var dow = (now.getDay() + 6) % 7   // 0 = Pazartesi
        var list = items.slice()
        var changed = false
        for (var i = 0; i < list.length; ++i) {
            var it = list[i]
            if (!it.enabled) continue
            var due = false
            if (it.snoozeUntil && now.getTime() >= it.snoozeUntil) {
                due = true
                it = list[i] = Object.assign({}, it, { snoozeUntil: 0 })
                changed = true
            } else if (!it.snoozeUntil && it.lastFired !== stamp
                       && it.hour === now.getHours() && it.minute === now.getMinutes()) {
                if (it.kind === "reminder") due = (it.date === today)
                else due = (it.days.length === 0 || it.days.indexOf(dow) >= 0)
                if (due) {
                    var patch = { lastFired: stamp }
                    // tek seferlik alarm ve hatırlatıcılar tetiklenince pasifleşir
                    if (it.kind === "reminder" || it.days.length === 0) patch.enabled = false
                    it = list[i] = Object.assign({}, it, patch)
                    changed = true
                }
            }
            if (due) fire(it)
        }
        if (changed) saveItems(list)
    }

    function dismissAlert(id) {
        alerts = alerts.filter(function(x) { return x.id !== id })
    }
    function snoozeAlert(id) {
        dismissAlert(id)
        patchItem(id, { enabled: true, snoozeUntil: Date.now() + 5 * 60 * 1000 })
    }

    function scheduleNextTick() {
        var d = root.now
        var delayMs = root.showSeconds
            ? Math.max(100, 1000 - d.getMilliseconds() + 15)
            : Math.max(250, 60000 - (d.getSeconds() * 1000 + d.getMilliseconds()) + 50)
        clockTimer.interval = delayMs
        clockTimer.restart()
    }

    onShowSecondsChanged: {
        root.now = new Date()
        root.scheduleNextTick()
    }

    Timer {
        id: clockTimer
        repeat: false
        onTriggered: {
            root.now = new Date()
            root.checkItems()
            root.scheduleNextTick()
        }
    }

    // ---- görünüm için türetilmiş veriler ----
    function itemsForSelected() {
        return items.filter(function(x) {
            return x.kind === "alarm" || x.date === selectedDate
        }).sort(function(a, b) {
            return (a.kind === b.kind ? 0 : (a.kind === "reminder" ? -1 : 1))
                || (a.hour * 60 + a.minute) - (b.hour * 60 + b.minute)
        })
    }
    function hasReminder(key) {
        return items.some(function(x) { return x.kind === "reminder" && x.date === key })
    }
    function openEditor(kind) {
        editor.defaultDate = selectedDate
        editor.isNew = true
        editor.load({ id: newId(), kind: kind, title: "", note: "", hour: now.getHours(),
                      minute: now.getMinutes(), enabled: true, days: [],
                      date: kind === "reminder" ? selectedDate : "", snoozeUntil: 0, lastFired: "" })
        editor.visible = true
    }
    function shiftMonth(delta) {
        var d = new Date(viewYear, viewMonth + delta, 1)
        viewYear = d.getFullYear()
        viewMonth = d.getMonth()
    }
    function dayProgressPercent() {
        var secs = now.getHours() * 3600 + now.getMinutes() * 60 + now.getSeconds()
        return Math.round((secs / 86400) * 100)
    }

    compactRepresentation: Item {
        id: compactView
        Layout.minimumWidth: compactLabel.implicitWidth + 18
        Layout.preferredWidth: compactLabel.implicitWidth + 22
        Layout.minimumHeight: 24
        Layout.fillHeight: true

        Rectangle {
            anchors.fill: parent
            anchors.margins: 2
            radius: 10
            border.width: 1
            border.color: compactMouse.containsMouse ? root.themeAccent : Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.55)
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: compactMouse.containsMouse ? Qt.lighter(root.themeBgSurface, 1.15) : root.themeBgSurface }
                GradientStop { position: 1.0; color: root.themeBgBase }
            }

            Text {
                id: compactLabel
                anchors.centerIn: parent
                text: root.clockText()
                color: root.themeTextMain
                font.family: "monospace"
                font.bold: true
                font.pixelSize: 13
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                anchors.bottomMargin: 1
                height: 2
                radius: 1
                color: root.themeAccent
                opacity: compactMouse.containsMouse ? 0.95 : 0.72
            }
        }

        MouseArea {
            id: compactMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.expanded = !root.expanded
        }
    }

    fullRepresentation: Item {
        id: view
        Layout.minimumWidth: 260
        Layout.minimumHeight: 360
        Layout.preferredWidth: 340
        Layout.preferredHeight: 520

        readonly property real unit: Math.max(7, Math.min(width / 22, height / 32)) * root.scaleFactor

        MultiEffect {
            source: mainCard
            anchors.fill: mainCard
            z: -1
            shadowEnabled: true
            shadowBlur: 0.72
            shadowVerticalOffset: 4
            shadowHorizontalOffset: 0
            shadowColor: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.38)
        }

        Rectangle {
            id: mainCard
            anchors.fill: parent
            anchors.margins: 8
            radius: view.unit
            clip: true
            opacity: Plasmoid.configuration.backgroundOpacity / 100
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: root.themeBgSurface }
                GradientStop { position: 0.55; color: root.themeBgBase }
                GradientStop { position: 1.0; color: Qt.darker(root.themeBgBase, 1.12) }
            }
            border.width: 1
            border.color: root.alerts.length > 0 ? "#FF1744" : Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.55)

            // Soft inner border glow / vignette
            Rectangle {
                anchors.fill: parent
                anchors.margins: 1
                radius: Math.max(0, mainCard.radius - 1)
                color: "transparent"
                border.width: 2
                border.color: Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.16)
                z: 10
            }

            // Cyberpunk PCB Grid + Circuit Traces + Orbit Chrome Corner Brackets
            Canvas {
                id: clockHudBackdrop
                anchors.fill: parent
                opacity: 0.82
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)

                    // Fine neon navy grid
                    var step = 20
                    ctx.strokeStyle = "rgba(41, 121, 255, 0.10)"
                    ctx.lineWidth = 1
                    ctx.beginPath()
                    for (var gx = step; gx < width; gx += step) {
                        ctx.moveTo(gx, 0); ctx.lineTo(gx, height)
                    }
                    for (var gy = step; gy < height; gy += step) {
                        ctx.moveTo(0, gy); ctx.lineTo(width, gy)
                    }
                    ctx.stroke()

                    // Subtle 45-degree PCB traces
                    ctx.strokeStyle = "rgba(0, 229, 255, 0.14)"
                    ctx.lineWidth = 1.1
                    ctx.beginPath()
                    ctx.moveTo(12, 54); ctx.lineTo(44, 54); ctx.lineTo(54, 64); ctx.lineTo(86, 64)
                    ctx.moveTo(width - 12, 54); ctx.lineTo(width - 44, 54); ctx.lineTo(width - 54, 64); ctx.lineTo(width - 86, 64)
                    ctx.moveTo(14, height - 16); ctx.lineTo(52, height - 16); ctx.lineTo(64, height - 28)
                    ctx.moveTo(width - 14, height - 16); ctx.lineTo(width - 52, height - 16); ctx.lineTo(width - 64, height - 28)
                    ctx.stroke()

                    // PCB via pads
                    ctx.fillStyle = "rgba(184, 216, 255, 0.35)"
                    var vias = [[86, 64], [width - 86, 64], [64, height - 28], [width - 64, height - 28]]
                    for (var i = 0; i < vias.length; i++) {
                        ctx.beginPath()
                        ctx.arc(vias[i][0], vias[i][1], 1.8, 0, Math.PI * 2)
                        ctx.fill()
                    }

                    // Orbit Chrome corner HUD brackets
                    var pad = 8
                    var arm = 14
                    ctx.strokeStyle = "rgba(0, 229, 255, 0.78)"
                    ctx.lineWidth = 1.5
                    ctx.beginPath()
                    ctx.moveTo(pad, pad + arm); ctx.lineTo(pad, pad); ctx.lineTo(pad + arm, pad)
                    ctx.moveTo(width - pad - arm, pad); ctx.lineTo(width - pad, pad); ctx.lineTo(width - pad, pad + arm)
                    ctx.moveTo(pad, height - pad - arm); ctx.lineTo(pad, height - pad); ctx.lineTo(pad + arm, height - pad)
                    ctx.moveTo(width - pad - arm, height - pad); ctx.lineTo(width - pad, height - pad); ctx.lineTo(width - pad, height - pad - arm)
                    ctx.stroke()
                }
            }

            // Sweeping cyber scanline
            Rectangle {
                id: clockScanline
                width: 46
                height: parent.height
                y: 0
                opacity: 0.08
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: root.themeAccent }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                NumberAnimation on x {
                    from: -clockScanline.width
                    to: mainCard.width
                    duration: 4800
                    loops: Animation.Infinite
                    running: view.visible
                }
            }

            // Top Orbit Chrome specular bar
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
                    GradientStop { position: 0.25; color: root.themeAccent }
                    GradientStop { position: 0.5; color: root.themeTextMain }
                    GradientStop { position: 0.75; color: root.themeAccent }
                    GradientStop { position: 1.0; color: "transparent" }
                }
            }
        }

        ColumnLayout {
            anchors { fill: parent; margins: view.unit * 0.85 }
            spacing: view.unit * 0.38

            // Micro Chrono-HUD Telemetry Header
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    color: root.alerts.length > 0 ? "#FF1744" : root.themeAccent
                    SequentialAnimation on opacity {
                        running: view.visible
                        loops: Animation.Infinite
                        NumberAnimation { from: 0.35; to: 1.0; duration: 750; easing.type: Easing.InOutSine }
                        NumberAnimation { from: 1.0; to: 0.35; duration: 750; easing.type: Easing.InOutSine }
                    }
                }
                Text {
                    text: "CHRONO // SYNC"
                    color: root.themeTextMuted
                    font.pixelSize: Math.max(8, view.unit * 0.62)
                    font.bold: true
                    font.letterSpacing: 1.2
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "GÜN %" + root.dayProgressPercent()
                    color: root.themeAccent
                    font.family: "monospace"
                    font.pixelSize: Math.max(8, view.unit * 0.62)
                    font.bold: true
                }
            }

            // Saat ve tarih (Chrono-Core)
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: root.clockText()
                color: root.themeAccent
                font.family: "monospace"
                font.bold: true
                font.pixelSize: view.unit * 3.1
                style: Text.Outline
                styleColor: Qt.rgba(5 / 255, 8 / 255, 24 / 255, 0.85)
            }

            // 0-60 saniye canlı neon ilerleme çubuğu
            Rectangle {
                Layout.fillWidth: true
                Layout.leftMargin: view.unit * 1.2
                Layout.rightMargin: view.unit * 1.2
                height: 3
                radius: 1.5
                color: Qt.rgba(27 / 255, 39 / 255, 102 / 255, 0.75)

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: Math.max(6, parent.width * ((root.now.getSeconds() + 1) / 60))
                    radius: 1.5
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: root.themeAccent }
                        GradientStop { position: 0.7; color: root.themeAccent }
                        GradientStop { position: 1.0; color: root.themeTextMain }
                    }
                }
            }

            Text {
                Layout.alignment: Qt.AlignHCenter
                text: root.now.toLocaleDateString(root.trLocale, "dddd, d MMMM yyyy")
                color: root.themeTextMuted; font.pixelSize: view.unit * 0.92; font.letterSpacing: 0.4
            }

            // Ay gezinme
            RowLayout {
                Layout.fillWidth: true
                QQC2.ToolButton { text: "◀"; font.pixelSize: view.unit; onClicked: root.shiftMonth(-1) }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.trLocale.monthName(root.viewMonth, Locale.LongFormat) + " " + root.viewYear
                    color: root.themeAccent; font.bold: true; font.pixelSize: view.unit * 1.1
                }
                QQC2.ToolButton { text: "▶"; font.pixelSize: view.unit; onClicked: root.shiftMonth(1) }
            }

            // Hafta günü başlıkları
            Grid {
                Layout.fillWidth: true
                columns: 7
                Repeater {
                    model: 7
                    Text {
                        width: parent.width / 7
                        horizontalAlignment: Text.AlignHCenter
                        text: root.trLocale.dayName((index + 1) % 7, Locale.ShortFormat)
                        color: "#8055D9"; font.bold: true; font.pixelSize: view.unit * 0.8
                    }
                }
            }

            // Ay ızgarası (Pazartesi başlangıçlı, 6 satır)
            Grid {
                id: grid
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: view.unit * 6
                columns: 7
                readonly property real cellW: width / 7
                readonly property real cellH: height / 6
                readonly property int offset: (new Date(root.viewYear, root.viewMonth, 1).getDay() + 6) % 7

                Repeater {
                    model: 42
                    Item {
                        id: cell
                        width: grid.cellW; height: grid.cellH
                        readonly property date d: new Date(root.viewYear, root.viewMonth, 1 - grid.offset + index)
                        readonly property string key: root.dateKey(d)
                        readonly property bool inMonth: d.getMonth() === root.viewMonth
                        readonly property bool isToday: key === root.dateKey(root.now)
                        readonly property bool isSelected: key === root.selectedDate

                        // Breathing energy halo for Today
                        Rectangle {
                            id: todayBreathHalo
                            visible: cell.isToday
                            anchors.centerIn: parent
                            width: Math.min(parent.width, parent.height) * 0.96
                            height: width
                            radius: 6
                            color: "transparent"
                            border.width: 1.6
                            border.color: root.themeAccent
                            SequentialAnimation {
                                running: todayBreathHalo.visible && view.visible
                                loops: Animation.Infinite
                                ParallelAnimation {
                                    NumberAnimation { target: todayBreathHalo; property: "scale"; from: 0.95; to: 1.07; duration: 1300; easing.type: Easing.InOutSine }
                                    NumberAnimation { target: todayBreathHalo; property: "opacity"; from: 0.65; to: 0.15; duration: 1300; easing.type: Easing.InOutSine }
                                }
                                ParallelAnimation {
                                    NumberAnimation { target: todayBreathHalo; property: "scale"; from: 1.07; to: 0.95; duration: 1300; easing.type: Easing.InOutSine }
                                    NumberAnimation { target: todayBreathHalo; property: "opacity"; from: 0.15; to: 0.65; duration: 1300; easing.type: Easing.InOutSine }
                                }
                            }
                        }

                        // 45-degree chamfered HUD calendar cell
                        Canvas {
                            id: cellFrame
                            anchors.centerIn: parent
                            width: Math.min(parent.width, parent.height) * 0.88
                            height: width
                            visible: cell.isToday || cell.isSelected || root.hasReminder(cell.key)
                            onWidthChanged: requestPaint()
                            onVisibleChanged: if (visible) requestPaint()
                            Connections {
                                target: root
                                function onSelectedDateChanged() { if (cellFrame.visible) cellFrame.requestPaint() }
                                function onItemsChanged() { if (cellFrame.visible) cellFrame.requestPaint() }
                            }
                            onPaint: {
                                var ctx = getContext("2d")
                                ctx.clearRect(0, 0, width, height)
                                var cut = Math.max(4, Math.round(width * 0.2))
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
                                if (cell.isToday) {
                                    ctx.fillStyle = "rgba(0, 229, 255, 0.22)"
                                    ctx.strokeStyle = root.themeAccent
                                    ctx.lineWidth = 1.6
                                } else if (cell.isSelected) {
                                    ctx.fillStyle = "rgba(27, 45, 107, 0.88)"
                                    ctx.strokeStyle = root.themeTextMain
                                    ctx.lineWidth = 1.4
                                } else {
                                    ctx.fillStyle = "rgba(124, 77, 255, 0.14)"
                                    ctx.strokeStyle = "#7C4DFF"
                                    ctx.lineWidth = 1.1
                                }
                                ctx.fill()
                                ctx.stroke()
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            text: cell.d.getDate()
                            font.family: "monospace"
                            font.pixelSize: view.unit * 0.92
                            font.bold: cell.isToday || cell.isSelected
                            color: cell.isToday ? root.themeAccent : (cell.isSelected ? root.themeTextMain : (cell.inMonth ? root.themeTextMain : root.themeTextMuted))
                        }
                        Rectangle {
                            visible: root.hasReminder(cell.key)
                            width: Math.max(4, view.unit * 0.45); height: 2.5; radius: 1
                            color: cell.isToday ? root.themeTextMain : "#FFB300"
                            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 2 }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                root.selectedDate = cell.key
                                if (!cell.inMonth) { root.viewYear = cell.d.getFullYear(); root.viewMonth = cell.d.getMonth() }
                            }
                        }
                    }
                }
            }

            // Seçili gün başlığı + ekle
            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: root.selectedDate + " — hatırlatıcılar ve alarmlar"
                    color: root.themeAccent; font.bold: true; font.pixelSize: view.unit * 0.95
                    elide: Text.ElideRight
                }
                QQC2.Button {
                    text: "＋ Alarm"; font.pixelSize: view.unit * 0.8
                    onClicked: root.openEditor("alarm")
                }
            }
            QQC2.Button {
                Layout.fillWidth: true
                text: "📌 Bu Güne Hatırlatıcı Ekle"; font.pixelSize: view.unit * 0.9
                onClicked: root.openEditor("reminder")
            }

            // Kayıt listesi
            ListView {
                Layout.fillWidth: true
                Layout.preferredHeight: view.unit * 6.5
                Layout.fillHeight: false
                clip: true
                spacing: view.unit * 0.25
                model: { root.items; root.selectedDate; return root.itemsForSelected() }
                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: view.unit * 2.4
                    radius: view.unit * 0.35
                    color: Qt.rgba(10 / 255, 17 / 255, 44 / 255, 0.82)
                    border.width: 1
                    border.color: modelData.enabled ? (modelData.kind === "alarm" ? root.themeAccent : "#7C4DFF") : Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.25)
                    opacity: modelData.enabled ? 1.0 : 0.55

                    // Left vertical neon status bar
                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.margins: 2
                        width: 3
                        radius: 1.5
                        color: modelData.enabled ? (modelData.kind === "alarm" ? root.themeAccent : "#7C4DFF") : Qt.rgba(root.themeAccent.r, root.themeAccent.g, root.themeAccent.b, 0.25)
                    }

                    RowLayout {
                        anchors { fill: parent; leftMargin: view.unit * 0.8; rightMargin: view.unit * 0.4 }
                        Text {
                            text: root.timeText(modelData.hour, modelData.minute)
                            color: root.themeAccent; font.bold: true; font.pixelSize: view.unit * 1.1
                        }
                        Text {
                            Layout.fillWidth: true
                            text: (modelData.kind === "alarm" ? "⏰ " : "📌 ") + modelData.title
                                  + (modelData.note ? " — " + modelData.note : "")
                            color: "#FFFFFF"; font.pixelSize: view.unit * 0.9; elide: Text.ElideRight
                        }
                        QQC2.Switch {
                            checked: modelData.enabled
                            onToggled: root.patchItem(modelData.id, { enabled: checked, lastFired: "", snoozeUntil: 0 })
                        }
                        QQC2.ToolButton {
                            text: "✎"; font.pixelSize: view.unit
                            onClicked: {
                                editor.isNew = false
                                editor.load(Object.assign({}, modelData))
                                editor.visible = true
                            }
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: parent.count === 0
                    text: "Bu gün için kayıt yok"; color: root.themeTextMuted; font.pixelSize: view.unit * 0.9
                }
            }
        }

        // Düzenleme katmanı
        ItemEditor {
            id: editor
            visible: false
            anchors { fill: parent; margins: view.unit * 0.5 }
            unit: view.unit
            onSaved: function(result) { root.upsert(result); visible = false }
            onRemoved: function(itemId) { root.removeItem(itemId); visible = false }
            onCancelled: visible = false
        }

        // Zamanı gelen uyarı kartları
        Column {
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: view.unit * 0.5 }
            spacing: view.unit * 0.4
            z: 10
            Repeater {
                model: root.alerts
                Rectangle {
                    required property var modelData
                    width: parent.width
                    height: view.unit * 5.2
                    radius: view.unit * 0.6
                    color: "#F0101A4A"
                    border.width: 2.5
                    border.color: "#FF1744"
                    SequentialAnimation on border.color {
                        running: view.visible
                        loops: Animation.Infinite
                        ColorAnimation { from: "#FF1744"; to: "#FFB300"; duration: 550 }
                        ColorAnimation { from: "#FFB300"; to: "#FF1744"; duration: 550 }
                    }
                    ColumnLayout {
                        anchors { fill: parent; margins: view.unit * 0.5 }
                        Text {
                            text: (modelData.kind === "alarm" ? "⏰ Alarm " : "📌 Hatırlatıcı ") + modelData.time
                            color: root.themeAccent; font.bold: true; font.pixelSize: view.unit * 1.1
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.title; color: "#FFFFFF"
                            font.pixelSize: view.unit * 0.95; elide: Text.ElideRight
                        }
                        RowLayout {
                            QQC2.Button {
                                text: "Ertele (5 dk)"; font.pixelSize: view.unit * 0.8
                                onClicked: root.snoozeAlert(modelData.id)
                            }
                            QQC2.Button {
                                text: "Kapat"; font.pixelSize: view.unit * 0.8
                                onClicked: root.dismissAlert(modelData.id)
                            }
                        }
                    }
                }
            }
        }
    }
}

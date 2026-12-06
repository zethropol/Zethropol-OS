import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.notification

PlasmoidItem {
    id: root

    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    preferredRepresentation: fullRepresentation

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

    fullRepresentation: Item {
        id: view
        Layout.minimumWidth: 260
        Layout.minimumHeight: 360
        Layout.preferredWidth: 340
        Layout.preferredHeight: 520

        readonly property real unit: Math.max(7, Math.min(width / 22, height / 32)) * root.scaleFactor

        Rectangle {
            anchors.fill: parent
            radius: view.unit
            clip: true
            opacity: Plasmoid.configuration.backgroundOpacity / 100
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.0; color: "#0E173D" }
                GradientStop { position: 0.55; color: "#080E29" }
                GradientStop { position: 1.0; color: "#050818" }
            }
            border.width: 1
            border.color: "#2A448A"

        }

        ColumnLayout {
            anchors { fill: parent; margins: view.unit * 0.8 }
            spacing: view.unit * 0.4

            // Saat ve tarih
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: root.clockText()
                color: "#00E5FF"; font.bold: true; font.pixelSize: view.unit * 3.2
            }
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: root.now.toLocaleDateString(root.trLocale, "dddd, d MMMM yyyy")
                color: "#B8D8FF"; font.pixelSize: view.unit * 0.95
            }

            // Ay gezinme
            RowLayout {
                Layout.fillWidth: true
                QQC2.ToolButton { text: "◀"; font.pixelSize: view.unit; onClicked: root.shiftMonth(-1) }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.trLocale.monthName(root.viewMonth, Locale.LongFormat) + " " + root.viewYear
                    color: "#2979FF"; font.bold: true; font.pixelSize: view.unit * 1.1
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

                        Rectangle {
                            anchors.centerIn: parent
                            width: Math.min(parent.width, parent.height) * 0.9; height: width
                            radius: width / 2
                            gradient: Gradient {
                                GradientStop { position: 0.0; color: cell.isToday ? "#EAF2FF" : (cell.isSelected ? "#1B2D6B" : "transparent") }
                                GradientStop { position: 1.0; color: cell.isToday ? "#C6D8F0" : (cell.isSelected ? "#0E173D" : "transparent") }
                            }
                            border.width: (cell.isToday || cell.isSelected || root.hasReminder(cell.key)) ? 1.5 : 0
                            border.color: cell.isToday ? "#00E5FF" : (cell.isSelected ? "#2979FF" : "#8055D9")
                        }
                        Text {
                            anchors.centerIn: parent
                            text: cell.d.getDate()
                            font.pixelSize: view.unit * 0.95
                            font.bold: cell.isToday
                            color: cell.isToday ? "#050818" : (cell.inMonth ? "#FFFFFF" : "#5C6BC0")
                        }
                        Rectangle {
                            visible: root.hasReminder(cell.key)
                            width: view.unit * 0.4; height: width; radius: width / 2
                            color: cell.isToday ? "#050818" : "#FF4081"
                            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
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
                    color: "#00E5FF"; font.bold: true; font.pixelSize: view.unit * 0.95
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
                    radius: view.unit * 0.4
                    color: "#14FFFFFF"
                    border.width: 1
                    border.color: modelData.kind === "alarm" ? "#2979FF" : "#8055D9"
                    opacity: modelData.enabled ? 1.0 : 0.55
                    RowLayout {
                        anchors { fill: parent; leftMargin: view.unit * 0.6; rightMargin: view.unit * 0.4 }
                        Text {
                            text: root.timeText(modelData.hour, modelData.minute)
                            color: "#00E5FF"; font.bold: true; font.pixelSize: view.unit * 1.1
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
                    text: "Bu gün için kayıt yok"; color: "#8C9EFF"; font.pixelSize: view.unit * 0.9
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
                    border.width: 3
                    border.color: "#00E5FF"
                    ColumnLayout {
                        anchors { fill: parent; margins: view.unit * 0.5 }
                        Text {
                            text: (modelData.kind === "alarm" ? "⏰ Alarm " : "📌 Hatırlatıcı ") + modelData.time
                            color: "#00E5FF"; font.bold: true; font.pixelSize: view.unit * 1.1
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

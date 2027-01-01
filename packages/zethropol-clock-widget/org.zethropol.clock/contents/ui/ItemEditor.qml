import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

// Alarm / hatırlatıcı ekleme-düzenleme formu (widget içi katman)
Rectangle {
    id: ed
    property real unit: 12
    property var item: ({})          // düzenlenen kayıt (kopya)
    property bool isNew: true
    signal saved(var result)
    signal removed(string itemId)
    signal cancelled()

    color: Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, 0.96)
    radius: unit
    border.width: 2
    border.color: Kirigami.Theme.highlightColor

    readonly property var dayNames: ["Pzt", "Sal", "Çar", "Per", "Cum", "Cmt", "Paz"]
    property string defaultDate: ""
    readonly property bool isReminder: kindBox.currentIndex === 1
    property bool syncing: false

    function pad(n) { return (n < 10 ? "0" : "") + n }
    function setDateText(t) {
        syncing = true
        dateField.text = t
        var m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(t)
        if (m) { yearSpin.value = +m[1]; monthSpin.value = +m[2]; daySpin.value = +m[3] }
        syncing = false
    }
    function spinsChanged() {
        if (syncing) return
        syncing = true
        dateField.text = yearSpin.value + "-" + pad(monthSpin.value) + "-" + pad(daySpin.value)
        syncing = false
    }

    function load(it) {
        item = it
        kindBox.currentIndex = it.kind === "reminder" ? 1 : 0
        titleField.text = it.title
        hourSpin.value = it.hour
        minSpin.value = it.minute
        noteField.text = it.note || ""
        setDateText(it.date || defaultDate)
        enabledSwitch.checked = it.enabled
        for (var i = 0; i < 7; ++i)
            dayRepeater.itemAt(i).checked = (it.days || []).indexOf(i) >= 0
    }

    function collect() {
        var days = []
        for (var i = 0; i < 7; ++i)
            if (dayRepeater.itemAt(i).checked) days.push(i)
        var kind = kindBox.currentIndex === 1 ? "reminder" : "alarm"
        var r = Object.assign({}, item)
        r.kind = kind
        r.title = titleField.text.trim() || (kind === "alarm" ? "Alarm" : "Hatırlatıcı")
        r.hour = hourSpin.value
        r.minute = minSpin.value
        r.enabled = enabledSwitch.checked
        r.days = kind === "alarm" ? days : []
        r.date = kind === "reminder" ? dateField.text.trim() : ""
        r.note = kind === "reminder" ? noteField.text.trim() : ""
        r.snoozeUntil = 0
        r.lastFired = ""
        return r
    }

    readonly property bool dateValid: !isReminder || (/^\d{4}-\d{2}-\d{2}$/.test(dateField.text.trim())
        && !isNaN(new Date(dateField.text.trim() + "T00:00:00").getTime()))

    MouseArea { anchors.fill: parent }   // arkadaki tıklamaları engelle

    ColumnLayout {
        anchors { fill: parent; margins: ed.unit * 0.8 }
        spacing: ed.unit * 0.4

        Text {
            text: ed.isNew ? "Yeni kayıt" : "Kaydı düzenle"
            color: Kirigami.Theme.highlightColor; font.bold: true; font.pixelSize: ed.unit * 1.1
        }
        RowLayout {
            QQC2.ComboBox {
                id: kindBox; model: ["Alarm", "Hatırlatıcı"]; font.pixelSize: ed.unit * 0.9
                onActivated: if (currentIndex === 1 && dateField.text === "") ed.setDateText(ed.defaultDate)
            }
            QQC2.Switch { id: enabledSwitch; text: "Aktif"; checked: true }
        }
        QQC2.TextField {
            id: titleField; Layout.fillWidth: true
            placeholderText: ed.isReminder ? "Başlık" : "Alarm etiketi"; font.pixelSize: ed.unit * 0.9
        }
        RowLayout {
            QQC2.SpinBox { id: hourSpin; from: 0; to: 23; editable: true; font.pixelSize: ed.unit * 0.9 }
            Text { text: ":"; color: Kirigami.Theme.textColor; font.bold: true; font.pixelSize: ed.unit * 1.2 }
            QQC2.SpinBox { id: minSpin; from: 0; to: 59; editable: true; font.pixelSize: ed.unit * 0.9 }
        }
        QQC2.TextField {
            id: dateField; Layout.fillWidth: true
            visible: ed.isReminder
            placeholderText: "Tarih (YYYY-AA-GG)"; font.pixelSize: ed.unit * 0.9
            color: ed.dateValid ? Kirigami.Theme.textColor : "#FF5252"
            onTextEdited: ed.setDateText(text)
        }
        RowLayout {
            visible: ed.isReminder
            QQC2.SpinBox { id: daySpin; from: 1; to: 31; editable: true; font.pixelSize: ed.unit * 0.8; onValueModified: ed.spinsChanged() }
            QQC2.SpinBox { id: monthSpin; from: 1; to: 12; editable: true; font.pixelSize: ed.unit * 0.8; onValueModified: ed.spinsChanged() }
            QQC2.SpinBox { id: yearSpin; from: 2000; to: 2100; editable: true; font.pixelSize: ed.unit * 0.8; onValueModified: ed.spinsChanged() }
        }
        QQC2.TextField {
            id: noteField; Layout.fillWidth: true
            visible: ed.isReminder
            placeholderText: "Kısa not"; font.pixelSize: ed.unit * 0.9
        }
        RowLayout {
            visible: !ed.isReminder
            spacing: 2
            Repeater {
                id: dayRepeater
                model: 7
                QQC2.CheckBox {
                    text: ed.dayNames[index]
                    font.pixelSize: ed.unit * 0.7
                    padding: 0
                }
            }
        }
        Text {
            visible: !ed.isReminder
            text: "Gün seçilmezse alarm tek seferliktir."
            color: Kirigami.Theme.disabledTextColor; font.pixelSize: ed.unit * 0.65
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            QQC2.Button {
                text: "Kaydet"; enabled: ed.dateValid
                font.pixelSize: ed.unit * 0.85
                onClicked: ed.saved(ed.collect())
            }
            QQC2.Button { text: "İptal"; font.pixelSize: ed.unit * 0.85; onClicked: ed.cancelled() }
            Item { Layout.fillWidth: true }
            QQC2.Button {
                visible: !ed.isNew; text: "Sil"; font.pixelSize: ed.unit * 0.85
                onClicked: ed.removed(ed.item.id)
            }
        }
    }
}

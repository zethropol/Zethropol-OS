import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

// Alarm / hatırlatıcı ekleme-düzenleme formu (widget içi katman)
Rectangle {
    id: ed
    property real unit: 12
    property var item: ({})          // düzenlenen kayıt (kopya)
    property bool isNew: true
    signal saved(var result)
    signal removed(string itemId)
    signal cancelled()

    color: "#F2060A1E"
    radius: unit
    border.width: 2
    border.color: "#7C4DFF"

    readonly property var dayNames: ["Pt", "Sa", "Ça", "Pe", "Cu", "Ct", "Pz"]

    function load(it) {
        item = it
        kindBox.currentIndex = it.kind === "reminder" ? 1 : 0
        titleField.text = it.title
        hourSpin.value = it.hour
        minSpin.value = it.minute
        dateField.text = it.date || ""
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
        r.snoozeUntil = 0
        r.lastFired = ""
        return r
    }

    readonly property bool dateValid: kindBox.currentIndex === 0
        || /^\d{4}-\d{2}-\d{2}$/.test(dateField.text.trim())

    MouseArea { anchors.fill: parent }   // arkadaki tıklamaları engelle

    ColumnLayout {
        anchors { fill: parent; margins: ed.unit * 0.8 }
        spacing: ed.unit * 0.4

        Text {
            text: ed.isNew ? "Yeni kayıt" : "Kaydı düzenle"
            color: "#00E5FF"; font.bold: true; font.pixelSize: ed.unit * 1.1
        }
        RowLayout {
            QQC2.ComboBox { id: kindBox; model: ["Alarm", "Hatırlatıcı"]; font.pixelSize: ed.unit * 0.9 }
            QQC2.Switch { id: enabledSwitch; text: "Aktif"; checked: true }
        }
        QQC2.TextField {
            id: titleField; Layout.fillWidth: true
            placeholderText: "Etiket / başlık / not"; font.pixelSize: ed.unit * 0.9
        }
        RowLayout {
            QQC2.SpinBox { id: hourSpin; from: 0; to: 23; editable: true; font.pixelSize: ed.unit * 0.9 }
            Text { text: ":"; color: "#FFFFFF"; font.bold: true; font.pixelSize: ed.unit * 1.2 }
            QQC2.SpinBox { id: minSpin; from: 0; to: 59; editable: true; font.pixelSize: ed.unit * 0.9 }
        }
        QQC2.TextField {
            id: dateField; Layout.fillWidth: true
            visible: kindBox.currentIndex === 1
            placeholderText: "Tarih (YYYY-AA-GG)"; font.pixelSize: ed.unit * 0.9
            color: ed.dateValid ? "#FFFFFF" : "#FF5252"
        }
        RowLayout {
            visible: kindBox.currentIndex === 0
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
            visible: kindBox.currentIndex === 0
            text: "Gün seçilmezse alarm tek seferliktir."
            color: "#8C9EFF"; font.pixelSize: ed.unit * 0.65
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

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts

Item {
    id: cfgRoot

    property int cfg_cardOpacity: 92
    property int cfg_refreshMinutes: 15
    property int cfg_upcomingBirthdayDays: 7
    property bool cfg_showWeather: true
    property bool cfg_showBirthdays: true
    property bool cfg_showTodo: true

    ColumnLayout {
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 12

        Controls.Label {
            text: "Zethropol Günlük Brifing — Görünüm ve İçerik Ayarları"
            font.bold: true
        }

        Controls.Label {
            text: "Kart opaklığı (%" + cfgRoot.cfg_cardOpacity + "):"
        }

        Controls.Slider {
            Layout.fillWidth: true
            from: 15
            to: 100
            stepSize: 5
            value: cfgRoot.cfg_cardOpacity
            onMoved: cfgRoot.cfg_cardOpacity = Math.round(value)
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Controls.Label {
                text: "Yenileme aralığı (dakika):"
                Layout.fillWidth: true
            }

            Controls.SpinBox {
                from: 1
                to: 120
                value: cfgRoot.cfg_refreshMinutes
                onValueModified: cfgRoot.cfg_refreshMinutes = value
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Controls.Label {
                text: "Yaklaşan doğum günü penceresi (gün):"
                Layout.fillWidth: true
            }

            Controls.SpinBox {
                from: 0
                to: 30
                value: cfgRoot.cfg_upcomingBirthdayDays
                onValueModified: cfgRoot.cfg_upcomingBirthdayDays = value
            }
        }

        Controls.Label {
            text: "Gösterilecek Bölümler:"
            font.bold: true
        }

        Controls.CheckBox {
            text: "Hava Durumu Özeti"
            checked: cfgRoot.cfg_showWeather
            onToggled: cfgRoot.cfg_showWeather = checked
        }

        Controls.CheckBox {
            text: "Bugünkü ve Yaklaşan Doğum Günleri"
            checked: cfgRoot.cfg_showBirthdays
            onToggled: cfgRoot.cfg_showBirthdays = checked
        }

        Controls.CheckBox {
            text: "Açık ve Vadesi Gelen Görevler"
            checked: cfgRoot.cfg_showTodo
            onToggled: cfgRoot.cfg_showTodo = checked
        }
    }
}
